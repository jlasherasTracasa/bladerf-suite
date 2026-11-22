/*
 * spec_tool.c — Herramienta del modelo del motor de espectro.
 *
 *   spec_tool genrom <fichero.vhd>     genera lab_rom_p.vhd (ventanas BH y Hann, twiddles)
 *   spec_tool selftest                 rangos y exactitud contra una DFT en doble (N 256..8192, 3 ventanas)
 *   spec_tool vec <log2n> <k> <grupos> <escenario> <semilla> <pad> <in.txt> <exp.txt> [win modo ek reinicio]
 *        escenario 0: tonos + ruido; 1: estrés (±fondo de escala aleatorio);
 *        2: tono de fondo de escala en bin entero; 3: mezcla aleatoria con semilla (tonos, ganancia
 *        distinta por grupo, ráfagas, ruido); 4: ruido uniforme aleatorio
 *        win 0 BH / 1 Hann / 2 rect; modo 0 bloque / 1 EMA / 2 máx. / 3 mín.; ek 0..7;
 *        reinicio = nº de grupo antes del cual se escribe SPEC_RESTART (0 = ninguno)
 *        k2 g2 (opcional, k >= 4): cambio de K en caliente: tras la fase 1 y 2n+256 ceros, fase 2 con K = k2 y g2 grupos
 *        (imprime KSW y NSAMP para el banco de pruebas)
 *   spec_tool check <log2n> <k> <pad> <exp.txt> <volcado.txt> [grupos_fase1 k2]
 *        compara el volcado del simulador con el modelo (palabras hex, una por línea,
 *        ignorando las marcas de tiempo y comprobando su incremento = K*N)
 */
#include "spec_model.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t rng_s = 0x9E3779B97F4A7C15ull;
static uint32_t rnd(void)
{
    rng_s ^= rng_s << 13; rng_s ^= rng_s >> 7; rng_s ^= rng_s << 17;
    return (uint32_t)(rng_s >> 11);
}
static double gauss(void)
{
    double u = (rnd() + 1.0) / 4294967297.0, v = (rnd() + 1.0) / 4294967297.0;
    return sqrt(-2.0 * log(u)) * cos(2.0 * M_PI * v);
}

static int genrom(const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return 1;
    fprintf(f, "-- Generado por firmware/model/spec_tool genrom. NO EDITAR A MANO.\n"
               "-- Ventanas Blackman-Harris y Hann Q15 (mitades) y twiddles Q16 del motor de espectro.\n"
               "library ieee;\n    use ieee.std_logic_1164.all;\n    use ieee.numeric_std.all;\n\n"
               "package lab_rom_p is\n"
               "    type win_rom_t is array (natural range <>) of std_logic_vector(15 downto 0);\n"
               "    type tw_rom_t  is array (natural range <>) of std_logic_vector(35 downto 0);\n\n");
    /* Ventanas: mitades de N = 256..8192 concatenadas (BH en 0..8063, Hann en 8064..16127) */
    int total = 0;
    for (int l = SPEC_NMIN_LOG2; l <= SPEC_NMAX_LOG2; l++) total += (1 << l) / 2;
    fprintf(f, "    -- Desplazamiento de la mitad de cada N: 256->0, 512->128, 1024->384, 2048->896, 4096->1920, 8192->3968\n");
    fprintf(f, "    -- La Hann es la misma disposición desplazada %d palabras (WIN_HANN_BASE). La rectangular no tiene tabla.\n", total);
    fprintf(f, "    constant WIN_HANN_BASE : natural := %d;\n", total);
    fprintf(f, "    constant WIN_ROM : win_rom_t(0 to %d) := (\n", 2 * total - 1);
    int cnt = 0;
    for (int win = SPEC_WIN_BH; win <= SPEC_WIN_HANN; win++) {
        for (int l = SPEC_NMIN_LOG2; l <= SPEC_NMAX_LOG2; l++) {
            uint16_t *w = malloc(sizeof(uint16_t) << l);
            spec_window_q15(l, win, w);
            for (int i = 0; i < (1 << l) / 2; i++) {
                cnt++;
                fprintf(f, "        x\"%04X\"%s\n", w[i], cnt == 2 * total ? "" : ",");
            }
            free(w);
        }
    }
    fprintf(f, "    );\n\n");
    for (int e = 2; e <= 12; e += 2) {
        int size = (e == 12) ? 4096 : 3 * (1 << e);
        int psize = (e == 12) ? 4096 : 4 * (1 << e); /* potencia de 2: direccionamiento directo, sin módulo */
        fprintf(f, "    -- e=%d: %s\n", e, e == 12 ? "W_8192^n (solo etapa sola)" : "W_(2^(e+2))^m, m<3*2^e");
        fprintf(f, "    constant TW_ROM_%d : tw_rom_t(0 to %d) := (\n", e, psize - 1);
        for (int m = 0; m < psize; m++) {
            int32_t wr = 0, wi = 0;
            if (m >= size) { /* relleno */ }
            else if (e == 12) spec_twiddle(m, 8192, &wr, &wi);
            else spec_twiddle(m, (int64_t)1 << (e + 2), &wr, &wi);
            fprintf(f, "        x\"%09llX\"%s\n",
                    (((unsigned long long)((unsigned)wr & 0x3FFFF)) << 18) | ((unsigned)wi & 0x3FFFF),
                    m == psize - 1 ? "" : ",");
        }
        fprintf(f, "    );\n\n");
    }
    fprintf(f, "end package;\n");
    fclose(f);
    return 0;
}

static int selftest(void)
{
    int fails = 0;
    for (int win = SPEC_WIN_BH; win <= SPEC_WIN_RECT; win++)
    for (int l = SPEC_NMIN_LOG2; l <= SPEC_NMAX_LOG2; l++) {
        int n = 1 << l;
        int16_t *iq = malloc(sizeof(int16_t) * 2 * (size_t)n);
        int32_t *re = malloc(4 * (size_t)n), *im = malloc(4 * (size_t)n);
        /* 1) estrés: valores extremos aleatorios, sin desbordes */
        for (int trial = 0; trial < 7; trial++) {
            for (int i = 0; i < n; i++) {
                int sel = trial % 3;
                int a = sel == 0 ? (rnd() & 1 ? 2047 : -2048) : sel == 1 ? (int)(rnd() & 4095) - 2048 : 2047;
                int b = sel == 0 ? (rnd() & 1 ? 2047 : -2048) : sel == 1 ? (int)(rnd() & 4095) - 2048 : -2048;
                if (sel == 2 && trial == 5) { a = (i & 1) ? 2047 : -2048; b = a; }
                if (trial == 6) { a = -2048; b = (i & 2) ? 2047 : -2048; } /* continua de fondo de escala (peor caso con rect.) */
                iq[2 * i] = (int16_t)a; iq[2 * i + 1] = (int16_t)b;
            }
            if (spec_fft_frame(l, win, iq, re, im)) { printf("N=%d win %d trial %d: DESBORDE\n", n, win, trial); fails++; }
        }
        /* 2) exactitud: tono + ruido frente a una DFT en doble */
        uint16_t *w = malloc(sizeof(uint16_t) * (size_t)n);
        spec_window_q15(l, win, w);
        double fk = 37.3 * n / 1024.0;
        for (int i = 0; i < n; i++) {
            double ph = 2 * M_PI * fk * i / n;
            iq[2 * i] = (int16_t)lround(1500 * cos(ph) + 3 * gauss());
            iq[2 * i + 1] = (int16_t)lround(1500 * sin(ph) + 3 * gauss());
        }
        spec_fft_frame(l, win, iq, re, im);
        double maxerr = 0, maxref = 0;
        for (int j = 0; j < n; j += 1) {
            unsigned k = spec_bitrev(l, (unsigned)j);
            if (k % 7 != 0 && k != (unsigned)lround(fk)) continue;
            double sr = 0, si = 0;
            for (int i = 0; i < n; i++) {
                double wv = w[i] / 32768.0, th = -2 * M_PI * (double)k * i / n;
                sr += wv * (iq[2 * i] * cos(th) - iq[2 * i + 1] * sin(th));
                si += wv * (iq[2 * i] * sin(th) + iq[2 * i + 1] * cos(th));
            }
            sr *= 0.5; si *= 0.5; /* X_out = 0.5 * FFT */
            double er = hypot(sr - re[j], si - im[j]);
            if (er > maxerr) maxerr = er;
            if (hypot(sr, si) > maxref) maxref = hypot(sr, si);
        }
        printf("N=%5d win %d: estrés sin desbordes; error máx. frente a DFT doble = %.2f (pico %.0f; %.1f dB)\n",
               n, win, maxerr, maxref, 20 * log10(maxerr / maxref));
        if (maxerr / maxref > 1e-3) fails++;
        free(iq); free(re); free(im); free(w);
    }
    printf(fails ? "SELFTEST: FALLO\n" : "SELFTEST: OK\n");
    return fails != 0;
}

static int clip12(double v)
{
    long q = lround(v);
    return q > 2047 ? 2047 : q < -2048 ? -2048 : (int)q;
}

static int make_vec(int l, int k, int groups, int scen, uint32_t seed, int pad, const char *fin, const char *fexp, int win, int mode,
                    int ek, int restart_grp, int k2, int g2)
{
    rng_s ^= (uint64_t)seed * 0x2545F4914F6CDD1Dull;
    int n = 1 << l;
    /* Fase 1: groups x k x n muestras. Con k2 > 0 (cambio de K en caliente): 2n+256 ceros (vaciado de la
     * tubería; no completan ningún grupo si k >= 4) y fase 2: g2 x k2 x n muestras con el estado reiniciado. */
    const size_t ns1 = (size_t)groups * k * n, zz = k2 ? (size_t)2 * n + 256 : 0;
    const size_t ns2 = k2 ? (size_t)g2 * k2 * n : 0;
    size_t ns = ns1 + zz + ns2;
    int16_t *iq = malloc(sizeof(int16_t) * 2 * ns);
    /* escenario 3: parámetros aleatorios (con semilla) por grupo */
    double g_amp[64], g_f1[64], g_f2[64], g_noise[64];
    int g_burst[64];
    for (int g = 0; g < 64; g++) {
        g_amp[g] = 20.0 + (double)(rnd() % 1900);
        g_f1[g] = ((double)(rnd() % 20000) / 10000.0 - 1.0) * 0.5;
        g_f2[g] = ((double)(rnd() % 20000) / 10000.0 - 1.0) * 0.5;
        g_noise[g] = 1.0 + (double)(rnd() % 300);
        g_burst[g] = (int)(rnd() % 4);
    }
    for (size_t i = 0; i < ns; i++) {
        double t = (double)(i % n);
        double a, b;
        const int gi = (int)((i / ((size_t)k * n)) & 63);
        if (scen == 3) {
            double p1 = 2 * M_PI * g_f1[gi] * (double)i, p2 = 2 * M_PI * g_f2[gi] * (double)i;
            double amp2 = (g_burst[gi] == 0 && ((i / (size_t)n) & 1)) ? 0.0 : g_amp[gi] * 0.3;
            a = g_amp[gi] * cos(p1) + amp2 * cos(p2) + g_noise[gi] * gauss();
            b = g_amp[gi] * sin(p1) + amp2 * sin(p2) + g_noise[gi] * gauss();
        } else if (scen == 4) {
            a = (double)(int)(rnd() % 4096) - 2048.0; b = (double)(int)(rnd() % 4096) - 2048.0;
        } else if (scen == 0) {
            double p1 = 2 * M_PI * 0.1013 * (double)i, p2 = 2 * M_PI * (-0.2371) * (double)i;
            a = 1000 * cos(p1) + 40 * cos(p2) + 12 * gauss();
            b = 1000 * sin(p1) + 40 * sin(p2) + 12 * gauss();
        } else if (scen == 1) {
            a = (rnd() & 1) ? 2047 : -2048; b = (rnd() & 1) ? 2047 : -2048;
        } else {
            double ph = 2 * M_PI * (double)(n / 8) * t / n; /* tono de fondo de escala en bin entero */
            a = 2047 * cos(ph); b = 2047 * sin(ph);
        }
        iq[2 * i] = (int16_t)clip12(a); iq[2 * i + 1] = (int16_t)clip12(b);
        if (i >= ns1 && i < ns1 + zz) iq[2 * i] = iq[2 * i + 1] = 0;
    }
    FILE *fi = fopen(fin, "w"), *fe = fopen(fexp, "w");
    if (!fi || !fe) return 1;
    for (size_t i = 0; i < ns; i++) fprintf(fi, "%d %d\n", iq[2 * i], iq[2 * i + 1]);
    uint32_t *out = malloc(4 * (size_t)(SPEC_HDR_WORDS + n + 4096));
    spec_cfg_t cfg = { l, k, win, mode, ek, pad };
    spec_state_t st;
    spec_state_init(&st, &cfg);
    for (int g = 0; g < groups; g++) {
        if (restart_grp && g == restart_grp) spec_state_restart(&st);
        int tot = spec_group(&st, iq + 2 * (size_t)g * k * n, (uint32_t)g, 0, 0, out);
        if (tot < 0) { fprintf(stderr, "desborde en el modelo\n"); return 2; }
        for (int i = 0; i < tot; i++) fprintf(fe, "%08X\n", out[i]);
    }
    if (k2) {
        spec_state_free(&st);
        cfg.k = k2;
        spec_state_init(&st, &cfg);
        for (int g = 0; g < g2; g++) {
            int tot = spec_group(&st, iq + 2 * (ns1 + zz + (size_t)g * k2 * n), (uint32_t)g, 0, 0, out);
            if (tot < 0) { fprintf(stderr, "desborde en el modelo\n"); return 2; }
            for (int i = 0; i < tot; i++) fprintf(fe, "%08X\n", out[i]);
        }
        printf("KSW=%zu NSAMP=%zu\n", ns1 + zz, ns);
    } else printf("NSAMP=%zu\n", ns);
    fclose(fi); fclose(fe);
    spec_state_free(&st);
    return 0;
}

static int check(int l, int k, int pad, const char *fexp, const char *fdump, int g1, int k2)
{
    int n = 1 << l, tot = SPEC_HDR_WORDS + n;
    if (pad) tot = (tot + SPEC_PAD_WORDS - 1) / SPEC_PAD_WORDS * SPEC_PAD_WORDS;
    FILE *fe = fopen(fexp, "r"), *fd = fopen(fdump, "r");
    if (!fe || !fd) { printf("no se pueden abrir los ficheros\n"); return 1; }
    unsigned ew, dw;
    long idx = 0, bad = 0, groups = 0;
    uint64_t prev_ts = 0;
    int ts_ok = 1;
    while (fscanf(fe, "%x", &ew) == 1) {
        if (fscanf(fd, "%x", &dw) != 1) { printf("volcado más corto que el esperado (palabra %ld)\n", idx); return 1; }
        long pos = idx % tot;
        if (pos == 4 || pos == 5) { /* marca de tiempo: no comparar, solo recoger */
            static uint32_t lo;
            if (pos == 4) lo = dw;
            else {
                uint64_t ts = ((uint64_t)dw << 32) | lo;
                if (k2 && groups == g1) { k = k2; prev_ts = ts; } /* cambio de K en caliente: la marca se reinicia */
                else if (groups > 0 && ts - prev_ts != (uint64_t)k * n) { ts_ok = 0; printf("ts: delta %llu != %d\n", (unsigned long long)(ts - prev_ts), k * n); }
                prev_ts = ts;
            }
        } else if (ew != dw) {
            if (bad < 8) printf("diferencia en palabra %ld (trama %ld, pos %ld): modelo %08X, HDL %08X\n", idx, idx / tot, pos, ew, dw);
            bad++;
        }
        idx++;
        if (idx % tot == 0) groups++;
    }
    printf("%ld palabras (%ld tramas): %ld diferencias; marcas de tiempo %s\n", idx, groups, bad, ts_ok ? "OK" : "MAL");
    return bad || !ts_ok;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && !strcmp(argv[1], "genrom")) return genrom(argv[2]);
    if (argc >= 2 && !strcmp(argv[1], "selftest")) return selftest();
    if (argc >= 10 && !strcmp(argv[1], "vec"))
        return make_vec(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]), (uint32_t)atoi(argv[6]), atoi(argv[7]), argv[8],
                        argv[9], argc > 10 ? atoi(argv[10]) : 0, argc > 11 ? atoi(argv[11]) : 0, argc > 12 ? atoi(argv[12]) : 0,
                        argc > 13 ? atoi(argv[13]) : 0, argc > 14 ? atoi(argv[14]) : 0, argc > 15 ? atoi(argv[15]) : 0);
    if (argc >= 7 && !strcmp(argv[1], "check")) return check(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), argv[5], argv[6], argc > 7 ? atoi(argv[7]) : 0, argc > 8 ? atoi(argv[8]) : 0);
    fprintf(stderr, "uso: ver cabecera\n");
    return 2;
}
