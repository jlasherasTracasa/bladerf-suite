/*
 * test_recorder.c — Límites de disco del grabador SigMF (src/util/recorder.c).
 *
 * Qué se comprueba y por qué:
 *   1. recorder_dir_bytes suma solo los ficheros regulares visibles de la carpeta: los
 *      ocultos y las subcarpetas (p. ej. events/) no cuentan como grabaciones.
 *   2. recorder_budget devuelve el menor de los dos márgenes (tope de carpeta y reserva de
 *      disco libre), 0 cuando no queda sitio y UINT64_MAX cuando no hay límites.
 *   3. Una grabación con max_bytes se para sola al alcanzarlo, deja de aceptar muestras,
 *      lo avisa UNA vez con recorder_take_limit_hit y escribe sus metadatos al cerrarla.
 *   4. Una grabación sin tope no avisa de límite.
 * No hace falta hardware: las muestras son un patrón sintético.
 */
#include "test_util.h"

#include "util/recorder.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

static char dir[256];

static void write_file(const char *name, size_t n)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    if (!f)
        return;
    for (size_t i = 0; i < n; i++)
        fputc('x', f);
    fclose(f);
}

static bool file_exists(const char *base, const char *ext)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s%s", dir, base, ext);
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

/* Espera (hasta 3 s) a que el grabador se declare inactivo. */
static bool wait_inactive(recorder_t *r)
{
    for (int i = 0; i < 300; i++) {
        recorder_status_t st;
        recorder_status(r, &st);
        if (!st.active)
            return true;
        usleep(10000);
    }
    return false;
}

/* Borra todo lo que haya en la carpeta temporal (un solo nivel) y la carpeta. */
static void cleanup(void)
{
    char path[800];
    snprintf(path, sizeof path, "%s/sub/dentro.bin", dir);
    unlink(path);
    snprintf(path, sizeof path, "%s/sub", dir);
    rmdir(path);
    DIR *d = opendir(dir);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d))) {
            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;
            snprintf(path, sizeof path, "%s/%s", dir, de->d_name);
            unlink(path);
        }
        closedir(d);
    }
    rmdir(dir);
}

int main(void)
{
    snprintf(dir, sizeof dir, "/tmp/test_recorder_XXXXXX");
    if (!mkdtemp(dir)) {
        perror("mkdtemp");
        return 1;
    }
    recorder_t *r = recorder_create(dir);
    CHECK(r != NULL);
    if (!r)
        return 1;

    /* (1) Tamaño de la carpeta */
    CHECK_EQ(recorder_dir_bytes(r), 0);
    write_file("a.bin", 1000);
    write_file(".oculto", 500);
    {
        char sub[512];
        snprintf(sub, sizeof sub, "%s/sub", dir);
        mkdir(sub, 0755);
        write_file("sub/dentro.bin", 700);
    }
    CHECK_EQ(recorder_dir_bytes(r), 1000);

    /* (2) Presupuesto */
    CHECK(recorder_budget(r, 0, 0) == UINT64_MAX);
    CHECK_EQ(recorder_budget(r, 5000, 0), 4000);
    CHECK_EQ(recorder_budget(r, 1000, 0), 0);
    CHECK_EQ(recorder_budget(r, 500, 0), 0);
    CHECK_EQ(recorder_budget(r, 0, (uint64_t)1 << 60), 0);  /* reserva imposible: no queda sitio */
    {
        uint64_t b = recorder_budget(r, 0, 1);              /* reserva de 1 byte: queda casi todo el disco */
        CHECK(b > 0 && b != UINT64_MAX);
    }
    CHECK_EQ(recorder_budget(r, 5000, 1), 4000);            /* manda el margen menor */

    /* (3) Grabación con tope: 40 000 bytes = 10 000 muestras IQ de 4 bytes */
    static int16_t iq[2000];
    for (int i = 0; i < 2000; i++)
        iq[i] = (int16_t)(i % 2048);
    char err[200] = "";
    CHECK(recorder_start(r, 48000, 100000000, "prueba", 40000, err, sizeof err) == 0);
    recorder_status_t st;
    recorder_status(r, &st);
    CHECK(st.active);
    CHECK_EQ(st.max_bytes, 40000);
    CHECK(!recorder_take_limit_hit(r));
    char base[160];
    snprintf(base, sizeof base, "%s", st.name);
    for (int k = 0; k < 30; k++) {          /* 30 bloques de 1000 muestras = 120 000 bytes ofrecidos */
        recorder_push(r, iq, 1000);
        usleep(2000);
    }
    CHECK(wait_inactive(r));
    recorder_status(r, &st);
    CHECK(st.bytes >= 40000);
    CHECK(st.bytes <= 120000);
    CHECK(recorder_take_limit_hit(r));      /* avisa… */
    CHECK(!recorder_take_limit_hit(r));     /* …una sola vez */
    recorder_stop(r);
    CHECK(file_exists(base, ".sigmf-data"));
    CHECK(file_exists(base, ".sigmf-meta"));
    CHECK(recorder_dir_bytes(r) >= 1000 + 40000);
    {
        /* Después de parar ya no se aceptan muestras: el tamaño no cambia */
        unsigned long long antes = st.bytes;
        recorder_push(r, iq, 1000);
        usleep(20000);
        recorder_status(r, &st);
        CHECK_EQ(st.bytes, antes);
    }

    /* (4) Sin tope no hay aviso de límite */
    sleep(1); /* el nombre del fichero lleva el segundo: evita reutilizar el anterior */
    CHECK(recorder_start(r, 48000, 100000000, "prueba", 0, err, sizeof err) == 0);
    recorder_push(r, iq, 1000);
    usleep(50000);
    recorder_stop(r);
    CHECK(!recorder_take_limit_hit(r));
    recorder_status(r, &st);
    CHECK_EQ(st.max_bytes, 0);
    CHECK_EQ(st.bytes, 4000);

    recorder_destroy(r);
    cleanup();
    return TEST_SUMMARY();
}
