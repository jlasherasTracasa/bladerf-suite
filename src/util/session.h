/*
 * session.h — Estado de sesión persistente (qué estaba sintonizado al cerrar).
 *
 * Se guarda en JSON (session.json junto a config.json, o --state <ruta>) con escritura
 * atómica (persist.h) y se restaura al arrancar. Contenido:
 *
 *   {"version":1,"profile":"ais"|null,
 *    "rx":{"center":Hz,"rate":sps,"gain_mode":"auto","gain":dB},
 *    "channel":{"freq":Hz,"mode":"nfm","bw":Hz,"squelch":dBFS|null},
 *    "spectrum_src":"cpu|gpu|fpga",
 *    "decoders":[{"proto":"ais","freq":Hz,"opts":{...}}]}
 *
 * Solo se guardan los decodificadores MANUALES (owner 0): los de perfil los recrea el
 * perfil y los de TV los recrea la orden tv.
 *
 * Robustez: el fichero puede estar corrupto, truncado o escrito por otra versión. El
 * análisis (session_parse) devuelve −1 si no es un objeto JSON y, si lo es, IGNORA los
 * campos desconocidos y los que estén fuera de rango (cada campo se valida por separado:
 * un valor roto no invalida al resto). Los rangos son los de las órdenes WebSocket.
 */
#ifndef BLADERF_LAB_SESSION_H
#define BLADERF_LAB_SESSION_H

#include "strbuf.h"

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define SESS_MAX_DEC 16
#define SESS_OPTS_MAX 512

typedef struct {
    int inst;                 /* instancia viva del host (solo en ejecución, no se guarda) */
    char proto[24];
    int64_t freq_hz;
    char opts[SESS_OPTS_MAX]; /* texto de un objeto JSON, o "" */
} sess_dec_t;

typedef struct {
    char profile[32];                  /* "" = ninguno */
    bool has_rx;
    int64_t center_hz;
    uint32_t rate;
    char gain_mode[12];
    int gain_db;
    bool has_gain;
    bool has_chan;
    int64_t chan_freq_hz;
    char chan_mode[8];
    int chan_bw_hz;                    /* 0 = el habitual del modo */
    bool chan_sq_on;
    float chan_sq_db;
    char spectrum_src[8];              /* "" = sin dato */
    sess_dec_t dec[SESS_MAX_DEC];
    int ndec;
} session_t;

void session_json(const session_t *s, sb_t *sb);
/* 0 si es un objeto JSON (aunque falten campos), −1 si no lo es. s se rellena desde cero. */
int session_parse(const char *js, size_t len, session_t *s);
/* Carga/guarda un fichero. load: 0 ok, 1 no existe, −1 corrupto. */
int session_load(const char *path, session_t *s);
int session_save(const char *path, const session_t *s);

/* Registro de decodificadores manuales (llamar con el cerrojo de quien posee la sesión). */
bool session_dec_add(session_t *s, int inst, const char *proto, int64_t freq_hz, const char *opts);
void session_dec_remove(session_t *s, int inst);
void session_dec_retune(session_t *s, int inst, int64_t freq_hz);

#endif
