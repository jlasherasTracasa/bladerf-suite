/*
 * session.c — Ver session.h.
 */
#include "session.h"

#include "../dsp/channel.h"
#include "../sdr/source.h"
#include "json.h"
#include "persist.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SESS_FILE_MAX (1 << 17)

static bool id_ok(const char *s)
{
    if (!s[0])
        return false;
    for (; *s; s++)
        if (!(islower((unsigned char)*s) || isdigit((unsigned char)*s) || *s == '_'))
            return false;
    return true;
}

void session_json(const session_t *s, sb_t *sb)
{
    sb_puts(sb, "{\"version\":1,\"profile\":");
    if (s->profile[0])
        sb_json_str(sb, s->profile);
    else
        sb_puts(sb, "null");
    if (s->has_rx || s->has_gain || s->gain_mode[0]) {
        const char *sep = "";
        sb_puts(sb, ",\"rx\":{");
        if (s->has_rx) {
            sb_printf(sb, "\"center\":%lld,\"rate\":%u", (long long)s->center_hz, s->rate);
            sep = ",";
        }
        if (s->gain_mode[0]) {
            sb_printf(sb, "%s\"gain_mode\":", sep);
            sb_json_str(sb, s->gain_mode);
            sep = ",";
        }
        if (s->has_gain)
            sb_printf(sb, "%s\"gain\":%d", sep, s->gain_db);
        sb_puts(sb, "}");
    }
    if (s->has_chan) {
        sb_printf(sb, ",\"channel\":{\"freq\":%lld,\"mode\":", (long long)s->chan_freq_hz);
        sb_json_str(sb, s->chan_mode);
        sb_printf(sb, ",\"bw\":%d,\"squelch\":", s->chan_bw_hz);
        if (s->chan_sq_on)
            sb_json_num(sb, s->chan_sq_db, 1);
        else
            sb_puts(sb, "null");
        sb_puts(sb, "}");
    }
    if (s->spectrum_src[0]) {
        sb_puts(sb, ",\"spectrum_src\":");
        sb_json_str(sb, s->spectrum_src);
    }
    sb_puts(sb, ",\"decoders\":[");
    for (int i = 0; i < s->ndec; i++) {
        sb_printf(sb, "%s{\"proto\":", i ? "," : "");
        sb_json_str(sb, s->dec[i].proto);
        sb_printf(sb, ",\"freq\":%lld", (long long)s->dec[i].freq_hz);
        if (s->dec[i].opts[0])
            sb_printf(sb, ",\"opts\":%s", s->dec[i].opts);
        sb_puts(sb, "}");
    }
    sb_puts(sb, "]}\n");
}

int session_parse(const char *js, size_t len, session_t *s)
{
    memset(s, 0, sizeof *s);
    jtok_t *t = malloc(sizeof *t * 1024);
    if (!t)
        return -1;
    int n = json_parse(js, len, t, 1024);
    if (n < 1 || t[0].type != J_OBJ) {
        free(t);
        return -1;
    }
    double v;
    char str[32];
    if (json_get_str(js, t, 0, "profile", str, sizeof str) && id_ok(str))
        snprintf(s->profile, sizeof s->profile, "%s", str);
    int rx = json_obj_get(js, t, 0, "rx");
    if (rx >= 0 && t[rx].type == J_OBJ) {
        double c, r;
        if (json_num_in(js, t, rx, "center", 0, 6e9, &c) > 0 && json_num_in(js, t, rx, "rate", 1, 122.88e6, &r) > 0) {
            s->has_rx = true;
            s->center_hz = (int64_t)c;
            s->rate = (uint32_t)r;
        }
        gain_mode_t gm;
        if (json_get_str(js, t, rx, "gain_mode", str, sizeof str) && gain_mode_parse(str, &gm))
            snprintf(s->gain_mode, sizeof s->gain_mode, "%.11s", str);
        if (json_num_in(js, t, rx, "gain", -100, 100, &v) > 0) {
            s->has_gain = true;
            s->gain_db = (int)v;
        }
    }
    int ch = json_obj_get(js, t, 0, "channel");
    if (ch >= 0 && t[ch].type == J_OBJ) {
        double f;
        if (json_num_in(js, t, ch, "freq", 1, 6e9, &f) > 0 && json_get_str(js, t, ch, "mode", str, sizeof str) &&
            mode_from_name(str) >= 0) {
            s->has_chan = true;
            s->chan_freq_hz = (int64_t)f;
            snprintf(s->chan_mode, sizeof s->chan_mode, "%.7s", str);
            if (json_num_in(js, t, ch, "bw", 100, 2e6, &v) > 0)
                s->chan_bw_hz = (int)v;
            if (json_num_in(js, t, ch, "squelch", -200, 50, &v) > 0) {
                s->chan_sq_on = true;
                s->chan_sq_db = (float)v;
            }
        }
    }
    if (json_get_str(js, t, 0, "spectrum_src", str, sizeof str) &&
        (!strcmp(str, "cpu") || !strcmp(str, "gpu") || !strcmp(str, "fpga")))
        snprintf(s->spectrum_src, sizeof s->spectrum_src, "%.7s", str);
    int da = json_obj_get(js, t, 0, "decoders");
    if (da >= 0 && t[da].type == J_ARR) {
        for (int k = 0; k < t[da].size && s->ndec < SESS_MAX_DEC; k++) {
            int d = json_arr_get(t, da, k);
            double f;
            char proto[24];
            if (d < 0 || t[d].type != J_OBJ || !json_get_str(js, t, d, "proto", proto, sizeof proto) ||
                !id_ok(proto) || json_num_in(js, t, d, "freq", 0, 6e9, &f) <= 0)
                continue;
            char opts[SESS_OPTS_MAX] = "";
            int o = json_obj_get(js, t, d, "opts");
            if (o >= 0 && t[o].type == J_OBJ) {
                int l = t[o].end - t[o].start;
                if (l <= 0 || l >= SESS_OPTS_MAX)
                    continue; /* demasiado grande: mejor no restaurar que restaurar a medias */
                memcpy(opts, js + t[o].start, (size_t)l);
                opts[l] = '\0';
            }
            sess_dec_t *e = &s->dec[s->ndec++];
            e->inst = 0;
            snprintf(e->proto, sizeof e->proto, "%s", proto);
            e->freq_hz = (int64_t)f;
            snprintf(e->opts, sizeof e->opts, "%s", opts);
        }
    }
    free(t);
    return 0;
}

int session_load(const char *path, session_t *s)
{
    memset(s, 0, sizeof *s);
    size_t len;
    char *buf = persist_read_file(path, SESS_FILE_MAX, &len);
    if (!buf) {
        FILE *f = fopen(path, "rb");
        if (!f)
            return 1;
        fclose(f);
        return -1; /* existe pero es ilegible o enorme */
    }
    int r = session_parse(buf, len, s);
    free(buf);
    return r < 0 ? -1 : 0;
}

int session_save(const char *path, const session_t *s)
{
    sb_t sb = {0};
    session_json(s, &sb);
    int r = persist_write_atomic(path, sb.data, sb.len);
    sb_free(&sb);
    return r;
}

bool session_dec_add(session_t *s, int inst, const char *proto, int64_t freq_hz, const char *opts)
{
    if (s->ndec >= SESS_MAX_DEC || strlen(proto) >= sizeof s->dec[0].proto)
        return false;
    if (opts && strlen(opts) >= SESS_OPTS_MAX)
        opts = NULL; /* no se guardan; el decodificador sigue funcionando */
    sess_dec_t *e = &s->dec[s->ndec++];
    e->inst = inst;
    snprintf(e->proto, sizeof e->proto, "%s", proto);
    e->freq_hz = freq_hz;
    snprintf(e->opts, sizeof e->opts, "%s", opts ? opts : "");
    return true;
}

void session_dec_remove(session_t *s, int inst)
{
    for (int i = 0; i < s->ndec; i++)
        if (s->dec[i].inst == inst) {
            memmove(&s->dec[i], &s->dec[i + 1], (size_t)(s->ndec - i - 1) * sizeof s->dec[0]);
            s->ndec--;
            return;
        }
}

void session_dec_retune(session_t *s, int inst, int64_t freq_hz)
{
    for (int i = 0; i < s->ndec; i++)
        if (s->dec[i].inst == inst)
            s->dec[i].freq_hz = freq_hz;
}
