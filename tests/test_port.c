/*
 * test_port.c — Puerto por defecto aleatorio (N5).
 *
 * Sin --port el servidor hace bind al puerto 0 y el sistema elige uno libre; la URL completa se imprime
 * en stdout. Se lanzan DOS instancias a la vez (con --replay, sin hardware) y se comprueba que los
 * puertos son distintos y que ambas responden a GET /api/status. Con --port fijo se respeta ese puerto.
 * Solo corre si existe ../bladerf-lab junto al ejecutable del test.
 */
#include "test_util.h"

#include <arpa/inet.h>
#include <libgen.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct { pid_t pid; int port; char log[300]; } inst_t;

static int http_status(int port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port)};
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) < 0) {
        close(fd);
        return 0;
    }
    const char *rq = "GET /api/status HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n";
    if (write(fd, rq, strlen(rq)) < 0) {
        close(fd);
        return 0;
    }
    char buf[256] = "";
    ssize_t n = read(fd, buf, sizeof buf - 1);
    close(fd);
    return n > 12 && strncmp(buf, "HTTP/1.1 200", 12) == 0 ? 200 : -1;
}

static int port_from_log(const char *log)
{
    FILE *f = fopen(log, "r");
    char line[400];
    int port = 0;
    while (f && fgets(line, sizeof line, f)) {
        const char *p = strstr(line, "escuchando en:  http://127.0.0.1:");
        if (p)
            port = atoi(p + strlen("escuchando en:  http://127.0.0.1:"));
    }
    if (f)
        fclose(f);
    return port;
}

static void start(inst_t *in, const char *exe, const char *dir, const char *meta, const char *tag, const char *fixed)
{
    snprintf(in->log, sizeof in->log, "%s/%s.log", dir, tag);
    char rec[300];
    snprintf(rec, sizeof rec, "%s/rec_%s", dir, tag);
    in->pid = fork();
    if (in->pid == 0) {
        if (!freopen(in->log, "w", stdout))
            _exit(126);
        dup2(fileno(stdout), 2);
        if (fixed)
            execl(exe, exe, "--replay", meta, "--config", "none", "--recdir", rec, "--no-gpu", "--port", fixed, (char *)NULL);
        else
            execl(exe, exe, "--replay", meta, "--config", "none", "--recdir", rec, "--no-gpu", (char *)NULL);
        _exit(127);
    }
    in->port = 0;
    for (int i = 0; i < 100 && !in->port; i++) { /* hasta 10 s */
        usleep(100000);
        in->port = port_from_log(in->log);
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    char tmp[300], exe[400], dir[400], cmd[2048];
    snprintf(tmp, sizeof tmp, "%s", argv[0]);
    snprintf(exe, sizeof exe, "%s/../bladerf-lab", dirname(tmp));
    if (access(exe, X_OK) != 0) {
        printf("test_port: no existe %s, se omite\n", exe);
        return TEST_SUMMARY();
    }
    snprintf(tmp, sizeof tmp, "%s", argv[0]);
    snprintf(dir, sizeof dir, "%s/port_tmp", dirname(tmp));
    snprintf(cmd, sizeof cmd, "rm -rf %s; mkdir -p %s; %s --gen rds --gen-freq 100400000 --gen-center 100000000 --gen-rate 2400000 --out %s/fm >/dev/null",
             dir, dir, exe, dir);
    if (system(cmd) != 0) {
        printf("no se pudo generar la señal de prueba\n");
        return 1;
    }
    char meta[450];
    snprintf(meta, sizeof meta, "%s/fm.sigmf-meta", dir);

    inst_t a, b;
    start(&a, exe, dir, meta, "a", NULL);
    start(&b, exe, dir, meta, "b", NULL);
    CHECK(a.port > 0 && b.port > 0);
    CHECK(a.port != b.port);
    CHECK(a.port != 8090 || b.port != 8090);
    CHECK_EQ(http_status(a.port), 200);
    CHECK_EQ(http_status(b.port), 200);
    kill(a.pid, SIGTERM);
    kill(b.pid, SIGTERM);
    waitpid(a.pid, NULL, 0);
    waitpid(b.pid, NULL, 0);

    /* --port fijo (uno libre que acabamos de ver) se respeta */
    char fixed[16];
    snprintf(fixed, sizeof fixed, "%d", a.port);
    inst_t c;
    start(&c, exe, dir, meta, "c", fixed);
    CHECK_EQ(c.port, a.port);
    CHECK_EQ(http_status(c.port), 200);
    kill(c.pid, SIGTERM);
    waitpid(c.pid, NULL, 0);

    snprintf(cmd, sizeof cmd, "rm -rf %s", dir);
    if (system(cmd) != 0)
        printf("aviso: no se pudo borrar %s\n", dir);
    return TEST_SUMMARY();
}
