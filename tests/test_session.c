/*
 * test_session.c — Sesión persistente, marcadores y guardado diferido (N5).
 *
 * Sesión: ida y vuelta por fichero, escritura atómica (sin .tmp residual), fichero corrupto o truncado
 * (−1), objeto vacío (válido, sin campos), campos desconocidos ignorados y cada campo fuera de rango
 * descartado por separado sin invalidar a los demás.
 * Marcadores: alta, validación, edición por id, baja, orden por frecuencia, ida y vuelta y corrupción.
 * Guardado diferido: una ráfaga de cambios produce UNA escritura tras la ventana, y destruir el
 * guardador vuelca lo pendiente.
 */
#include "test_util.h"

#include "util/bookmarks.h"
#include "util/json.h"
#include "util/persist.h"
#include "util/session.h"

#include <sys/stat.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>

static char dir[256];

static void path_in(char *out, size_t n, const char *name) { snprintf(out, n, "%s/%s", dir, name); }

static void write_text(const char *path, const char *txt)
{
    FILE *f = fopen(path, "wb");
    if (f) {
        fputs(txt, f);
        fclose(f);
    }
}

static void test_session_roundtrip(void)
{
    session_t s;
    memset(&s, 0, sizeof s);
    snprintf(s.profile, sizeof s.profile, "ais");
    s.has_rx = true;
    s.center_hz = 162000000;
    s.rate = 2400000;
    snprintf(s.gain_mode, sizeof s.gain_mode, "manual");
    s.has_gain = true;
    s.gain_db = 42;
    s.has_chan = true;
    s.chan_freq_hz = 161975000;
    snprintf(s.chan_mode, sizeof s.chan_mode, "nfm");
    s.chan_bw_hz = 12500;
    s.chan_sq_on = true;
    s.chan_sq_db = -73.5f;
    snprintf(s.spectrum_src, sizeof s.spectrum_src, "fpga");
    CHECK(session_dec_add(&s, 3, "ais", 161975000, "{\"a\":1}"));
    CHECK(session_dec_add(&s, 4, "aprs", 144800000, NULL));

    char p[300];
    path_in(p, sizeof p, "session.json");
    CHECK_EQ(session_save(p, &s), 0);
    char tmp[310];
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    CHECK(access(tmp, F_OK) != 0); /* el rename dejó el .tmp vacío de contenido: no existe */

    session_t r;
    CHECK_EQ(session_load(p, &r), 0);
    CHECK(strcmp(r.profile, "ais") == 0);
    CHECK(r.has_rx && r.center_hz == 162000000 && r.rate == 2400000);
    CHECK(strcmp(r.gain_mode, "manual") == 0 && r.has_gain && r.gain_db == 42);
    CHECK(r.has_chan && r.chan_freq_hz == 161975000 && strcmp(r.chan_mode, "nfm") == 0 && r.chan_bw_hz == 12500);
    CHECK(r.chan_sq_on);
    CHECK_NEAR(r.chan_sq_db, -73.5, 0.01);
    CHECK(strcmp(r.spectrum_src, "fpga") == 0);
    CHECK_EQ(r.ndec, 2);
    CHECK(strcmp(r.dec[0].proto, "ais") == 0 && r.dec[0].freq_hz == 161975000 && strcmp(r.dec[0].opts, "{\"a\":1}") == 0);
    CHECK(strcmp(r.dec[1].proto, "aprs") == 0 && r.dec[1].opts[0] == '\0');

    /* sin squelch y sin perfil */
    s.chan_sq_on = false;
    s.profile[0] = '\0';
    CHECK_EQ(session_save(p, &s), 0);
    CHECK_EQ(session_load(p, &r), 0);
    CHECK(!r.chan_sq_on && r.profile[0] == '\0');

    /* ganancia sin centro/tasa (fuente de fichero): se guarda y se lee igual */
    s.has_rx = false;
    CHECK_EQ(session_save(p, &s), 0);
    CHECK_EQ(session_load(p, &r), 0);
    CHECK(!r.has_rx && r.has_gain && r.gain_db == 42 && strcmp(r.gain_mode, "manual") == 0);

    session_dec_retune(&s, 4, 145000000);
    CHECK_EQ(s.dec[1].freq_hz, 145000000);
    session_dec_remove(&s, 3);
    CHECK_EQ(s.ndec, 1);
    CHECK(strcmp(s.dec[0].proto, "aprs") == 0);
    session_dec_remove(&s, 99); /* inexistente: no hace nada */
    CHECK_EQ(s.ndec, 1);
}

static void test_session_corrupt(void)
{
    char p[300];
    path_in(p, sizeof p, "bad.json");
    session_t s;
    CHECK_EQ(session_load(p, &s), 1); /* no existe */
    const char *bad[] = {"", "garbage", "{\"profile\":\"ais\"", "[1,2,3]", "{\"rx\":{\"center\":", "\x01\x02\xff\xfe",
                         "{\"profile\":\"ais\",,}"};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) {
        write_text(p, bad[i]);
        CHECK_EQ(session_load(p, &s), -1);
    }
    /* Fichero enorme: se rechaza sin cargarlo */
    FILE *f = fopen(p, "wb");
    if (f) {
        for (int i = 0; i < 4096; i++)
            fputs("{\"x\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}", f);
        fclose(f);
    }
    CHECK_EQ(session_load(p, &s), -1);

    /* Objeto vacío: válido, sin campos. Desconocidos, ignorados */
    write_text(p, "{}");
    CHECK_EQ(session_load(p, &s), 0);
    CHECK(!s.has_rx && !s.has_chan && s.ndec == 0 && !s.profile[0]);
    write_text(p, "{\"futuro\":{\"x\":[1,2]},\"profile\":\"fm\",\"version\":99}");
    CHECK_EQ(session_load(p, &s), 0);
    CHECK(strcmp(s.profile, "fm") == 0);
}

static void test_session_ranges(void)
{
    session_t s;
    /* cada campo inválido se descarta solo; los demás sobreviven */
    const char *js =
        "{\"profile\":\"../etc\",\"rx\":{\"center\":1e12,\"rate\":2400000,\"gain\":500,\"gain_mode\":\"turbo\"},"
        "\"channel\":{\"freq\":-5,\"mode\":\"nfm\"},\"spectrum_src\":\"quantum\","
        "\"decoders\":[{\"proto\":\"ais\",\"freq\":7e9},{\"proto\":\"AIS!\",\"freq\":1e6},{\"freq\":1e6},"
        "{\"proto\":\"pocsag\",\"freq\":466075000},5,\"x\"]}";
    CHECK_EQ(session_parse(js, strlen(js), &s), 0);
    CHECK(s.profile[0] == '\0');        /* identificador con caracteres no válidos */
    CHECK(!s.has_rx);                   /* centro fuera de rango invalida el par centro/tasa */
    CHECK(!s.has_gain && s.gain_mode[0] == '\0');
    CHECK(!s.has_chan);                 /* frecuencia negativa */
    CHECK(s.spectrum_src[0] == '\0');
    CHECK_EQ(s.ndec, 1);
    CHECK(strcmp(s.dec[0].proto, "pocsag") == 0);

    js = "{\"rx\":{\"center\":1e8,\"rate\":0},\"channel\":{\"freq\":1e8,\"mode\":\"wfm\",\"bw\":1e9,\"squelch\":999}}";
    CHECK_EQ(session_parse(js, strlen(js), &s), 0);
    CHECK(!s.has_rx);                   /* tasa 0 */
    CHECK(s.has_chan && s.chan_bw_hz == 0 && !s.chan_sq_on);
    js = "{\"channel\":{\"freq\":1e8,\"mode\":\"fm\"}}"; /* modo desconocido */
    CHECK_EQ(session_parse(js, strlen(js), &s), 0);
    CHECK(!s.has_chan);

    /* más decodificadores que el máximo: se recorta sin desbordar */
    sb_t sb = {0};
    sb_puts(&sb, "{\"decoders\":[");
    for (int i = 0; i < SESS_MAX_DEC + 10; i++)
        sb_printf(&sb, "%s{\"proto\":\"ais\",\"freq\":%d}", i ? "," : "", 1000000 + i);
    sb_puts(&sb, "]}");
    CHECK_EQ(session_parse(sb.data, sb.len, &s), 0);
    CHECK_EQ(s.ndec, SESS_MAX_DEC);
    sb_free(&sb);
    /* opts demasiado grande: ese decodificador no se restaura */
    sb_puts(&sb, "{\"decoders\":[{\"proto\":\"ais\",\"freq\":1000000,\"opts\":{\"k\":\"");
    for (int i = 0; i < SESS_OPTS_MAX; i++)
        sb_puts(&sb, "z");
    sb_puts(&sb, "\"}}]}");
    CHECK_EQ(session_parse(sb.data, sb.len, &s), 0);
    CHECK_EQ(s.ndec, 0);
    sb_free(&sb);
}

static void test_bookmarks(void)
{
    bookmarks_t *b = bm_create();
    char err[160];
    jtok_t t[64];
    const char *m1 = "{\"cmd\":\"bookmark_add\",\"name\":\"Radiofaro\",\"freq\":433920000,\"mode\":\"nfm\",\"bw\":12500,"
                     "\"group\":\"ISM\",\"notes\":\"sensor \\\"meteo\\\"\"}";
    CHECK(json_parse(m1, strlen(m1), t, 64) > 0);
    int id1 = bm_add_json(b, m1, t, 0, err, sizeof err);
    CHECK_EQ(id1, 1);
    const char *m2 = "{\"name\":\"AIS 1\",\"freq\":161975000}";
    json_parse(m2, strlen(m2), t, 64);
    int id2 = bm_add_json(b, m2, t, 0, err, sizeof err);
    CHECK_EQ(id2, 2);
    CHECK_EQ(bm_count(b), 2);

    /* validación */
    const char *bad[] = {"{\"freq\":1e6}", "{\"name\":\"\",\"freq\":1e6}", "{\"name\":\"x\"}",
                         "{\"name\":\"x\",\"freq\":-1}", "{\"name\":\"x\",\"freq\":7e9}",
                         "{\"name\":\"x\",\"freq\":1e6,\"mode\":\"fm\"}", "{\"name\":\"x\",\"freq\":1e6,\"bw\":-3}",
                         "{\"name\":5,\"freq\":1e6}", "[1]"};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) {
        json_parse(bad[i], strlen(bad[i]), t, 64);
        CHECK(bm_add_json(b, bad[i], t, 0, err, sizeof err) < 0);
    }
    CHECK_EQ(bm_count(b), 2);

    /* edición por id */
    const char *ed = "{\"id\":1,\"name\":\"Radiofaro 2\",\"freq\":433925000}";
    json_parse(ed, strlen(ed), t, 64);
    CHECK_EQ(bm_add_json(b, ed, t, 0, err, sizeof err), 1);
    CHECK_EQ(bm_count(b), 2);

    sb_t sb = {0};
    bm_json(b, &sb);
    CHECK(strstr(sb.data, "\"type\":\"bookmarks\"") != NULL);
    CHECK(strstr(sb.data, "Radiofaro 2") != NULL && strstr(sb.data, "\"name\":\"Radiofaro\"") == NULL);
    CHECK(strstr(sb.data, "AIS 1") < strstr(sb.data, "Radiofaro 2")); /* ordenados por frecuencia */
    jtok_t *tt = malloc(sizeof *tt * 256);
    CHECK(json_parse(sb.data, sb.len, tt, 256) > 0); /* JSON válido */
    free(tt);
    sb_free(&sb);

    char p[300];
    path_in(p, sizeof p, "bookmarks.json");
    CHECK_EQ(bm_save(b, p), 0);
    bookmarks_t *c = bm_create();
    CHECK_EQ(bm_load(c, p), 0);
    CHECK_EQ(bm_count(c), 2);
    CHECK_EQ(bm_remove(c, 1), 0);
    CHECK_EQ(bm_remove(c, 1), -1);
    json_parse(m2, strlen(m2), t, 64);
    CHECK_EQ(bm_add_json(c, m2, t, 0, err, sizeof err), 3); /* los ids no se reutilizan */

    write_text(p, "{\"bookmarks\":[{\"name\":\"a\"");
    CHECK_EQ(bm_load(c, p), -1);
    CHECK_EQ(bm_count(c), 0);
    write_text(p, "{\"bookmarks\":[{\"name\":\"ok\",\"freq\":1e6},{\"name\":\"mal\",\"freq\":-1},7]}");
    CHECK_EQ(bm_load(c, p), 0);
    CHECK_EQ(bm_count(c), 1); /* el inválido se salta */
    path_in(p, sizeof p, "no_existe.json");
    CHECK_EQ(bm_load(c, p), 1);

    /* capacidad */
    bookmarks_t *d = bm_create();
    int ok = 0;
    for (int i = 0; i < BM_MAX + 5; i++) {
        char js[80];
        snprintf(js, sizeof js, "{\"name\":\"m%d\",\"freq\":%d}", i, 1000000 + i);
        json_parse(js, strlen(js), t, 64);
        if (bm_add_json(d, js, t, 0, err, sizeof err) > 0)
            ok++;
    }
    CHECK_EQ(ok, BM_MAX);
    bm_destroy(b);
    bm_destroy(c);
    bm_destroy(d);
}

static volatile int g_calls;
static void count_cb(void *ctx)
{
    (void)ctx;
    g_calls++;
}

static void test_saver(void)
{
    g_calls = 0;
    saver_t *s = saver_create(0.25, count_cb, NULL);
    for (int i = 0; i < 100; i++) {
        saver_touch(s);
        usleep(500);
    }
    CHECK_EQ(g_calls, 0);        /* aún dentro de la ventana de agrupación */
    usleep(500000);
    CHECK_EQ(g_calls, 1);        /* 100 cambios → una escritura */
    usleep(400000);
    CHECK_EQ(g_calls, 1);        /* sin cambios no se escribe */
    saver_touch(s);
    saver_destroy(s);            /* destruir vuelca lo pendiente */
    CHECK_EQ(g_calls, 2);
}

int main(void)
{
    snprintf(dir, sizeof dir, "/tmp/test_session_XXXXXX");
    if (!mkdtemp(dir)) {
        printf("no se pudo crear el directorio temporal\n");
        return 1;
    }
    test_session_roundtrip();
    test_session_corrupt();
    test_session_ranges();
    test_bookmarks();
    test_saver();
    char cmd[300];
    snprintf(cmd, sizeof cmd, "rm -rf %s", dir);
    if (system(cmd) != 0)
        printf("aviso: no se pudo borrar %s\n", dir);
    return TEST_SUMMARY();
}
