/*
 * persist.h — Utilidades de persistencia: escritura atómica y guardado diferido.
 *
 * Escritura atómica: se escribe en "<ruta>.tmp", se hace fsync y se renombra sobre el
 * destino. rename(2) es atómico en POSIX dentro de un mismo sistema de ficheros, así que
 * un lector (o un arranque tras un corte de luz) ve siempre el fichero anterior completo o
 * el nuevo completo, nunca uno a medias.
 *
 * Guardado diferido (saver_t): cada cambio de estado llamaría a escribir a disco; una
 * ráfaga de órdenes (arrastrar el sintonizador, p. ej.) produciría decenas de escrituras.
 * saver_touch() solo marca «sucio» y despierta a un hilo propio que espera una ventana de
 * agrupación (~2 s desde el PRIMER cambio, no deslizante, para que un goteo continuo no
 * retrase el guardado indefinidamente) y entonces llama una vez a fn. Así quien llama
 * (hilo de red) nunca toca el disco, y el hilo DSP tampoco.
 */
#ifndef BLADERF_LAB_PERSIST_H
#define BLADERF_LAB_PERSIST_H

#include "json.h"

#include <stdbool.h>
#include <stddef.h>

/* Crea los directorios intermedios de path (no el último componente si no termina en '/'). */
void persist_mkdir_p(const char *dir);
/* Escribe data en path de forma atómica (crea el directorio padre). 0 o −1 (errno). */
int persist_write_atomic(const char *path, const void *data, size_t len);
/* Lee un fichero entero (hasta max bytes, terminado en '\0'). NULL si no existe o es mayor. */
char *persist_read_file(const char *path, size_t max, size_t *len);
/* Número JSON acotado: 1 si está y es válido, 0 si no está, −1 si está pero es NaN o está fuera de
 * [lo, hi] (mismo contrato que num_in de main.c). */
int json_num_in(const char *js, const jtok_t *t, int obj, const char *key, double lo, double hi, double *v);
/* Cadena JSON de una clave de obj (0 = no está o no es cadena). */
bool json_get_str(const char *js, const jtok_t *t, int obj, const char *key, char *buf, size_t n);

typedef struct saver saver_t;
saver_t *saver_create(double delay_s, void (*fn)(void *ctx), void *ctx);
void saver_touch(saver_t *s);
/* Ejecuta fn ahora (en el hilo que llama) si hay cambios pendientes. */
void saver_flush(saver_t *s);
/* Vuelca lo pendiente y une el hilo. */
void saver_destroy(saver_t *s);

#endif
