/*
 * bookmarks.c — Ver bookmarks.h.
 */
#include "bookmarks.h"

#include "../dsp/channel.h"
#include "persist.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BM_FILE_MAX (1 << 20)

struct bookmarks {
    pthread_mutex_t m;
    bookmark_t v[BM_MAX];
    int n, next_id;
};

bookmarks_t *bm_create(void)
{
    bookmarks_t *b = calloc(1, sizeof *b);
    if (b) {
        pthread_mutex_init(&b->m, NULL);
        b->next_id = 1;
    }
    return b;
}

void bm_destroy(bookmarks_t *b)
{
    if (b) {
        pthread_mutex_destroy(&b->m);
        free(b);
    }
}

static int find_idx(const bookmarks_t *b, int id)
{
    for (int i = 0; i < b->n; i++)
        if (b->v[i].id == id)
            return i;
    return -1;
}

/* Rellena bm desde el objeto; −1 con err si algún campo presente no es válido. */
static int parse_obj(const char *js, const jtok_t *t, int obj, bookmark_t *bm, bool *has_id, char *err, size_t errlen)
{
    double v;
    memset(bm, 0, sizeof *bm);
    if (t[obj].type != J_OBJ) {
        snprintf(err, errlen, "marcador: se esperaba un objeto");
        return -1;
    }
    if (!json_get_str(js, t, obj, "name", bm->name, sizeof bm->name) || !bm->name[0]) {
        snprintf(err, errlen, "marcador: falta 'name' (1..%d caracteres)", (int)sizeof bm->name - 1);
        return -1;
    }
    if (json_num_in(js, t, obj, "freq", 1, 6e9, &v) <= 0) {
        snprintf(err, errlen, "marcador: 'freq' obligatoria, en Hz (0..6e9)");
        return -1;
    }
    bm->freq_hz = (int64_t)v;
    int k = json_num_in(js, t, obj, "bw", 0, 2e6, &v);
    if (k < 0) {
        snprintf(err, errlen, "marcador: 'bw' fuera de [0, 2e6]");
        return -1;
    }
    if (k > 0)
        bm->bw_hz = (int)v;
    if (json_obj_get(js, t, obj, "mode") >= 0) {
        if (!json_get_str(js, t, obj, "mode", bm->mode, sizeof bm->mode) ||
            (bm->mode[0] && mode_from_name(bm->mode) < 0)) {
            snprintf(err, errlen, "marcador: 'mode' no válido");
            return -1;
        }
    }
    json_get_str(js, t, obj, "group", bm->group, sizeof bm->group);
    json_get_str(js, t, obj, "notes", bm->notes, sizeof bm->notes);
    k = json_num_in(js, t, obj, "id", 1, 1e9, &v);
    *has_id = k > 0;
    if (k > 0)
        bm->id = (int)v;
    return 0;
}

int bm_add_json(bookmarks_t *b, const char *js, const jtok_t *t, int obj, char *err, size_t errlen)
{
    bookmark_t bm;
    bool has_id;
    if (parse_obj(js, t, obj, &bm, &has_id, err, errlen) < 0)
        return -1;
    pthread_mutex_lock(&b->m);
    int i = has_id ? find_idx(b, bm.id) : -1;
    if (i < 0) {
        if (b->n >= BM_MAX) {
            pthread_mutex_unlock(&b->m);
            snprintf(err, errlen, "marcadores: máximo %d", BM_MAX);
            return -1;
        }
        i = b->n++;
        bm.id = has_id && bm.id >= b->next_id ? bm.id : b->next_id;
        if (bm.id >= b->next_id)
            b->next_id = bm.id + 1;
    }
    b->v[i] = bm;
    int id = bm.id;
    pthread_mutex_unlock(&b->m);
    return id;
}

int bm_remove(bookmarks_t *b, int id)
{
    pthread_mutex_lock(&b->m);
    int i = find_idx(b, id);
    if (i >= 0) {
        memmove(&b->v[i], &b->v[i + 1], (size_t)(b->n - i - 1) * sizeof b->v[0]);
        b->n--;
    }
    pthread_mutex_unlock(&b->m);
    return i >= 0 ? 0 : -1;
}

int bm_count(bookmarks_t *b)
{
    pthread_mutex_lock(&b->m);
    int n = b->n;
    pthread_mutex_unlock(&b->m);
    return n;
}

static int cmp_freq(const void *a, const void *c)
{
    const bookmark_t *x = a, *y = c;
    return (x->freq_hz > y->freq_hz) - (x->freq_hz < y->freq_hz);
}

static void list_json(const bookmark_t *v, int n, sb_t *sb)
{
    sb_puts(sb, "[");
    for (int i = 0; i < n; i++) {
        sb_printf(sb, "%s{\"id\":%d,\"name\":", i ? "," : "", v[i].id);
        sb_json_str(sb, v[i].name);
        sb_printf(sb, ",\"freq\":%lld,\"mode\":", (long long)v[i].freq_hz);
        sb_json_str(sb, v[i].mode);
        sb_printf(sb, ",\"bw\":%d,\"group\":", v[i].bw_hz);
        sb_json_str(sb, v[i].group);
        sb_puts(sb, ",\"notes\":");
        sb_json_str(sb, v[i].notes);
        sb_puts(sb, "}");
    }
    sb_puts(sb, "]");
}

void bm_json(bookmarks_t *b, sb_t *sb)
{
    bookmark_t *c = malloc(sizeof *c * BM_MAX);
    int n = 0;
    if (c) {
        pthread_mutex_lock(&b->m);
        n = b->n;
        memcpy(c, b->v, (size_t)n * sizeof *c);
        pthread_mutex_unlock(&b->m);
        qsort(c, (size_t)n, sizeof *c, cmp_freq);
    }
    sb_puts(sb, "{\"type\":\"bookmarks\",\"list\":");
    list_json(c, n, sb);
    sb_puts(sb, "}");
    free(c);
}

int bm_load(bookmarks_t *b, const char *path)
{
    pthread_mutex_lock(&b->m);
    b->n = 0;
    b->next_id = 1;
    pthread_mutex_unlock(&b->m);
    size_t len;
    char *buf = persist_read_file(path, BM_FILE_MAX, &len);
    if (!buf) {
        FILE *f = fopen(path, "rb");
        if (!f)
            return 1;
        fclose(f);
        return -1;
    }
    jtok_t *t = malloc(sizeof *t * 16384);
    int nt = t ? json_parse(buf, len, t, 16384) : -1;
    int rc = -1;
    if (nt >= 1 && t[0].type == J_OBJ) {
        rc = 0;
        int a = json_obj_get(buf, t, 0, "bookmarks");
        char err[120];
        for (int k = 0; a >= 0 && t[a].type == J_ARR && k < t[a].size; k++) {
            int o = json_arr_get(t, a, k);
            if (o >= 0)
                bm_add_json(b, buf, t, o, err, sizeof err); /* los inválidos se saltan */
        }
        double v;
        if (json_num_in(buf, t, 0, "next_id", 1, 1e9, &v) > 0 && (int)v > b->next_id)
            b->next_id = (int)v;
    }
    free(t);
    free(buf);
    return rc;
}

int bm_save(bookmarks_t *b, const char *path)
{
    bookmark_t *c = malloc(sizeof *c * BM_MAX);
    if (!c)
        return -1;
    pthread_mutex_lock(&b->m);
    int n = b->n, next = b->next_id;
    memcpy(c, b->v, (size_t)n * sizeof *c);
    pthread_mutex_unlock(&b->m);
    sb_t sb = {0};
    sb_printf(&sb, "{\"version\":1,\"next_id\":%d,\"bookmarks\":", next);
    list_json(c, n, &sb);
    sb_puts(&sb, "}\n");
    int r = persist_write_atomic(path, sb.data, sb.len);
    sb_free(&sb);
    free(c);
    return r;
}
