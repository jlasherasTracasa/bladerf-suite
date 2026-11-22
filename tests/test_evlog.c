/*
 * test_evlog.c — Registro de eventos rotado, índice por día/protocolo, consulta paginada y
 * límite de disco (N5). Ver util/evlog.h.
 *
 * Se escriben eventos sintéticos en tres días distintos con evlog_append_at (el día del
 * fichero sale de la hora que se pasa, así no hace falta esperar a medianoche) y se comprueba:
 *   - rotación: un fichero por día, líneas que no son "dec" ignoradas;
 *   - paginación: recorrer con el cursor devuelve todos los eventos, en orden y sin duplicados,
 *     para varios tamaños de página;
 *   - filtros: protocolo, texto (sin mayúsculas), intervalo [from,to) y combinaciones;
 *   - índice: tras cerrar, un protocolo ausente se salta sin leer el fichero (scanned = 0);
 *   - límite de disco: se borran los días más antiguos (y su índice) y nunca el día en curso;
 *     si el día en curso solo supera el límite se descartan eventos y se cuentan;
 *   - robustez: cursor inválido, fechas mal formadas, última línea sin '\n' (escritura a medias) y
 *     línea mayor que EVLOG_LINE_MAX.
 */
#include "test_util.h"

#include "util/evlog.h"
#include "util/json.h"

#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static char dir[256];

static time_t mk(int y, int mo, int d, int h, int mi)
{
    struct tm tm = {.tm_year = y - 1900, .tm_mon = mo - 1, .tm_mday = d, .tm_hour = h, .tm_min = mi, .tm_isdst = -1};
    return mktime(&tm);
}

static void ev(evlog_t *l, time_t when, const char *proto, int n, const char *text)
{
    char line[400];
    int len = snprintf(line, sizeof line,
                       "{\"type\":\"dec\",\"inst\":1,\"proto\":\"%s\",\"freq\":161975000,\"t\":%ld.250,\"msg\":{\"n\":%d,\"text\":\"%s\"}}",
                       proto, (long)when, n, text);
    evlog_append_at(l, line, (size_t)len, when);
}

static int count_files(const char *ext)
{
    int n = 0;
    DIR *d = opendir(dir);
    struct dirent *e;
    while (d && (e = readdir(d)))
        if (strstr(e->d_name, ext))
            n++;
    if (d)
        closedir(d);
    return n;
}

/* Ejecuta una consulta y devuelve el JSON (el llamador libera). */
static char *run(const char *query, int *ok)
{
    evq_t q;
    char err[200];
    sb_t sb = {0};
    *ok = evq_from_query(query, &q, err, sizeof err) == 0 && evlog_query(dir, &q, &sb, err, sizeof err) == 0;
    if (!*ok) {
        sb_free(&sb);
        return NULL;
    }
    return sb.data;
}

/* Número de eventos ("type":"dec") en la respuesta */
static int n_events(const char *js)
{
    int n = 0;
    for (const char *p = js; (p = strstr(p, "{\"type\":\"dec\"")); p++)
        n++;
    return n;
}

static void next_cursor(const char *js, char *out, size_t cap)
{
    const char *p = strstr(js, "\"next\":");
    out[0] = '\0';
    if (p && p[7] == '"') {
        const char *e = strchr(p + 8, '"');
        snprintf(out, cap, "%.*s", (int)(e - p - 8), p + 8);
    }
}

static void test_basic_and_pages(void)
{
    evlog_t *l = evlog_open(dir, 0);
    CHECK(l != NULL);
    time_t d1 = mk(2026, 11, 18, 10, 0), d2 = mk(2026, 11, 19, 10, 0), d3 = mk(2026, 11, 20, 10, 0);
    int n = 0;
    for (int i = 0; i < 20; i++) ev(l, d1 + i, i % 2 ? "ais" : "aprs", n++, "Barco UNO");
    for (int i = 0; i < 20; i++) ev(l, d2 + i, "pocsag", n++, "Mensaje buscas");
    for (int i = 0; i < 20; i++) ev(l, d3 + i, i < 10 ? "ais" : "adsb", n++, "Avion DOS");
    char junk[] = "{\"type\":\"gap\",\"inst\":1}";
    evlog_append_at(l, junk, strlen(junk), d3); /* no es "dec": se ignora */
    evlog_append_at(l, "no json", 7, d3);
    CHECK_EQ(count_files(".jsonl"), 3);

    int ok;
    char *js = run("limit=500", &ok);
    CHECK(ok && n_events(js) == 60);
    CHECK(strstr(js, "\"next\":null") != NULL && strstr(js, "\"partial\":false") != NULL);
    jtok_t *t = malloc(sizeof *t * 4096);
    CHECK(json_parse(js, strlen(js), t, 4096) > 0); /* la respuesta es JSON válido */
    free(t);
    free(js);

    /* paginación: cualquier tamaño recorre todo en orden */
    int sizes[] = {1, 7, 20, 25, 59, 60, 61};
    for (unsigned k = 0; k < sizeof sizes / sizeof *sizes; k++) {
        char cur[64] = "", q[160];
        int total = 0, last_n = -1, pages = 0, ordered = 1;
        do {
            snprintf(q, sizeof q, "limit=%d&cursor=%s", sizes[k], cur);
            js = run(q, &ok);
            CHECK(ok);
            if (!js) break;
            for (const char *p = js; (p = strstr(p, "\"msg\":{\"n\":")); p += 5) {
                int v = atoi(p + 11);
                if (v <= last_n) ordered = 0;
                last_n = v;
                total++;
            }
            next_cursor(js, cur, sizeof cur);
            free(js);
        } while (cur[0] && ++pages < 200);
        CHECK_EQ(total, 60);
        CHECK(ordered);
    }

    /* filtros */
    js = run("proto=ais", &ok);
    CHECK(ok && n_events(js) == 20); /* 10 del día 1 + 10 del día 3 */
    free(js);
    js = run("proto=pocsag&limit=5", &ok);
    CHECK(ok && n_events(js) == 5);
    CHECK(strstr(js, "\"next\":\"") != NULL);
    free(js);
    js = run("q=avion%20dos", &ok);
    CHECK(ok && n_events(js) == 20);
    free(js);
    js = run("q=BUSCAS&proto=pocsag", &ok);
    CHECK(ok && n_events(js) == 20);
    free(js);
    js = run("q=BUSCAS&proto=ais", &ok);
    CHECK(ok && n_events(js) == 0);
    free(js);
    js = run("from=2026-11-19&to=2026-11-19", &ok); /* un solo día, ambos inclusivos */
    CHECK(ok && n_events(js) == 20);
    free(js);
    js = run("from=2026-11-19&to=2026-11-20", &ok);
    CHECK(ok && n_events(js) == 40);
    free(js);
    js = run("from=2026-11-18T10:00:10&to=2026-11-18T10:00:15", &ok); /* [10,15) = 5 eventos */
    CHECK(ok && n_events(js) == 5);
    free(js);
    char q[120];
    snprintf(q, sizeof q, "from=%ld&to=%ld", (long)(d3 + 5), (long)(d3 + 8));
    js = run(q, &ok); /* segundos Unix */
    CHECK(ok && n_events(js) == 3);
    free(js);
    js = run("from=2030-01-01", &ok);
    CHECK(ok && n_events(js) == 0);
    free(js);

    /* parámetros mal formados */
    run("from=ayer", &ok);
    CHECK(!ok);
    run("limit=0", &ok);
    CHECK(!ok);
    run("limit=abc", &ok);
    CHECK(!ok);
    run("cursor=zzz", &ok);
    CHECK(!ok);
    run("from=2026-11-20&to=2026-11-18", &ok);
    CHECK(!ok);
    js = run("limit=99999", &ok); /* se recorta a 500 */
    CHECK(ok && n_events(js) == 60);
    free(js);

    /* índice: los días cerrados tienen .idx tras cerrar el registro */
    sb_t sb = {0};
    evlog_index_json(l, &sb);
    CHECK(strstr(sb.data, "\"day\":\"20261118\"") != NULL);
    CHECK(strstr(sb.data, "\"total\":20") != NULL);
    sb_free(&sb);
    evlog_close(l);
    CHECK_EQ(count_files(".idx"), 3);
    js = run("proto=dmr", &ok); /* protocolo ausente: ningún fichero se lee */
    CHECK(ok && n_events(js) == 0 && strstr(js, "\"scanned\":0") != NULL);
    free(js);
    js = run("proto=pocsag", &ok);
    CHECK(ok && n_events(js) == 20);
    CHECK(strstr(js, "\"scanned\":0") == NULL);
    free(js);
    l = evlog_open(dir, 0); /* reabrir el mismo día conserva el recuento del índice */
    ev(l, d3 + 30, "adsb", 99, "Avion DOS");
    sb_t s2 = {0};
    evlog_index_json(l, &s2);
    CHECK(strstr(s2.data, "\"total\":21") != NULL);
    sb_free(&s2);
    evlog_close(l);
    js = run("proto=adsb", &ok);
    CHECK(ok && n_events(js) == 11);
    free(js);
}

static void test_partial_and_long(void)
{
    /* última línea sin '\n' (otro proceso escribiendo) y línea gigante */
    char p[300];
    snprintf(p, sizeof p, "%s/events_20261125.jsonl", dir);
    FILE *f = fopen(p, "wb");
    fputs("{\"type\":\"dec\",\"inst\":1,\"proto\":\"zz\",\"freq\":1,\"t\":1795000000.0,\"msg\":{\"n\":1}}\n", f);
    fputs("{\"type\":\"dec\",\"inst\":1,\"proto\":\"zz\",\"freq\":1,\"t\":1795000001.0,\"msg\":{\"pad\":\"", f);
    for (int i = 0; i < EVLOG_LINE_MAX + 100; i++)
        fputc('x', f);
    fputs("\"}}\n", f);
    fputs("{\"type\":\"dec\",\"inst\":1,\"proto\":\"zz\",\"freq\":1,\"t\":1795000002.0,\"msg\":{\"n\":3}}\n", f);
    fputs("{\"type\":\"dec\",\"inst\":1,\"proto\":\"zz\",\"freq\":1,\"t\":1795000003.0,\"msg\":{\"n\":4", f); /* a medias */
    fclose(f);
    int ok;
    char *js = run("proto=zz", &ok);
    CHECK(ok && n_events(js) == 2); /* la gigante y la incompleta no salen */
    free(js);
    unlink(p);
}

static void test_limit(void)
{
    char cmd[300];
    snprintf(cmd, sizeof cmd, "rm -f %s/events_*", dir);
    if (system(cmd) != 0) return;
    /* ~160 bytes/evento; 30 por día ≈ 5 KB/día; límite 10 KB → quedan 2 días como máximo */
    evlog_t *l = evlog_open(dir, 10 * 1024);
    time_t base = mk(2026, 10, 1, 12, 0);
    for (int day = 0; day < 6; day++) {
        for (int i = 0; i < 30; i++)
            ev(l, base + day * 86400 + i, "ais", day * 100 + i, "relleno relleno relleno");
        evlog_enforce_limit(l);
    }
    char (*unused)[1] = NULL;
    (void)unused;
    CHECK(count_files(".jsonl") <= 3 && count_files(".jsonl") >= 1);
    int ok;
    char *js = run("limit=500", &ok);
    CHECK(ok);
    /* el día en curso (el último) sigue entero y los más antiguos han desaparecido */
    CHECK(strstr(js, "\"n\":500,") != NULL || strstr(js, "\"n\":500}") != NULL);
    CHECK(strstr(js, "\"n\":0,") == NULL && strstr(js, "\"n\":0}") == NULL);
    free(js);
    sb_t sb = {0};
    evlog_index_json(l, &sb);
    CHECK(strstr(sb.data, "\"max_bytes\":10240") != NULL);
    CHECK(strstr(sb.data, "20261001") == NULL);
    sb_free(&sb);
    evlog_close(l);
    CHECK(count_files(".idx") <= count_files(".jsonl")); /* el índice se va con su día */

    /* un solo día que no cabe: se descartan eventos y se cuentan; el día no se borra */
    snprintf(cmd, sizeof cmd, "rm -f %s/events_*", dir);
    if (system(cmd) != 0) return;
    l = evlog_open(dir, 2048);
    for (int i = 0; i < 100; i++)
        ev(l, base + i, "ais", i, "relleno relleno relleno");
    CHECK(evlog_dropped(l) > 0);
    CHECK_EQ(count_files(".jsonl"), 1);
    js = run("limit=500", &ok);
    CHECK(ok && n_events(js) > 5 && n_events(js) < 100);
    free(js);
    evlog_close(l);
}

int main(void)
{
    snprintf(dir, sizeof dir, "/tmp/test_evlog_XXXXXX");
    if (!mkdtemp(dir)) {
        printf("no se pudo crear el directorio temporal\n");
        return 1;
    }
    test_basic_and_pages();
    test_partial_and_long();
    test_limit();
    char cmd[300];
    snprintf(cmd, sizeof cmd, "rm -rf %s", dir);
    if (system(cmd) != 0)
        printf("aviso: no se pudo borrar %s\n", dir);
    return TEST_SUMMARY();
}
