/*
 * fpga_lab.h — Cliente de la imagen de FPGA "lab" (hosted + banco de registros
 * Wishbone + motor de espectro). Ver docs/hardware/FIRMWARE.md.
 *
 * Qué ofrece (todo con libbladeRF 2.6.1 sin parchear):
 *   1. Detección SEGURA de la imagen lab. La imagen de serie tiene el bus
 *      Wishbone sin conectar y un acceso Wishbone la dejaría colgada hasta
 *      reiniciar el Nios, así que antes de tocar el bus se comprueban dos cosas
 *      que son seguras en cualquier imagen:
 *        a) la versión de FPGA (paquete NIOS VERSION): la lab es 0.16.101 y la
 *           de serie 0.16.0;
 *        b) los bits 27:24 de la lectura de config_gpio valen 0xA (solo la lab).
 *      Solo si ambas coinciden se lee el registro ID (0x4C414231) por Wishbone.
 *   2. Configuración del motor: N (2^10..2^13), K tramas promediadas, relleno,
 *      borrado de contadores, y selección de rx_mux = 3 (vía config_gpio).
 *   3. Intérprete del flujo de muestras SC16 que sale del motor: sincroniza por
 *      el número mágico, valida la cabecera y entrega tramas con las potencias
 *      acumuladas, y las convierte a dBFS con el mismo criterio que
 *      src/dsp/spectrum.c (un tono complejo de amplitud de fondo de escala = 0 dBFS).
 *
 * El acceso al hardware pasa por fpga_lab_io_t: así se puede probar sin placa
 * (tests/test_fpga_lab.c) y la integración con libbladeRF es un adaptador de
 * cuatro funciones (fpga_lab_io_bladerf, compilado solo si se define
 * FPGA_LAB_WITH_LIBBLADERF para no obligar a enlazar libbladeRF a las pruebas).
 *
 * Escala de la trama (derivación en docs/hardware/FIRMWARE.md §escala):
 *   X_hw = 0.5 · FFT_N(x · w)   con x en cuentas Q11 (±2048) y w la ventana
 *   Blackman-Harris simétrica de N puntos (cuantizada a Q15 en la FPGA)
 *   acc  = Σ_{K tramas} |X_hw|²   (entero exacto; la palabra lleva M·2^E)
 *   dBFS = 10·log10( 4·acc / K ) − 20·log10( 2048 · Σw )
 */
#ifndef BLADERF_LAB_FPGA_LAB_H
#define BLADERF_LAB_FPGA_LAB_H

#include "../common.h"

#define FPGA_LAB_ID_VALUE 0x4C414231u
#define FPGA_LAB_VERSION_PATCH_MIN 100 /* 0.16.101 = lab 1.1; la de serie es 0.16.0 */
#define FPGA_LAB_GPIO_MARK_MASK (0xFu << 24)
#define FPGA_LAB_GPIO_MARK_VALUE (0xAu << 24)
#define FPGA_LAB_GPIO_RXMUX_MASK (0x7u << 8)
#define FPGA_LAB_RXMUX_SPECTRUM 3u

/* Registros: dirección de byte para bladerf_wishbone_master_read/write = 4 * índice */
enum {
    FPGA_LAB_REG_ID = 0, FPGA_LAB_REG_VERSION = 1, FPGA_LAB_REG_FEATURES = 2,
    FPGA_LAB_REG_SCRATCH = 3, FPGA_LAB_REG_SCRATCH_N = 4,
    FPGA_LAB_REG_LOG2N = 5, FPGA_LAB_REG_K = 6, FPGA_LAB_REG_CTRL = 7,
    FPGA_LAB_REG_CNT_SAMPLES = 8, FPGA_LAB_REG_CNT_FIFO_OVF = 9, FPGA_LAB_REG_CNT_FFT = 10,
    FPGA_LAB_REG_CNT_SPEC = 11, FPGA_LAB_REG_CNT_LATE = 12, FPGA_LAB_REG_CNT_WORDS = 13,
    FPGA_LAB_REG_STATUS = 14, FPGA_LAB_REG_CLEAR = 15,
    /* Nuevos en lab 1.2 (FPGA 0.16.102). En la 1.1 no existen y leen 0xBAD0BAD0: solo se tocan tras
     * comprobar VERSION >= FPGA_LAB_VERSION_1_2 (fpga_lab_t.v12). */
    FPGA_LAB_REG_CAPS = 16, FPGA_LAB_REG_SYNTH = 17, FPGA_LAB_REG_CNT_ADC_SAT = 18,
    FPGA_LAB_REG_SAT_WIN = 19, FPGA_LAB_REG_CNT_SPEC_DROP = 20,
    FPGA_LAB_REG_TIME_LO = 21, FPGA_LAB_REG_TIME_HI = 22,
    /* Nuevos en lab 1.3 (FPGA 0.16.103, FIRMWARE.md §17): ganancia digital del modo SC8 y su recorte */
    FPGA_LAB_REG_GAIN8 = 23, FPGA_LAB_REG_CNT_SAT8 = 24,
    FPGA_LAB_REG_MAX = 24
};

#define FPGA_LAB_VERSION_1_1 0x00010001u
#define FPGA_LAB_VERSION_1_2 0x00010002u
#define FPGA_LAB_VERSION_1_3 0x00010003u
/* Máscaras de CAPS (registro 16) */
#define FPGA_LAB_CAP_SPECTRUM (1u << 0)
#define FPGA_LAB_CAP_ADC_SAT (1u << 1)
#define FPGA_LAB_CAP_TIMESTAMP (1u << 2)
#define FPGA_LAB_CAP_SPEC_DROP (1u << 3)
#define FPGA_LAB_CAP_GAIN8 (1u << 8) /* registros 23 (GAIN8) y 24 (CNT_SAT8) */
#define FPGA_LAB_SAT_WIN_SAMPLES 65536.0 /* tamaño de la ventana de SAT_WIN */

#define FPGA_SPEC_MAGIC0 0x4C415031u
#define FPGA_SPEC_MAGIC1 0xB3BEAFCEu
#define FPGA_SPEC_HDR_WORDS 8
#define FPGA_SPEC_NMAX 8192

/* Acceso al dispositivo. Todas devuelven 0 si van bien, < 0 si no. */
typedef struct {
    void *ctx;
    int (*fpga_version)(void *ctx, uint32_t *major, uint32_t *minor, uint32_t *patch);
    int (*gpio_read)(void *ctx, uint32_t *val);
    int (*gpio_write)(void *ctx, uint32_t val);
    int (*wb_read)(void *ctx, uint32_t byte_addr, uint32_t *val);
    int (*wb_write)(void *ctx, uint32_t byte_addr, uint32_t val);
} fpga_lab_io_t;

typedef struct {
    fpga_lab_io_t io;
    bool present;          /* imagen lab detectada y verificada */
    uint32_t version;      /* registro VERSION */
    uint32_t features;     /* registro FEATURES */
    bool v12;              /* VERSION >= 1.2: existen los registros 16..22 */
    uint32_t caps;         /* CAPS (0 en la 1.1) */
    uint32_t synth;        /* SYNTH (0 en la 1.1) */
} fpga_lab_t;

/* Telemetría de la 1.2 (fpga_lab_read_telemetry). Con una 1.1 todo queda a 0 y la función devuelve -1. */
typedef struct {
    uint32_t adc_sat;      /* muestras saturadas desde el último CLEAR */
    uint32_t sat_win;      /* saturadas en la última ventana de 65536 muestras */
    uint32_t spec_drop;    /* tramas de espectro con palabras perdidas */
    double sat_pct;        /* 100·sat_win/65536 */
} fpga_lab_telem_t;

typedef struct {
    uint32_t samples, fifo_ovf, fft_frames, spec_frames, late, words;
    bool active;
} fpga_lab_counters_t;

/* Detección segura. Devuelve 1 si es la imagen lab (y rellena lab), 0 si no lo es
 * (imagen de serie u otra: NO se ha tocado el bus Wishbone) y < 0 si hay un error
 * de comunicación o la imagen anuncia ser lab pero el registro ID no coincide. */
int fpga_lab_probe(const fpga_lab_io_t *io, fpga_lab_t *lab, char *err, size_t errlen);

/* Escritura y lectura de un registro de la lab (solo si lab->present). */
int fpga_lab_reg_read(const fpga_lab_t *lab, int index, uint32_t *val);
int fpga_lab_reg_write(const fpga_lab_t *lab, int index, uint32_t val);

/* Comprobación de extremo a extremo del bus: escribe patrones en SCRATCH y los lee. */
int fpga_lab_selftest(const fpga_lab_t *lab, char *err, size_t errlen);

/* Configura el motor (log2n 10..13, k 1..65535, pad = completar a múltiplos de 2048 palabras). */
int fpga_lab_config_spectrum(const fpga_lab_t *lab, int log2n, int k, bool pad);

/* Activa (true) o desactiva (false) el modo espectro: rx_mux = 3 o 0 en config_gpio
 * (lectura-modificación-escritura, no toca el resto de bits). Al activarlo también borra los contadores.
 *
 * SECUENCIA RECOMENDADA DE ARRANQUE (medida en hardware, ver docs/hardware/FIRMWARE.md §16): configurar N/K,
 * habilitar RX CON rx_mux = 0, leer unos búferes (el flujo USB ya está en marcha) y SOLO ENTONCES llamar
 * a esta función con true; no hacer accesos de control entre `enable_module` y las primeras lecturas.
 * Si se activa el modo antes de habilitar RX, la FIFO de la FPGA se llena durante el arranque del flujo
 * USB y se pierde una trama (y el parser descarta palabras hasta resincronizar). */
int fpga_lab_set_spectrum_mode(const fpga_lab_t *lab, bool on);

/* Solo lab >= 1.2. Los registros 18..20 (devuelve < 0 en la 1.1 sin tocar el bus). */
int fpga_lab_read_telemetry(const fpga_lab_t *lab, fpga_lab_telem_t *t);
/* Marca de tiempo de 64 bit (muestras del canal 0 desde la carga de la FPGA): lee TIME_LO y DESPUÉS
 * TIME_HI (la lectura de LO congela HI; en el orden contrario un acarreo daría ±2^32). Solo >= 1.2. */
int fpga_lab_read_time(const fpga_lab_t *lab, uint64_t *t);

/* Solo lab >= 1.3 con CAPS bit 8. GAIN8 (reg. 23, bits [1:0]): I y Q se multiplican por 2^s (s = 0..3)
 * antes de tomar los 8 bit altos; solo actúa en SC8. CNT_SAT8 (reg. 24): muestras SC8 recortadas por esa
 * ganancia desde el último CLEAR (32 bit, da la vuelta: usar diferencias). */
bool fpga_lab_has_gain8(const fpga_lab_t *lab);
int fpga_lab_gain8_set(const fpga_lab_t *lab, unsigned shift);
int fpga_lab_gain8_get(const fpga_lab_t *lab, unsigned *shift);
int fpga_lab_read_sat8(const fpga_lab_t *lab, uint32_t *cnt);

/* Cambia SOLO K con el flujo en marcha, sin tocar rx_mux ni parar RX (FIRMWARE.md §16.6: el motor se
 * reinicia internamente; se pierde la trama en acumulación y se trunca la que se esté leyendo; el
 * intérprete resincroniza por la magia y cuenta un hueco). Exige lab >= 1.2 (en la 1.1 el mismo
 * mecanismo de reinicio existe pero no está verificado en placa: devuelve -1 y el llamador usa la
 * secuencia completa). Un cambio de N sí exige la secuencia completa. */
int fpga_lab_set_k_hot(const fpga_lab_t *lab, int k);

/* Palabras por trama con relleno (múltiplo de 2048) para N = 2^log2n. */
int fpga_lab_frame_words(int log2n);

int fpga_lab_read_counters(const fpga_lab_t *lab, fpga_lab_counters_t *c);
int fpga_lab_clear_counters(const fpga_lab_t *lab);

/* ---- Intérprete de tramas ------------------------------------------------ */

typedef struct {
    int n;               /* puntos de la FFT */
    int k;               /* tramas promediadas */
    uint32_t group;      /* contador de trama de la FPGA */
    uint64_t ts;         /* índice de la primera muestra del grupo desde el arranque del motor (avanza K*N por trama); no es el timestamp del AD9361 */
    bool dropped;        /* la FPGA perdió una trama antes de esta */
    uint32_t total_words;/* palabras de la trama en el flujo, con relleno */
    uint32_t power[FPGA_SPEC_NMAX]; /* palabras {E[5:0], M[25:0]}, orden fftshift (bin -N/2 ... N/2-1) */
} fpga_lab_frame_t;

typedef void (*fpga_lab_frame_fn)(void *ctx, const fpga_lab_frame_t *f);

typedef struct fpga_lab_parser fpga_lab_parser_t;
fpga_lab_parser_t *fpga_lab_parser_create(fpga_lab_frame_fn cb, void *ctx);
void fpga_lab_parser_destroy(fpga_lab_parser_t *p);

/* Entrega pares I,Q (int16, formato SC16_Q11 tal como llega de sync_rx). Una
 * palabra de 32 bits = (uint16)I | (uint16)Q << 16. */
void fpga_lab_parser_feed_iq(fpga_lab_parser_t *p, const int16_t *iq, size_t nsamples);
void fpga_lab_parser_feed_words(fpga_lab_parser_t *p, const uint32_t *w, size_t n);

/* Estadísticas: tramas entregadas, palabras desechadas buscando sincronía, huecos de contador. */
void fpga_lab_parser_stats(const fpga_lab_parser_t *p, uint64_t *frames, uint64_t *skipped_words, uint64_t *gaps);

/* Palabra {E,M} -> potencia acumulada (double, exacta hasta 26 bits de mantisa). */
double fpga_lab_power_value(uint32_t word);

/* Suma de la ventana Blackman-Harris Q15 de N puntos (la de la FPGA) en unidades de 1.0 = máximo. */
double fpga_lab_window_sum(int n);

/* Convierte una trama a dBFS (n valores, bin -N/2 ... N/2-1, igual que spectrum.c tras el fftshift). */
void fpga_lab_frame_to_dbfs(const fpga_lab_frame_t *f, float *db);

/* dBFS de una potencia acumulada concreta, para un N y un K dados. */
double fpga_lab_power_to_dbfs(double acc, int n, int k);

/* ---- Integración con el motor (fuente de espectro alternativa) ------------ */

/* Origen del espectro, byte [1] del mensaje binario tipo 1 (antes solo 0/1 = CPU/GPU). */
enum { SPEC_SRC_CPU = 0, SPEC_SRC_GPU = 1, SPEC_SRC_FPGA = 2 };

/* Elige N (2^log2n, 1024..8192) y K para una cascada de 'fps' imágenes/s a la tasa 'rate':
 * K = rate/(fps·N) (un grupo de K tramas de FFT por imagen), con el mínimo que mantiene el
 * flujo USB por debajo de FPGA_LAB_MAX_WORDS_PER_S (docs/hardware/FIRMWARE.md §16.4). 'fft' es
 * el tamaño pedido a la interfaz: se acota a 1024..8192. Devuelve las palabras por trama con
 * relleno (múltiplo de 2048) o < 0 si los parámetros no son válidos. */
#define FPGA_LAB_MAX_WORDS_PER_S 3000000.0
int fpga_lab_choose_params(int fft, double rate, int fps, int *log2n, int *k);

/* Empaqueta el mensaje binario tipo 1 (espectro): cabecera de 32 bytes + n bytes,
 * v = (dB − dbmin)/dbstep saturado a 0..255. Es el mismo formato para las tres fuentes. Devuelve el
 * tamaño total (32 + n). out debe tener 32 + n bytes. */
size_t spectrum_msg_pack(uint8_t *out, const float *db, int n, int src, double center, double rate, float dbmin,
                         float dbstep);


/* ---- Carga de la imagen lab en la RAM de la FPGA (F19) ---------------------
 *
 * POLÍTICA: la imagen se carga SOLO en la RAM de configuración de la FPGA (bladerf_load_fpga). Es volátil: al
 * quitar la alimentación de la placa (desconectar el USB) vuelve la imagen de serie de la flash. Nunca se
 * llama a bladerf_flash_fpga ni se activa el autoload, y la flash SPI no se toca.
 *
 * Teoría de la secuencia: el .rbf se verifica contra su .sha256 (sha256sum) ANTES de enviarlo; después
 * bladerf_load_fpga() para la FPGA, la reconfigura (~1-2 s) y vuelve a inicializar el AD9361 (frecuencia, tasa,
 * ganancia, bias-tee y flujos quedan en su valor por defecto). Quien llama debe, con el flujo RX parado,
 * reaplicar toda la configuración y volver a arrancar el flujo. La lógica de decisión (fpga_lab_ensure) es
 * independiente de libbladeRF: se usa a través de fpga_loader_t y se prueba con una placa simulada. */
typedef enum { FPGA_LOAD_SKIPPED = 0, FPGA_LOAD_OK = 1, FPGA_LOAD_ERROR = 2 } fpga_load_state_t;
const char *fpga_load_state_name(fpga_load_state_t s); /* "omitido", "ok", "error" */

typedef struct {
    fpga_load_state_t state;
    char msg[240];       /* motivo (omitido/error) o resumen (ok) */
    char path[512];      /* imagen usada */
    char version[32];    /* "0.16.103", de la imagen */
    char sha256[65];     /* suma verificada, hexadecimal */
} fpga_load_result_t;

typedef struct {
    void *ctx;
    int (*fpga_kle)(void *ctx, int *kle);                         /* 301 = xA9, 49 = xA4 */
    int (*lib_version)(void *ctx, int *maj, int *min, int *patch);
    int (*is_lab)(void *ctx, bool *lab);                          /* ¿la imagen cargada es la lab? */
    /* Carga el .rbf en RAM (solo eso). */
    int (*load)(void *ctx, const char *path, char *err, size_t errlen);
    /* Cierra y vuelve a abrir el dispositivo (mismo número de serie) y refresca lo que se dedujo de la imagen.
     * Obligatorio tras load, haya ido bien o mal: bladerf_load_fpga reinicia la FPGA y deja el RFIC/estado de
     * libbladeRF sin inicializar de forma fiable (medido en placa: set_sample_rate y enable_module fallaban). */
    int (*reopen)(void *ctx, char *err, size_t errlen);
    /* Opcional: versión de FPGA cargada ("0.16.103"). Con ella, si la lab cargada no es la versión pedida se recarga. */
    int (*fpga_version)(void *ctx, char *ver, size_t verlen);
    /* Opcional: prueba de arranque del flujo RX (configurar, arrancar y leer un bloque, y parar). < 0 con err si
     * falla. Tras cargar la lab se reintenta una vez (con reapertura) y, si sigue fallando, se vuelve a la de serie. */
    int (*probe_rx)(void *ctx, char *err, size_t errlen);
} fpga_loader_t;

#define FPGA_LIB_MIN_MAJOR 2
#define FPGA_LIB_MIN_MINOR 5

/* SHA-256 propio de un fichero (hex en minúsculas, 65 bytes con el \0). < 0 si no se puede leer. */
int fpga_sha256_file(const char *path, char hex[65]);
/* Comprueba la suma de 'path' contra 'path.sha256' (formato de sha256sum). 0 si coincide; < 0 con err si
 * falta el .sha256 o no coincide. hex recibe la suma calculada. */
int fpga_image_verify(const char *path, char hex[65], char *err, size_t errlen);
/* Busca en 'dir' hosted-<model>-<kind>-<M.m.p>.rbf de versión más alta (kind "lab" o "stock"; model "xA9").
 * 0 si lo encuentra (ruta completa en out, versión en ver), < 0 si no hay. */
int fpga_image_find(const char *dir, const char *model, const char *kind, char *out, size_t outlen, char *ver,
                    size_t verlen);
/* Decide y, si procede, carga la imagen 'kind' ("lab" o "stock"). 'path' puede ser NULL (se busca en las
 * carpetas de dirs), un .rbf concreto o una carpeta. Sin ruta, la lab es SOLO la de firmware/lab_validada.txt
 * (nombre + sha256, comprobada también contra su .sha256); la de serie, la de versión más alta. dirs: lista terminada en NULL de carpetas candidatas
 * (puede ser NULL). Nunca devuelve < 0: el resultado va en r (omitido / ok / error). Orden: ya es la imagen
 * pedida → omitido; versión de libbladeRF; modelo de FPGA; localizar el fichero; suma; carga. */
void fpga_lab_ensure(const fpga_loader_t *ld, const char *kind, const char *path, const char *const *dirs,
                     fpga_load_result_t *r);

/* Adaptador a libbladeRF (solo con -DFPGA_LAB_WITH_LIBBLADERF). dev es un struct bladerf *. */
#ifdef FPGA_LAB_WITH_LIBBLADERF
void fpga_lab_io_bladerf(fpga_lab_io_t *io, void *bladerf_dev);
#endif

#endif
