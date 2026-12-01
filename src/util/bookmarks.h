/*
 * bookmarks.h — Marcadores de frecuencia con nombre.
 *
 * Cada marcador: nombre, frecuencia, modo de demodulación y ancho de canal (opcionales),
 * notas y una etiqueta de grupo (para agrupar en la interfaz: «Radioaficionados», «Aire»…).
 * Se guardan en JSON (bookmarks.json junto a la configuración) con escritura atómica:
 *
 *   {"version":1,"next_id":N,"bookmarks":[{"id":1,"name":"..","freq":Hz,"mode":"nfm",
 *     "bw":12500,"notes":"..","group":".."}]}
 *
 * La tabla vive en memoria bajo un cerrojo: la manejan el hilo de red (órdenes
 * bookmark_*) y el hilo de guardado diferido (persist.h).
 */
#ifndef BLADERF_LAB_BOOKMARKS_H
#define BLADERF_LAB_BOOKMARKS_H

#include "json.h"
#include "strbuf.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BM_MAX 512

typedef struct {
    int id;
    int64_t freq_hz;
    int bw_hz;      /* 0 = el habitual del modo */
    char name[48];
    char mode[8];   /* "" o wfm|nfm|am|usb|lsb|cw */
    char group[32];
    char notes[160];
} bookmark_t;

typedef struct bookmarks bookmarks_t;

bookmarks_t *bm_create(void);
void bm_destroy(bookmarks_t *b);
/* Toma los campos de un objeto JSON (obj = índice del token). Valida: nombre no vacío, freq en
 * (0, 6e9], bw en [0, 2e6], modo conocido. Si trae "id" de un marcador existente lo sustituye;
 * si no, crea uno nuevo. Devuelve el id o −1 con err. */
int bm_add_json(bookmarks_t *b, const char *js, const jtok_t *t, int obj, char *err, size_t errlen);
int bm_remove(bookmarks_t *b, int id);   /* 0 o −1 si no existe */
int bm_count(bookmarks_t *b);
/* Mensaje {"type":"bookmarks","list":[…]}, ordenado por frecuencia. */
void bm_json(bookmarks_t *b, sb_t *sb);
/* Fichero: load 0 ok, 1 no existe, −1 corrupto (la tabla queda vacía); save 0 o −1. */
int bm_load(bookmarks_t *b, const char *path);
int bm_save(bookmarks_t *b, const char *path);

#endif
