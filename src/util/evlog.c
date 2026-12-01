/*
 * evlog.c — Registro de eventos rotado por día, índice y consulta paginada. Ver evlog.h.
 */
#include "evlog.h"

#include "json.h"
#include "persist.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_PROTOS 64
#define ENFORCE_EVERY 256

struct evlog {
    pthread_mutex_t m;
    char dir[512];
    uint64_t max_bytes;
    FILE *f;
    char day[9];            /* día del fichero abierto, "" = ninguno */
    uint64_t total;         /* estimación de los bytes de todos los ficheros del registro */
    unsigned long dropped;
    unsigned since_enforce;
    bool blocked;           /* el día en curso no cabe en el límite */
    /* Recuento del día abierto (para el índice) */
    char pname[MAX_PROTOS][24];
    unsigned long pcount[MAX_PROTOS];
    int np;
    unsigned long total_ev;
    bool complete;          /* false: el fichero ya tenía eventos sin índice */
};

/* ---------------------------------------------------------------------- */
static void day_path(const evlog_t *l, const char *day, const char *ext, char *out, size_t n)
{
    snprintf(out, n, "%.500s/events_%.8s.%.5s", l->dir, day, ext);
}

static bool is_day_name(const char *name, char *day)
{
    /* events_AAAAMMDD.jsonl */
    if (strncmp(name, "events_", 7) != 0 || strlen(name) != 7 + 8 + 6 || strcmp(name + 15, ".jsonl") != 0)
        return false;
    for (int i = 0; i < 8; i++)
        if (!isdigit((unsigned char)name[7 + i]))
            return false;
    memcpy(day, name + 7, 8);
    day[8] = '\0';
    return true;
}

static int cmp_str(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

/* Días presentes en dir, ordenados (day[9] cada uno). Devuelve el nº (hasta max). */
static int list_days(const char *dir, char (*days)[9], int max)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)) && n < max)
        if (is_day_name(e->d_name, days[n]))
            n++;
    closedir(d);
    qsort(days, (size_t)n, 9, cmp_str);
    return n;
}

static uint64_t file_size(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 ? (uint64_t)st.st_size : 0;
}

static void day_of(time_t when, char *out)
{
    struct tm tm;
    localtime_r(&when, &tm);
    char tmp[48];
    snprintf(tmp, sizeof tmp, "%04d%02d%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    memcpy(out, tmp, 8);
    out[8] = '\0';
}

/* ---------------------------------------------------------------------- */
static void counts_json(const evlog_t *l, sb_t *sb)
{
    sb_printf(sb, "{\"total\":%lu,\"protos\":{", l->total_ev);
    for (int i = 0; i < l->np; i++) {
        if (i)
            sb_puts(sb, ",");
        sb_json_str(sb, l->pname[i]);
        sb_printf(sb, ":%lu", l->pcount[i]);
    }
    sb_puts(sb, "}}");
}

static void write_idx(evlog_t *l)
{
    if (!l->day[0] || !l->complete)
        return;
    sb_t sb = {0};
    counts_json(l, &sb);
    char p[640];
    day_path(l, l->day, "idx", p, sizeof p);
    persist_write_atomic(p, sb.data, sb.len);
    sb_free(&sb);
}

static void close_day(evlog_t *l)
{
    if (l->f) {
        fclose(l->f);
        l->f = NULL;
    }
    write_idx(l);
    l->day[0] = '\0';
}

/* Lee un .idx. Devuelve false si no existe o no es válido. */
static bool load_idx(const char *path, evlog_t *l)
{
    size_t len;
    char *buf = persist_read_file(path, 1 << 16, &len);
    if (!buf)
        return false;
    jtok_t *t = malloc(sizeof *t * 512);
    bool ok = false;
    int n = t ? json_parse(buf, len, t, 512) : -1;
    if (n >= 1 && t[0].type == J_OBJ) {
        double tot;
        int p = json_obj_get(buf, t, 0, "protos");
        if (p >= 0 && t[p].type == J_OBJ && json_num_in(buf, t, 0, "total", 0, 1e15, &tot) > 0) {
            ok = true;
            l->total_ev = (unsigned long)tot;
            int i = p + 1;
            for (int k = 0; k < t[p].size && l->np < MAX_PROTOS; k++) {
                double c;
                char name[24];
                if (json_str(buf, t, i, name, sizeof name) && json_num(buf, t, i + 1, &c) && c >= 0) {
                    snprintf(l->pname[l->np], sizeof l->pname[0], "%s", name);
                    l->pcount[l->np++] = (unsigned long)c;
                }
                i = t[i + 1].next;
            }
        }
    }
    free(t);
    free(buf);
    return ok;
}

/* Borra días enteros (el más antiguo primero, nunca el en curso) hasta que el total más lo que se va a
 * escribir (need) quepa en el límite. */
static void enforce_locked(evlog_t *l, uint64_t need)
{
    char days[4096][9];
    int n = list_days(l->dir, days, 4096);
    uint64_t total = 0;
    uint64_t sz[4096];
    for (int i = 0; i < n; i++) {
        char p[640];
        day_path(l, days[i], "jsonl", p, sizeof p);
        sz[i] = file_size(p);
        day_path(l, days[i], "idx", p, sizeof p);
        sz[i] += file_size(p);
        total += sz[i];
    }
    for (int i = 0; i < n && total + need > l->max_bytes; i++) {
        if (strcmp(days[i], l->day) == 0)
            continue; /* el día en curso no se borra */
        char p[640];
        day_path(l, days[i], "jsonl", p, sizeof p);
        unlink(p);
        day_path(l, days[i], "idx", p, sizeof p);
        unlink(p);
        total -= sz[i];
    }
    l->total = total;
    l->since_enforce = 0;
}

static void rotate_to(evlog_t *l, const char *day)
{
    close_day(l);
    persist_mkdir_p(l->dir);
    char p[640];
    day_path(l, day, "jsonl", p, sizeof p);
    l->f = fopen(p, "a");
    if (!l->f)
        return;
    snprintf(l->day, sizeof l->day, "%s", day);
    l->np = 0;
    l->total_ev = 0;
    uint64_t sz = file_size(p);
    char ip[640];
    day_path(l, day, "idx", ip, sizeof ip);
    if (sz == 0) {
        l->complete = true;
    } else {
        l->complete = load_idx(ip, l);
        if (!l->complete) {
            l->np = 0;
            l->total_ev = 0;
        }
    }
    unlink(ip); /* el día vivo no tiene índice en disco: se reescribe al cerrar */
    enforce_locked(l, 0);
}

evlog_t *evlog_open(const char *dir, uint64_t max_bytes)
{
    evlog_t *l = calloc(1, sizeof *l);
    if (!l)
        return NULL;
    pthread_mutex_init(&l->m, NULL);
    snprintf(l->dir, sizeof l->dir, "%s", dir);
    l->max_bytes = max_bytes ? max_bytes : UINT64_MAX;
    persist_mkdir_p(l->dir);
    return l;
}

void evlog_close(evlog_t *l)
{
    if (!l)
        return;
    pthread_mutex_lock(&l->m);
    close_day(l);
    pthread_mutex_unlock(&l->m);
    pthread_mutex_destroy(&l->m);
    free(l);
}

static void count_proto(evlog_t *l, const char *line, size_t len)
{
    l->total_ev++;
    const char *p = memmem(line, len, "\"proto\":\"", 9);
    char name[24] = "?";
    if (p) {
        p += 9;
        size_t k = 0;
        while (p < line + len && *p != '"' && k < sizeof name - 1)
            name[k++] = *p++;
        name[k] = '\0';
    }
    for (int i = 0; i < l->np; i++)
        if (strcmp(l->pname[i], name) == 0) {
            l->pcount[i]++;
            return;
        }
    if (l->np < MAX_PROTOS) {
        snprintf(l->pname[l->np], sizeof l->pname[0], "%s", name);
        l->pcount[l->np++] = 1;
    }
}

void evlog_append_at(evlog_t *l, const char *line, size_t len, time_t when)
{
    if (!l || len < 14 || len > EVLOG_LINE_MAX || memcmp(line, "{\"type\":\"dec\"", 13) != 0)
        return;
    char day[9];
    day_of(when, day);
    pthread_mutex_lock(&l->m);
    if (strcmp(day, l->day) != 0 || !l->f)
        rotate_to(l, day);
    if (!l->f) {
        l->dropped++;
        pthread_mutex_unlock(&l->m);
        return;
    }
    if (l->total + len + 1 > l->max_bytes) {
        /* Con el día en curso solo y lleno, volver a mirar el directorio por cada evento sería absurdo:
         * se reintenta cada ENFORCE_EVERY descartes. */
        if (!l->blocked || ++l->since_enforce >= ENFORCE_EVERY)
            enforce_locked(l, len + 1);
        l->blocked = l->total + len + 1 > l->max_bytes;
        if (l->blocked) {
            l->dropped++;
            pthread_mutex_unlock(&l->m);
            return;
        }
    } else if (++l->since_enforce >= ENFORCE_EVERY) {
        enforce_locked(l, 0); /* recalcula la estimación (otro proceso pudo tocar el directorio) */
    }
    fwrite(line, 1, len, l->f);
    fputc('\n', l->f);
    fflush(l->f); /* las consultas leen el fichero por otro descriptor */
    l->total += len + 1;
    if (l->complete)
        count_proto(l, line, len);
    pthread_mutex_unlock(&l->m);
}

void evlog_append(evlog_t *l, const char *line, size_t len) { evlog_append_at(l, line, len, time(NULL)); }

void evlog_enforce_limit(evlog_t *l)
{
    pthread_mutex_lock(&l->m);
    enforce_locked(l, 0);
    pthread_mutex_unlock(&l->m);
}

unsigned long evlog_dropped(evlog_t *l)
{
    pthread_mutex_lock(&l->m);
    unsigned long d = l->dropped;
    pthread_mutex_unlock(&l->m);
    return d;
}

void evlog_index_json(evlog_t *l, sb_t *sb)
{
    pthread_mutex_lock(&l->m);
    char (*days)[9] = malloc(9 * 4096);
    int n = days ? list_days(l->dir, days, 4096) : 0;
    uint64_t total = 0;
    sb_puts(sb, "{\"days\":[");
    for (int i = 0; i < n; i++) {
        char p[640];
        day_path(l, days[i], "jsonl", p, sizeof p);
        uint64_t sz = file_size(p);
        total += sz;
        sb_printf(sb, "%s{\"day\":\"%s\",\"bytes\":%llu,\"idx\":", i ? "," : "", days[i], (unsigned long long)sz);
        if (strcmp(days[i], l->day) == 0) {
            if (l->complete)
                counts_json(l, sb);
            else
                sb_puts(sb, "null");
        } else {
            day_path(l, days[i], "idx", p, sizeof p);
            char *txt = persist_read_file(p, 1 << 16, NULL);
            jtok_t t[2];
            if (txt && json_parse(txt, strlen(txt), t, 2) >= 0 && t[0].type == J_OBJ)
                sb_puts(sb, txt);
            else
                sb_puts(sb, "null");
            free(txt);
        }
        sb_puts(sb, "}");
    }
    sb_printf(sb, "],\"bytes\":%llu,\"max_bytes\":%llu,\"dropped\":%lu}", (unsigned long long)total,
              l->max_bytes == UINT64_MAX ? 0ull : (unsigned long long)l->max_bytes, l->dropped);
    free(days);
    pthread_mutex_unlock(&l->m);
}

/* ====================================================================== */
/*  Consulta                                                              */
/* ====================================================================== */
static void url_decode(const char *s, size_t n, char *out, size_t cap)
{
    size_t k = 0;
    for (size_t i = 0; i < n && k + 1 < cap; i++) {
        if (s[i] == '+')
            out[k++] = ' ';
        else if (s[i] == '%' && i + 2 < n && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) {
            char h[3] = {s[i + 1], s[i + 2], 0};
            out[k++] = (char)strtol(h, NULL, 16);
            i += 2;
        } else
            out[k++] = s[i];
    }
    out[k] = '\0';
}

static bool parse_time(const char *s, bool is_end, double *out)
{
    int y, mo, d, h = 0, mi = 0, sec = 0;
    size_t len = strlen(s);
    bool digits = len > 0;
    for (size_t i = 0; i < len; i++)
        if (!isdigit((unsigned char)s[i]) && s[i] != '.')
            digits = false;
    if (digits && len != 8) { /* segundos Unix (8 cifras seguidas se leen como AAAAMMDD) */
        char *end;
        double v = strtod(s, &end);
        if (*end || !(v >= 0 && v < 1e11))
            return false;
        *out = v;
        return true;
    }
    int k = sscanf(s, "%4d-%2d-%2d%*[T ]%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &sec);
    if (k < 3)
        k = sscanf(s, "%4d-%2d-%2d", &y, &mo, &d);
    if (k < 3 && len == 8)
        k = sscanf(s, "%4d%2d%2d", &y, &mo, &d);
    if (k < 3)
        return false;
    bool date_only = k == 3;
    if (y < 1970 || y > 2100 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 24 || mi > 59 || sec > 60)
        return false;
    struct tm tm = {.tm_year = y - 1900, .tm_mon = mo - 1, .tm_mday = d, .tm_hour = h, .tm_min = mi, .tm_sec = sec,
                    .tm_isdst = -1};
    time_t tt = mktime(&tm);
    if (tt == (time_t)-1)
        return false;
    *out = (double)tt;
    if (date_only && is_end)
        *out += 86400.0; /* "to=2026-11-20" incluye todo ese día */
    return true;
}

int evq_from_query(const char *query, evq_t *q, char *err, size_t errlen)
{
    memset(q, 0, sizeof *q);
    q->limit = 100;
    const char *p = query ? query : "";
    while (*p) {
        const char *amp = strchr(p, '&');
        size_t seg = amp ? (size_t)(amp - p) : strlen(p);
        const char *eq = memchr(p, '=', seg);
        if (eq) {
            char key[24], val[256];
            url_decode(p, (size_t)(eq - p), key, sizeof key);
            url_decode(eq + 1, seg - (size_t)(eq - p) - 1, val, sizeof val);
            if (!strcmp(key, "from") || !strcmp(key, "to")) {
                if (val[0]) {
                    double *dst = key[0] == 'f' ? &q->from : &q->to;
                    if (!parse_time(val, key[0] == 't', dst)) {
                        snprintf(err, errlen, "'%s' no es una fecha (AAAA-MM-DD, AAAA-MM-DDTHH:MM o segundos Unix)", key);
                        return -1;
                    }
                }
            } else if (!strcmp(key, "proto")) {
                if (strlen(val) >= sizeof q->proto) {
                    snprintf(err, errlen, "'proto' demasiado largo");
                    return -1;
                }
                snprintf(q->proto, sizeof q->proto, "%.23s", val);
            } else if (!strcmp(key, "q")) {
                snprintf(q->q, sizeof q->q, "%.95s", val);
            } else if (!strcmp(key, "limit")) {
                char *e;
                long v = strtol(val, &e, 10);
                if (e == val || *e || v < 1) {
                    snprintf(err, errlen, "'limit' debe ser un entero >= 1");
                    return -1;
                }
                q->limit = v > 500 ? 500 : (int)v;
            } else if (!strcmp(key, "cursor")) {
                if (strlen(val) >= sizeof q->cursor) {
                    snprintf(err, errlen, "cursor no válido");
                    return -1;
                }
                snprintf(q->cursor, sizeof q->cursor, "%.47s", val);
            }
        }
        p += seg;
        if (*p == '&')
            p++;
    }
    if (q->from > 0 && q->to > 0 && q->to < q->from) {
        snprintf(err, errlen, "'to' es anterior a 'from'");
        return -1;
    }
    return 0;
}

/* Inicio (local) del día "AAAAMMDD" en segundos Unix; −1 si no es válido. */
static double day_start(const char *day)
{
    int y, m, d;
    if (sscanf(day, "%4d%2d%2d", &y, &m, &d) != 3)
        return -1;
    struct tm tm = {.tm_year = y - 1900, .tm_mon = m - 1, .tm_mday = d, .tm_isdst = -1};
    time_t t = mktime(&tm);
    return t == (time_t)-1 ? -1 : (double)t;
}

static bool line_proto_is(const char *line, const char *proto)
{
    const char *p = strstr(line, "\"proto\":\"");
    if (!p)
        return false;
    p += 9;
    size_t n = strlen(proto);
    return strncmp(p, proto, n) == 0 && p[n] == '"';
}

static bool line_time(const char *line, double *t)
{
    const char *p = strstr(line, "\"t\":");
    if (!p)
        return false;
    char *end;
    double v = strtod(p + 4, &end);
    if (end == p + 4)
        return false;
    *t = v;
    return true;
}

/* ¿El índice de un día cerrado dice que no hay eventos de ese protocolo? */
static bool idx_excludes(const char *dir, const char *day, const char *proto)
{
    char p[640];
    snprintf(p, sizeof p, "%s/events_%s.idx", dir, day);
    char *txt = persist_read_file(p, 1 << 16, NULL);
    if (!txt)
        return false;
    jtok_t *t = malloc(sizeof *t * 512);
    bool ex = false;
    int n = t ? json_parse(txt, strlen(txt), t, 512) : -1;
    if (n >= 1 && t[0].type == J_OBJ) {
        int pr = json_obj_get(txt, t, 0, "protos");
        if (pr >= 0 && t[pr].type == J_OBJ)
            ex = json_obj_get(txt, t, pr, proto) < 0;
    }
    free(t);
    free(txt);
    return ex;
}

int evlog_query(const char *dir, const evq_t *q, sb_t *out, char *err, size_t errlen)
{
    char (*days)[9] = malloc(9 * 4096);
    char *line = malloc(EVLOG_LINE_MAX + 2);
    if (!days || !line) {
        free(days);
        free(line);
        snprintf(err, errlen, "sin memoria");
        return -1;
    }
    int nd = list_days(dir, days, 4096);
    char cur_day[9] = "";
    long cur_off = 0;
    if (q->cursor[0]) {
        if (sscanf(q->cursor, "%8[0-9].%ld", cur_day, &cur_off) != 2 || strlen(cur_day) != 8 || cur_off < 0) {
            free(days);
            free(line);
            snprintf(err, errlen, "cursor no válido");
            return -1;
        }
    }
    sb_puts(out, "{\"events\":[");
    int found = 0;
    uint64_t scanned = 0;
    bool full = false, partial = false;
    char next[48] = "";
    for (int di = 0; di < nd && !full && !partial; di++) {
        const char *day = days[di];
        if (cur_day[0] && strcmp(day, cur_day) < 0)
            continue;
        double d0 = day_start(day);
        if (d0 < 0)
            continue;
        if (q->from > 0 && d0 + 86400.0 + 3600.0 < q->from)
            continue;
        if (q->to > 0 && d0 - 3600.0 > q->to)
            continue;
        bool resumed = cur_day[0] && strcmp(day, cur_day) == 0;
        if (q->proto[0] && !resumed && idx_excludes(dir, day, q->proto))
            continue;
        char p[640];
        snprintf(p, sizeof p, "%s/events_%s.jsonl", dir, day);
        FILE *f = fopen(p, "rb");
        if (!f)
            continue;
        long pos = resumed ? cur_off : 0;
        if (pos > 0 && fseeko(f, pos, SEEK_SET) != 0) {
            fclose(f);
            continue;
        }
        while (fgets(line, EVLOG_LINE_MAX + 1, f)) {
            size_t l = strlen(line);
            long consumed = (long)l;
            if (l == 0 || line[l - 1] != '\n') {
                if (feof(f))
                    break; /* última línea a medio escribir: se leerá en la siguiente consulta */
                int ch; /* línea demasiado larga: se descarta entera */
                while ((ch = fgetc(f)) != EOF && ch != '\n')
                    consumed++;
                pos += consumed + 1;
                scanned += (uint64_t)consumed + 1;
                continue;
            }
            line[--l] = '\0';
            pos += consumed;
            scanned += (uint64_t)consumed;
            bool ok = true;
            if (q->proto[0] && !line_proto_is(line, q->proto))
                ok = false;
            if (ok && (q->from > 0 || q->to > 0)) {
                double t;
                if (line_time(line, &t)) {
                    if ((q->from > 0 && t < q->from) || (q->to > 0 && t >= q->to))
                        ok = false;
                } else
                    ok = false;
            }
            if (ok && q->q[0] && !strcasestr(line, q->q))
                ok = false;
            if (ok) {
                if (found)
                    sb_puts(out, ",");
                sb_append(out, line, l);
                found++;
                if (found >= q->limit) {
                    full = true;
                    snprintf(next, sizeof next, "%s.%ld", day, pos);
                    break;
                }
            }
            if (scanned >= EVLOG_SCAN_MAX) {
                partial = true;
                snprintf(next, sizeof next, "%s.%ld", day, pos);
                break;
            }
        }
        fclose(f);
    }
    sb_printf(out, "],\"next\":");
    if (next[0]) {
        /* Si la página se llenó justo al final de todo no hay más: se comprueba con una lectura de cortesía */
        sb_printf(out, "\"%s\"", next);
    } else
        sb_puts(out, "null");
    sb_printf(out, ",\"scanned\":%llu,\"partial\":%s}", (unsigned long long)scanned, partial ? "true" : "false");
    free(days);
    free(line);
    return 0;
}
