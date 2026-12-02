# Design

## Context

Cómo funciona hoy (comprobado en el código el 2026-12-01):

- `src/util/recorder.c`: `recorder_push()` copia las muestras a un búfer circular de 256 MiB; un hilo escritor (`writer_main`) las vuelca al fichero. El escritor ya sabe pararse solo: `if (r->max_bytes && r->written >= r->max_bytes) { ...; r->stopping = true; }`.
- `src/engine.c`, bucle del hilo DSP, bloque «Órdenes de grabación»: con `rec_cmd == 1` llama a `recorder_start(e->rec, rate, freq, hw, 0, err, sizeof err)`. El `0` es `max_bytes`: sin tope.
- `send_recording()` (`src/engine.c`) construye `{"type":"recording","on","name","bytes","seconds","dropped"}` y se envía cada 2 s y tras cada orden.
- La web pinta ese mensaje en `renderRec(r)` (`web/js/hardware.js`).
- El hilo DSP no puede bloquearse (AGENTS.md §3): no puede consultar el disco en cada bloque.

## Goals / Non-Goals

**Goals:**
- Que una grabación no pueda llenar el disco ni pasar de un tope de carpeta configurable.
- Que el usuario entienda por qué se paró o por qué no empieza.
- No añadir trabajo al hilo DSP mientras se graba.
- Dejar el grabador cubierto por un test unitario.

**Non-Goals:**
- Borrar grabaciones antiguas para hacer sitio (decisión 2).
- Disparo de la grabación por squelch o por decodificador y reproducción desde la web: quedan para otro cambio (`openspec/LEEME.md` §10).
- Cambiar el formato de los ficheros.

## Decisions

### 1. Presupuesto calculado una vez, al empezar

El motor calcula `budget = recorder_budget(rec, max_dir_bytes, min_free_bytes)` justo antes de `recorder_start` y lo pasa como `max_bytes`. Mientras se graba no se consulta el disco: el escritor ya cuenta los bytes. Alternativa descartada: comprobar el disco periódicamente (añade una llamada al sistema en el camino de tiempo real y otra máquina de estados).

Consecuencia aceptada: lo escrito puede pasar del tope en, como mucho, un tramo de escritura (4 MiB), porque el escritor comprueba el tope después de cada `fwrite`.

### 2. Nunca se borra nada

Al contrario que el registro de eventos (`evlog`, que borra los días viejos), una grabación es un dato que el usuario pidió: borrarla sin preguntar es destructivo. Sin presupuesto, la grabación no empieza y el mensaje dice qué hacer.

### 3. API nueva del grabador (`src/util/recorder.h`)

```c
uint64_t recorder_dir_bytes(const recorder_t *r);
uint64_t recorder_budget(const recorder_t *r, uint64_t max_dir_bytes, uint64_t min_free_bytes);
bool recorder_take_limit_hit(recorder_t *r);
```

- `recorder_dir_bytes`: suma `st_size` de los ficheros **regulares** de la carpeta cuyo nombre **no** empieza por `.`. No entra en subcarpetas (la carpeta `events/` del registro vive ahí y no es una grabación). Si la carpeta no se puede abrir devuelve 0.
- `recorder_budget`: empieza en `UINT64_MAX`. Si `max_dir_bytes != 0`: `usado >= max ? 0 : max - usado`. Si `min_free_bytes != 0` y `statvfs` funciona: `libre = f_bavail * f_frsize`; `sitio = libre > min_free ? libre - min_free : 0`; se queda con el menor. Devuelve `UINT64_MAX` solo si no hay ningún límite.
- `recorder_take_limit_hit`: devuelve `true` **una sola vez** después de que el escritor se pare por `max_bytes`. Usa un campo nuevo `bool limit_hit` en `struct recorder`, protegido por `r->lock`; `writer_main` lo pone a `true` en la rama de `max_bytes` y `recorder_start` a `false`.
- `recorder_status_t` gana `unsigned long long max_bytes;` (el tope de la grabación en curso, 0 = sin tope), que rellena `recorder_status`.

### 4. Motor (`src/engine.h`, `src/engine.c`)

- Campos nuevos en `struct engine`, dentro del bloque protegido por `e->lock`, justo después de `int rec_cmd;`: `uint64_t rec_max_dir;` y `uint64_t rec_min_free;`.
- Función nueva `void engine_set_rec_limits(engine_t *e, uint64_t max_dir_bytes, uint64_t min_free_bytes);` que los escribe con el cerrojo tomado.
- En el bloque «Órdenes de grabación» se copian los dos campos a variables locales mientras se tiene el cerrojo (el mismo sitio donde se lee `rec_cmd`).
- Al empezar (`rc == 1`, rama que hoy llama a `recorder_start`):
  - `budget == 0` → `send_error` con el texto exacto `No se puede grabar: se alcanzó el límite de disco de las grabaciones (borra alguna o sube --rec-max-mb / baja --rec-min-free-mb)` y no se llama a `recorder_start`.
  - si no → `recorder_start(..., budget == UINT64_MAX ? 0 : budget, ...)`.
- Justo después del bloque de órdenes, en cada vuelta del bucle: `if (recorder_take_limit_hit(e->rec)) { recorder_stop(e->rec); send_error(e, -1, "Grabación detenida: se alcanzó el límite de disco de las grabaciones"); send_recording(e, -1); }`. Cuesta un cerrojo sin contención por bloque (el mismo que ya toma `recorder_push`).
- `send_recording` añade `,"limit":%llu` con `st.max_bytes`.

Las pruebas web buscan los fragmentos `límite de disco` y `No se puede grabar` en los avisos: los textos deben contenerlos tal cual.

### 5. Opciones del servidor (`src/main.c`)

| Opción | Variable | Por defecto | Negativo |
|---|---|---|---|
| `--rec-max-mb N` | `long rec_max_mb` | `0` | se trata como 0 |
| `--rec-min-free-mb N` | `long rec_min_free_mb` | `1024` | se trata como 0 |

Seis puntos de edición, todos imitando a `--events-max-mb` (`O_EVMAX`, `ev_max_mb`), que está al lado: identificadores `O_RECMAX`, `O_RECFREE` en el `enum`; dos entradas en la tabla `long_options`; dos líneas en `usage()` tras `--recdir`; declaración de las variables junto a `long ev_max_mb = 512;`; dos `case` en el `switch`; y la llamada `engine_set_rec_limits(app.eng, (uint64_t)rec_max_mb << 20, (uint64_t)rec_min_free_mb << 20);` justo después de `engine_set_host(app.eng, app.host);`.

### 6. Web y simulador

- `web/js/hardware.js`, `renderRec`: tras el texto de muestras perdidas se añade `${r.limit ? ` · límite ${fmtBytes(r.limit)}` : ''}`.
- `tests/web_mock.js`: los dos objetos `recording` llevan `limit: 0`.

### 7. Pruebas de aceptación (ya escritas y probadas)

| Fichero del anexo | Destino | Resultado con la referencia |
|---|---|---|
| `anexos/test_recorder.c` | `tests/test_recorder.c` | `27 comprobaciones, 0 fallos` |
| `anexos/suite_limitegrab.mjs.txt` | dentro de `tests/web_e2e.mjs`, antes de la línea `suites.persistencia = async (ctx) => {` | 10 comprobaciones de `limitegrab`; con `--only limitegrab` el total es `19/19` |

La batería arranca un servidor propio en el puerto 8816 con `--rec-max-mb 2` sobre el fichero FM de 2,4 Msps (9,6 MB/s): la grabación dura menos de un segundo.

### 8. Código de referencia

`anexos/referencia.patch` contiene la implementación completa y probada de todo lo anterior (7 ficheros) y `anexos/docs.patch` la documentación. Se usan **solo como último recurso** (LEEME §7): cada tarea trae la orden exacta, de la forma

```
git restore <fichero>
git apply --include='<fichero>' openspec/changes/02-limite-disco-grabaciones/anexos/referencia.patch
```

También sirven para consultar: `git apply --stat` no cambia nada y abrir el parche enseña el texto exacto de cada edición.

## Risks / Trade-offs

- **`statvfs` falla en algún sistema de ficheros** → se ignora la reserva de espacio libre (queda el tope de carpeta); nunca impide grabar por un error de consulta.
- **Reserva de 1024 MB por defecto en un disco casi lleno** → la grabación no empieza y el mensaje dice cómo bajarla (`--rec-min-free-mb 0`).
- **Dos grabaciones seguidas en el mismo segundo comparten nombre** (ya ocurría) → el test espera 1 s entre las dos.
- **Las pruebas web existentes graban en `/tmp`** → con más de 1 GB libre no les afecta; la batería `grabacion` se vuelve a ejecutar en la tarea 4.6.
