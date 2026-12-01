/*
 * engine.h — Motor de recepción: el hilo DSP que mueve todo.
 *
 * Es dueño exclusivo del hardware (source_t): solo sus hilos (el lector para
 * source_read, el DSP para configurar, y siempre con el lector en pausa si se toca
 * la tasa o la sintonía) llaman a libbladeRF en recepción, así no hay carreras.
 * Los demás hilos (red) piden cambios con engine_request_*() y el motor los
 * aplica entre dos bloques de muestras.
 *
 * Hilos: un LECTOR (source_read en bucle sobre un anillo de 0,25–0,5 s) y el DSP, que
 * consume del anillo. Si el DSP se atrasa más de lo que cabe en el anillo, se
 * descartan bloques enteros (status.stats.drops); los overruns que declara el
 * hardware se cuentan aparte (status.stats.overruns). Ver docs/arquitectura/RENDIMIENTO.md.
 *
 * Por cada bloque de muestras (~20 ms):
 *   1. Toma el bloque más viejo del anillo.
 *   2. Calcula el espectro (CPU o GPU) y lo difunde a todos los clientes. De la
 *      misma trama sale el S-meter de los clientes que no escuchan (sin trabajo por
 *      muestra).
 *   3. Alimenta el detector de señales.
 *   4. dec_host_feed(): reparte el bloque a los decodificadores (no bloquea). El
 *      float sin continua solo se calcula si algún decodificador NARROW lo usa.
 *   5. El canal de audio de los clientes con audio_on (lee el Q11 crudo).
 *   6. Si se está grabando, copia las muestras al grabador SigMF.
 * Y periódicamente envía estado y lista de señales (y dec_host_periodic()).
 */
#ifndef BLADERF_LAB_ENGINE_H
#define BLADERF_LAB_ENGINE_H

#include "common.h"
#include "dsp/channel.h"
#include "decoders/host.h"
#include "dsp/detector.h"
#include "net/server.h"
#include "sdr/source.h"
#include "util/strbuf.h"

typedef struct {
    int64_t center_hz;
    uint32_t rate;
    uint32_t rf_bw;        /* ancho de banda analógico; 0 = automático */
    gain_mode_t gain_mode;
    int gain_db;
    bool biastee;
    int fft_size;
    int fps;
    bool loc_valid;
    double lat, lon;
    float det_snr;         /* umbral del detector de señales (dB) */
    rxfmt_t format;        /* formato de RX por el USB (source.h); 0 = auto */
    bool sc8g_manual;      /* true: sc8g_shift fijo; false: automático */
    int sc8g_shift;        /* 0..3 (solo con sc8g_manual) */
} engine_cfg_t;

/* Campos de engine_cfg_t que se quieren cambiar */
enum {
    CFG_CENTER = 1 << 0,
    CFG_RATE = 1 << 1,
    CFG_RFBW = 1 << 2,
    CFG_GAIN = 1 << 3,
    CFG_BIASTEE = 1 << 4,
    CFG_FFT = 1 << 5,
    CFG_LOC = 1 << 6,
    CFG_DET = 1 << 7,
    CFG_FORMAT = 1 << 8,   /* format, sc8g_manual, sc8g_shift (no entra en CFG_ALL: el primer apply usa el automático) */
    CFG_ALL = 0xFF,
};

typedef struct engine engine_t;

engine_t *engine_create(source_t *src, server_t *srv, const engine_cfg_t *initial, bool use_gpu, const char *recdir);
void engine_destroy(engine_t *e);
int engine_start(engine_t *e);
void engine_stop(engine_t *e);

/* Normaliza y valida una configuración (rangos del hardware, potencias de 2…). */
void engine_sanitize(engine_t *e, engine_cfg_t *c);
void engine_request(engine_t *e, const engine_cfg_t *want, unsigned fields);
void engine_get_config(engine_t *e, engine_cfg_t *out);

/* Barrido rápido (src/sdr/sweep.h). Mientras barre, el motor no hace la ruta normal
 * (espectro, detector, decodificadores, audio, grabación) y difunde mensajes
 * binarios de tipo 4. start valida y encola la orden (la ejecuta el hilo DSP):
 * < 0 con err si el rango o la fuente no lo permiten. stop devuelve al motor a
 * su configuración normal (la última pedida). */
int engine_sweep_start(engine_t *e, int64_t start_hz, int64_t stop_hz, int fft, char *err, size_t errlen);
void engine_sweep_stop(engine_t *e);

/* Fuente del espectro: "cpu"/"gpu" (FFT propia sobre las muestras IQ) o "fpga" (el motor de la
 * imagen lab calcula la FFT y el USB solo lleva tramas de espectro; ver sdr/fpga_lab.h). La
 * conmutación se hace en caliente en el hilo DSP. En modo fpga no hay IQ: audio, grabación y
 * decodificadores esperan; se vuelve solo a CPU/GPU si dejan de llegar tramas. < 0 con err si
 * el valor no es válido o la fuente es un fichero; los fallos de detección (la imagen cargada
 * no es la lab…) llegan después como mensaje "error" y el motor se queda como estaba. */
int engine_set_spectrum_src(engine_t *e, const char *src, char *err, size_t errlen);

/* Carga de la imagen de FPGA "lab" o "stock" en la RAM de la FPGA (volátil; la flash no se toca nunca).
 * engine_set_fpga_images(): ruta de un .rbf o carpeta (o "") y carpetas candidatas (NULL-terminada, máx. 4), y el
 * resultado de la carga inicial hecha en main antes de crear el motor (puede ser NULL); aparece en
 * status.fpga_lab.load = {state: ok|omitido|error, msg, version, sha256}.
 * engine_fpga_load(): pide la carga al hilo DSP (para el flujo, carga ~1-2 s, reaplica toda la configuración y
 * rearranca). < 0 con err si no procede (fichero, grabación o barrido en curso, valor no válido); el resultado
 * llega por "status" y "error" (level info/error). Quien llama debe rechazar antes si hay TX. */
void engine_set_fpga_images(engine_t *e, const char *path, const char *const *dirs, const fpga_load_result_t *first);
int engine_fpga_load(engine_t *e, const char *image, char *err, size_t errlen);

/* Canales de audio (uno por cliente WebSocket) */
void engine_add_client(engine_t *e, int client);
void engine_remove_client(engine_t *e, int client);
bool engine_get_channel(engine_t *e, int client, chan_params_t *p);
/* Señales detectadas ahora (copia bajo cerrojo, hasta max). *center_hz = centro al que se refieren los offsets. */
int engine_get_signals(engine_t *e, det_signal_t *out, int max, int64_t *center_hz);
void engine_set_channel(engine_t *e, int client, const chan_params_t *p);

/* Grabación IQ */
void engine_record(engine_t *e, bool on);
int engine_delete_recording(engine_t *e, const char *name);
/* Límites de disco de las grabaciones, en bytes: tope de la carpeta (0 = sin tope) y espacio
 * libre que debe quedar en el disco (0 = sin reserva). Se aplican al empezar cada grabación. */
void engine_set_rec_limits(engine_t *e, uint64_t max_dir_bytes, uint64_t min_free_bytes);

/* JSON del estado completo (mensaje "status" y GET /api/status). */
void engine_status_json(engine_t *e, sb_t *sb);
/* Envía a un cliente lo último conocido (estado, señales…) al conectar. */
void engine_send_snapshot(engine_t *e, int client);

/* Se llama (desde el hilo DSP) cada vez que la configuración aplicada cambia:
 * main.c lo usa para guardarla en disco y recuperarla al reiniciar. */
void engine_on_config_change(engine_t *e, void (*fn)(void *ctx, const engine_cfg_t *cfg), void *ctx);

/* --- Reproducción de fichero para etiquetar (--replay-fast, --labels) ---
 * replay_fast: la fuente de fichero no guarda el ritmo real, no hace bucle y el lector espera al DSP
 * en vez de descartar bloques (el host debe tener la contrapresión activada, ver host.h).
 * engine_finished() pasa a true cuando se leyó TODO el fichero y todos los bloques se entregaron al
 * host; después hay que esperar a dec_host_flush() para que las instancias terminen. Llamar antes de
 * engine_start().
 * engine_set_label_sink(): fn se llama desde el hilo DSP cada 0,5 s de señal con las señales que
 * detecta un detector propio (independiente del de la interfaz); sample_end = índice de muestra del
 * final del bloque en curso; las frecuencias son offsets respecto a center_hz. Activa el espectro
 * aunque no haya clientes. Antes de engine_start(). */
typedef void (*engine_label_fn)(void *ctx, uint64_t sample_end, double rate, int64_t center_hz,
                                const det_signal_t *sigs, int n);
void engine_set_replay_fast(engine_t *e, bool on);
bool engine_finished(engine_t *e);
/* Muestras leídas de la fuente hasta ahora (= índice de muestra del próximo bloque). */
uint64_t engine_sample_count(engine_t *e);
void engine_set_label_sink(engine_t *e, engine_label_fn fn, void *ctx);

/* Host de decodificadores al que se alimenta cada bloque (puede ser NULL). */
void engine_set_host(engine_t *e, dec_host_t *host);
/* Perfil activo que se publica en "status" (NULL o "" = ninguno). */
void engine_set_profile(engine_t *e, const char *id);

/* Captura de IQ crudo para la calibración del TX (tx_set_rx_capture, ver main.c).
 * engine_capture_iq() la llama un hilo AJENO al DSP: arma una "toma" y espera a que
 * el hilo DSP copie en ella las n primeras muestras (Q11 intercaladas) que lea
 * después. El hilo DSP solo hace un memcpy bajo un mutex propio: no espera a nadie.
 * Exige que la fuente esté ya en freq/rate (engine_wait_tuned). < 0 con err. */
int engine_capture_iq(engine_t *e, int64_t freq, uint32_t rate, int16_t *iq, unsigned n, double timeout_s, char *err,
                      size_t errlen);
/* Pide centro y tasa y espera a que el hilo DSP los aplique (false si pasa timeout_s). */
bool engine_wait_tuned(engine_t *e, int64_t freq, uint32_t rate, double timeout_s);

/* Pruebas: el hilo DSP deja de consumir durante 'seconds' (el lector sigue). Sirve
 * para comprobar que un DSP atrasado descarta bloques enteros y los cuenta en
 * status.stats.drops sin provocar overruns del hardware. */
void engine_debug_stall(engine_t *e, double seconds);

/* Acceso a la fuente para el módulo de transmisión. */
source_t *engine_source(engine_t *e);

#endif
