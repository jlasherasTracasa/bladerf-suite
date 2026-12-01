/*
 * persist.c — Escritura atómica, lectura acotada y guardado diferido. Ver persist.h.
 */
#include "persist.h"

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

void persist_mkdir_p(const char *dir)
{
    char tmp[1024];
    snprintf(tmp, sizeof tmp, "%s", dir);
    for (char *p = tmp + 1; *p; p++)
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0755);
            *p = '/';
        }
    if (tmp[0])
        mkdir(tmp, 0755);
}

int persist_write_atomic(const char *path, const void *data, size_t len)
{
    char dir[1024], tmp[1100];
    snprintf(dir, sizeof dir, "%s", path);
    char *sl = strrchr(dir, '/');
    if (sl && sl != dir) {
        *sl = '\0';
        persist_mkdir_p(dir);
    }
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return -1;
    const char *p = data;
    size_t left = len;
    while (left > 0) {
        ssize_t w = write(fd, p, left);
        if (w < 0) {
            if (errno == EINTR)
                continue;
            int e = errno;
            close(fd);
            unlink(tmp);
            errno = e;
            return -1;
        }
        p += w;
        left -= (size_t)w;
    }
    fsync(fd); /* los datos llegan al disco antes de que el nombre apunte a ellos */
    if (close(fd) != 0 || rename(tmp, path) != 0) {
        int e = errno;
        unlink(tmp);
        errno = e;
        return -1;
    }
    return 0;
}

char *persist_read_file(const char *path, size_t max, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    char *buf = malloc(max + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t n = fread(buf, 1, max + 1, f);
    fclose(f);
    if (n > max) { /* mayor que el límite: se trata como corrupto */
        free(buf);
        return NULL;
    }
    buf[n] = '\0';
    if (len)
        *len = n;
    return buf;
}

int json_num_in(const char *js, const jtok_t *t, int obj, const char *key, double lo, double hi, double *v)
{
    int i = json_obj_get(js, t, obj, key);
    if (i < 0)
        return 0;
    double x;
    if (!json_num(js, t, i, &x) || !(x >= lo && x <= hi))
        return -1;
    *v = x;
    return 1;
}

bool json_get_str(const char *js, const jtok_t *t, int obj, const char *key, char *buf, size_t n)
{
    int i = json_obj_get(js, t, obj, key);
    return i >= 0 && t[i].type == J_STR && json_str(js, t, i, buf, n);
}

/* ---------------------------------------------------------------------- */
struct saver {
    pthread_mutex_t m;
    pthread_cond_t cv;
    pthread_t th;
    bool started, dirty, stop;
    double delay_s, deadline;
    void (*fn)(void *);
    void *ctx;
};

static double mono_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static void *saver_thread(void *arg)
{
    saver_t *s = arg;
    pthread_mutex_lock(&s->m);
    while (!s->stop) {
        if (!s->dirty) {
            pthread_cond_wait(&s->cv, &s->m);
            continue;
        }
        double wait = s->deadline - mono_now();
        if (wait > 0) {
            struct timespec ts;
            clock_gettime(CLOCK_MONOTONIC, &ts);
            double abs = (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9 + wait;
            ts.tv_sec = (time_t)abs;
            ts.tv_nsec = (long)((abs - floor(abs)) * 1e9);
            pthread_cond_timedwait(&s->cv, &s->m, &ts);
            continue;
        }
        s->dirty = false;
        pthread_mutex_unlock(&s->m);
        s->fn(s->ctx); /* fuera del cerrojo: touch() nunca espera al disco */
        pthread_mutex_lock(&s->m);
    }
    pthread_mutex_unlock(&s->m);
    return NULL;
}

saver_t *saver_create(double delay_s, void (*fn)(void *), void *ctx)
{
    saver_t *s = calloc(1, sizeof *s);
    if (!s)
        return NULL;
    pthread_mutex_init(&s->m, NULL);
    pthread_condattr_t ca;
    pthread_condattr_init(&ca);
    pthread_condattr_setclock(&ca, CLOCK_MONOTONIC);
    pthread_cond_init(&s->cv, &ca);
    pthread_condattr_destroy(&ca);
    s->delay_s = delay_s;
    s->fn = fn;
    s->ctx = ctx;
    s->started = pthread_create(&s->th, NULL, saver_thread, s) == 0;
    return s;
}

void saver_touch(saver_t *s)
{
    if (!s)
        return;
    pthread_mutex_lock(&s->m);
    if (!s->dirty) {
        s->dirty = true;
        s->deadline = mono_now() + s->delay_s;
        pthread_cond_signal(&s->cv);
    }
    pthread_mutex_unlock(&s->m);
}

void saver_flush(saver_t *s)
{
    if (!s)
        return;
    pthread_mutex_lock(&s->m);
    bool d = s->dirty;
    s->dirty = false;
    pthread_mutex_unlock(&s->m);
    if (d)
        s->fn(s->ctx);
}

void saver_destroy(saver_t *s)
{
    if (!s)
        return;
    pthread_mutex_lock(&s->m);
    s->stop = true;
    pthread_cond_signal(&s->cv);
    pthread_mutex_unlock(&s->m);
    if (s->started)
        pthread_join(s->th, NULL);
    saver_flush(s);
    pthread_cond_destroy(&s->cv);
    pthread_mutex_destroy(&s->m);
    free(s);
}
