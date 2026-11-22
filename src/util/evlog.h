/*
 * evlog.h — Registro de eventos de decodificadores, rotado por día y consultable.
 *
 * Cada evento (línea JSON "type":"dec" del host) se añade a <dir>/events_AAAAMMDD.jsonl
 * (día local). Al cambiar de día se abre un fichero nuevo: la rotación es por nombre, sin
 * renombrar nada. Un límite de disco configurable (max_bytes) borra los días más antiguos
 * cuando la suma de ficheros lo supera; el día en curso no se borra nunca (si él solo
 * supera el límite, se descartan los eventos nuevos y se cuentan).
 *
 * Índice ligero: junto a cada día cerrado se escribe events_AAAAMMDD.idx con el total y los
 * eventos por protocolo ({"total":N,"protos":{"ais":12,…}}). Una consulta con filtro de
 * protocolo se salta los días cuyo índice dice que no lo contienen sin abrir el .jsonl.
 * Sin índice (caída del proceso, ficheros antiguos) el día se lee entero: el índice solo
 * acelera, nunca decide el resultado de otra forma.
 *
 * Consulta paginada (evlog_query): recorre los ficheros por orden cronológico leyendo línea
 * a línea con un búfer fijo (nunca carga un fichero entero), filtra por intervalo de tiempo
 * (campo "t" del evento, segundos Unix), protocolo y subcadena (sin distinguir mayúsculas)
 * y se detiene al llenar la página. El cursor es "AAAAMMDD.desplazamiento_en_bytes" y es
 * opaco para el cliente. Para no bloquear el hilo de red, cada consulta lee como mucho
 * EVLOG_SCAN_MAX bytes; si se agota devuelve un cursor y "partial":true.
 */
#ifndef BLADERF_LAB_EVLOG_H
#define BLADERF_LAB_EVLOG_H

#include "strbuf.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define EVLOG_SCAN_MAX (64u << 20)
#define EVLOG_LINE_MAX 65536

typedef struct evlog evlog_t;

evlog_t *evlog_open(const char *dir, uint64_t max_bytes);
void evlog_close(evlog_t *l);
/* Añade una línea (sin '\n'); solo se guardan las de "type":"dec". */
void evlog_append(evlog_t *l, const char *line, size_t len);
void evlog_append_at(evlog_t *l, const char *line, size_t len, time_t when);
/* Fuerza el cumplimiento del límite de disco ahora. */
void evlog_enforce_limit(evlog_t *l);
unsigned long evlog_dropped(evlog_t *l);
/* GET /api/events/index: {"days":[{"day":"AAAAMMDD","bytes":N,"total":N|null,"protos":{…}|null}],
 * "bytes":N,"max_bytes":N,"dropped":N}. */
void evlog_index_json(evlog_t *l, sb_t *sb);

typedef struct {
    double from, to;      /* segundos Unix; 0 = sin límite */
    char proto[24];       /* "" = todos */
    char q[96];           /* "" = sin filtro de texto */
    int limit;            /* 1..500 (por omisión 100) */
    char cursor[48];      /* "" = desde el principio */
} evq_t;

/* Interpreta la cadena de consulta HTTP (from=&to=&proto=&q=&limit=&cursor=, con %XX y '+').
 * from/to: segundos Unix, AAAA-MM-DD (to incluye todo el día) o AAAA-MM-DDTHH:MM[:SS]. */
int evq_from_query(const char *query, evq_t *q, char *err, size_t errlen);
/* Respuesta: {"events":[…],"next":"cursor"|null,"scanned":bytes,"partial":bool}. 0 o −1 (err). */
int evlog_query(const char *dir, const evq_t *q, sb_t *out, char *err, size_t errlen);

#endif
