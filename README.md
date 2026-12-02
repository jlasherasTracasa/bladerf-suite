<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/banner-dark.png">
  <img src="docs/img/banner-light.png" alt="BladeRF Lab: del IQ al protocolo, desde cero en C" width="100%">
</picture>

**[Inicio rápido](#inicio-rápido)** ·
**[Qué hay dentro](#qué-hay-dentro)** ·
**[Comparativa](#comparativa-con-otras-soluciones)** ·
**[Protocolos](#protocolos-y-bandas)** ·
**[Validación](#estado-y-validación)** ·
**[Calidad](#calidad-y-pruebas)** ·
**[Emisión](#emisión)** ·
**[FPGA](#fpga-propia)** ·
**[Documentación](#documentación)**

</div>

## Qué es

BladeRF Lab es una suite SDR completa para el **bladeRF 2.0 micro xA9**, escrita desde cero en C11, con CUDA opcional, y manejada desde el navegador. Un único binario hace todo esto:

- captura la señal, de la placa o de un fichero;
- calcula el espectro en la CPU, en la GPU o **en la propia FPGA**;
- demodula audio para varios oyentes a la vez;
- detecta señales y graba IQ en SigMF;
- decodifica **21 protocolos**, desde la aviación hasta la telefonía móvil, el WiFi o la televisión;
- genera esos mismos protocolos con un **modulador gemelo** de cada decodificador, para probar sin antena y para crear conjuntos de datos etiquetados.

No usa GNU Radio, ni OpenWebRX, ni bibliotecas DSP o JavaScript de terceros. Solo necesita libbladeRF, libm, pthread y, si se quiere GPU, el runtime de CUDA. Todo el tratamiento de señal está implementado y comentado en este repositorio: FFT, filtros, DDC, sincronía, Viterbi, Reed-Solomon, BCH, OFDM y el resto.

| | |
|---|---|
| **Código** | ≈ 60 000 líneas de C/CUDA en `src/`, ≈ 5 200 de HTML/CSS/JS en `web/` |
| **Protocolos** | 21 decodificadores + 20 moduladores emparejados, 22 perfiles de banda |
| **Pruebas** | 51 programas de test en C, 560 comprobaciones en navegador real, 6 objetivos de fuzzing, ThreadSanitizer y 26 grabaciones reales de regresión, todo en `make ci` |
| **Hardware probado** | RX a 20 / 30,72 / 40 / 61,44 Msps por USB 3 sin pérdidas, espectro calculado en la FPGA con < 1 % de CPU |
| **Validación real** | RDS, LTE (SIB1) y WiFi DSSS en el aire; 12 protocolos más contrastados con grabaciones reales y con las herramientas de referencia |

> **Estado honesto:** todo lo de la tabla de funciones está implementado y probado con ficheros. En la placa se ha probado la recepción hasta 61,44 Msps, la imagen FPGA «lab» y el espectro en la FPGA. No se han probado en la placa la emisión por bucle interno o por aire, el modo de 122,88 Msps ni los decodificadores sin señal real. Cada decodificador tiene su nivel de validación en [Estado y validación](#estado-y-validación).

---

## Inicio rápido

```sh
make            # build/bladerf-lab (usa CUDA si encuentra nvcc)
make demo       # SIN PLACA: genera una emisora de FM con RDS y la reproduce en bucle
make run        # con placa: carga en RAM la FPGA validada y arranca (puerto aleatorio, imprime la URL)
make help       # todos los objetivos
```

Abre la URL que imprime el servidor (`http://127.0.0.1:<puerto>/`). La primera vez, el botón **?** lleva un punto de aviso y ofrece un **recorrido guiado** de 6 pasos y un **glosario** de términos de radio.

### Requisitos

- bladeRF 2.0 micro (probado con FPGA 0.16.0, FX3 2.6.0, libbladeRF 2.6.1) conectado a un puerto **USB 3**. Para trabajar sin placa basta con un fichero IQ o con `make demo`.
- Linux, `gcc` (C11), `make` y `libbladeRF` ≥ 2.5 con sus cabeceras.
- Opcional: CUDA Toolkit (se busca en el `PATH` y en `/usr/local/cuda`) y una GPU NVIDIA.
- Un navegador moderno. Para la TV hace falta Chrome o Edge con H.264, en `localhost` o HTTPS (WebCodecs exige contexto seguro).

### Ejecutar a mano

```sh
./build/bladerf-lab                                  # primer bladeRF; puerto aleatorio (la URL sale en la consola)
./build/bladerf-lab --port 8090 --host 0.0.0.0       # puerto fijo, accesible desde la red local
./build/bladerf-lab --profile adsb                   # arranca con un perfil (fm, maritimo, lora, lte…)
./build/bladerf-lab --replay grabacion.sigmf-meta    # sin hardware, desde un fichero (en bucle)
./build/bladerf-lab --profile maritimo --print       # eventos decodificados en JSONL por la consola
./build/bladerf-lab --rec-max-mb 20000               # grabaciones con tope de 20 GB en la carpeta
```

Si la placa no se abre, puede que otro programa la tenga abierta (por ejemplo el servicio OpenWebRX). El mensaje de error lo explica y sugiere `make demo`.

### Probar un protocolo sin antena

Cada protocolo tiene su modulador. Así se prueba un decodificador de extremo a extremo:

```sh
./build/bladerf-lab --gen ais --gen-freq 161975000 --gen-center 162000000 --gen-rate 1000000 --out /tmp/ais
./build/bladerf-lab --replay /tmp/ais.sigmf-meta --decode ais@161975000 --print
```

Todos los pasos, con capturas, están en la [guía de uso](docs/uso/GUIA.md).

---

## Qué hay dentro

### Recepción

| Función | Detalle | Estado |
|---|---|---|
| Fuentes | bladeRF (SC16, SC16 empaquetado de 12 bits, SC8 con ganancia digital de la FPGA) o ficheros `cs16`/`cs8`/`cu8`/SigMF en bucle o en una pasada sin pérdidas (`--replay-fast`) | Probado en placa (USB 3) |
| Caudal | Hilo lector con anillo propio. 20, 30,72, 40 y 61,44 Msps sin pérdidas por USB 3, con el hilo DSP al 2–3 %. El formato (`sc16`, `packed12`, `sc8g`) se elige según la tasa y el enlace | Probado en placa |
| Espectro y cascada | FFT propia en **CPU**, en **GPU** (CUDA, cálculo asíncrono) o **en la FPGA** (imagen lab, < 1 % de CPU, fps configurables en caliente). Cascada en WebGL dentro de un worker | Probado en placa |
| Audio por cliente | Cada navegador escucha su frecuencia: WFM estéreo con piloto de 19 kHz, NFM, AM, USB, LSB y CW, con squelch, deénfasis y anchura de filtro | Verificado con ficheros |
| Detector | OS-CFAR con bordes excluidos, fusión por ancho ocupado e histéresis. «¿Qué es esta señal?» propone decodificadores por banda, ancho y forma | Verificado |
| Decodificadores | 21 protocolos, **un hilo por instancia**, varios a la vez sobre la misma captura. El hilo DSP no se bloquea nunca: si una instancia va atrasada, se le descarta el bloque y se cuenta | Verificado; validación por protocolo abajo |
| DDC en GPU | Todos los canales estrechos en un lote de CUDA: **16 instancias a 20 Msps pasan de 5,2 núcleos a 0,3** | Medido |
| Barrido | Panorama de 47 MHz a 6 GHz con sintonía rápida (quick-tune) | Verificado con ficheros |
| Grabación | IQ a SigMF con un clic. Límite de disco: tope de carpeta (`--rec-max-mb`) y reserva de espacio libre (`--rec-min-free-mb`, 1 GB por defecto). La grabación se para sola y avisa; **nunca se borra nada** | Verificado |
| Etiquetado | `--labels` exporta etiquetas SigMF en tres niveles (verificado por CRC/FEC, energía sin decodificar, vacío) con la muestra exacta del mensaje, para conjuntos de datos | Verificado |

### Interfaz web

- Servidor HTTP y WebSocket propios. La web es HTML, CSS y JavaScript sin frameworks ni recursos externos.
- **Manejo directo del espectro:** clic para sintonizar, rueda con pasos según el modo, arrastre de los bordes del filtro, zoom con inercia, atajos de teclado y paleta de órdenes (**Ctrl+K**).
- **Mapa** con aviones, barcos, APRS, nodos Meshtastic y radiosondas. **Tablas** de celdas, redes y buscas. **Panel RDS**. **TV** con vídeo y audio.
- **Persistencia:** la sesión (perfil, canal y decodificadores) se restaura al arrancar. Hay marcadores de frecuencia con nombre, grupo y notas, y un histórico de eventos diario con límite de disco, consultable con búsqueda (`GET /api/events`).
- **Estado comprensible:** barra única (fuente, USB 2/3, pérdidas, GPU, carga por decodificador). Los avisos traen la acción que los resuelve, y la reconexión restaura la sesión y el audio.
- **Primer uso:** recorrido guiado, glosario de 14 términos enlazado a la guía y estados vacíos que dicen qué hacer.
- **Accesibilidad:** todo se maneja con teclado, con roles ARIA, contraste AA medido, paletas aptas para daltonismo y respeto de «reducir movimiento».

### TV digital (TDT)

Receptor DVB-T propio: sincronía OFDM 2k/8k, ecualización, demapeo blando, desentrelazados, Viterbi, RS(204,188) y desaleatorizado hasta el TS. Encima, demux TS con PSI/SI y nombres de canal, **audio MP2 decodificado aquí** y vídeo H.264 decodificado por el navegador (WebCodecs) con sincronía por PTS. El receptor saca un TS idéntico al de gr-dtv con su IQ de referencia.

### Emisión

20 moduladores, gemelos de los decodificadores, con política de seguridad: fichero siempre, bucle interno con `--enable-tx` y aire solo en lista blanca. Detalle en [Emisión](#emisión).

### FPGA propia

Imagen «lab» sobre la 0.16 de Nuand, con motor de espectro, telemetría, SC8 con ganancia y contadores de saturación. Se carga **solo en RAM** y solo si es la imagen validada (nombre + SHA-256). Detalle en [FPGA propia](#fpga-propia).

---

## Comparativa con otras soluciones

Cada herramienta tiene su terreno. Esta tabla compara capacidades, no calidad. Las capacidades de las demás herramientas salen de su documentación pública. Las cifras de BladeRF Lab están medidas en este repositorio.

| | **BladeRF Lab** | OpenWebRX+ | SDR++ | SDRangel | GNU Radio | Herramientas de un protocolo¹ |
|---|---|---|---|---|---|---|
| Tipo | Servidor web, binario único | Servidor web (Python + programas externos) | Aplicación de escritorio | Escritorio y servidor | Entorno de desarrollo | Programas de consola |
| Interfaz en navegador, multiusuario | ✔ cada cliente oye su frecuencia | ✔ | Solo modo servidor hacia otro SDR++ | API REST y web limitada | — | Algunas (mapa web en dump1090) |
| Placas compatibles | Solo bladeRF 2.0 micro | Muchas | Muchas | Muchas | Muchas | Sobre todo RTL-SDR |
| Decodificadores | 21 propios, en un solo proceso | Muchos, casi todos mediante programas externos | Pocos (módulos) | Muchos (incluidos DAB, ADS-B, AIS, APRS…) | Los que se construyan | Uno cada una, muy maduros |
| Dependencias DSP | Ninguna (todo propio) | dump1090, rtl_433, multimon-ng, direwolf, acarsdec… | Propias + bibliotecas | Propias + bibliotecas | Su propio ecosistema | Varían |
| Emisión | ✔ 20 moduladores con política de lista blanca | — | — | ✔ muy completa | ✔ | — |
| Modulador gemelo de cada decodificador | ✔ (pruebas sin antena y datos etiquetados) | — | — | Parcial | Según lo que se construya | — |
| Etiquetado para aprendizaje (SigMF, tres niveles) | ✔ | — | — | — | — | — |
| Cálculo en GPU | ✔ espectro + DDC por lotes | — | — | — | Módulos externos | — |
| Imagen FPGA propia | ✔ espectro en la FPGA | — | — | — | — | — |
| TDT con imagen y sonido | ✔ | — | — | Parcial (DATV: DVB-S/S2) | Con módulos (gr-dtv) | — |
| Política de emisión que impide salir de las bandas permitidas | ✔ probada con tests | — | — | El usuario decide | El usuario decide | — |

¹ dump1090/readsb, rtl_433, multimon-ng, dumpvdl2, acarsdec, direwolf, AIS-catcher, redsea.

**Frente a las herramientas de referencia de cada protocolo** (mismas grabaciones reales, herramientas usadas como cajas negras):

| Protocolo | Referencia | Resultado de BladeRF Lab |
|---|---|---|
| FLEX 6400/4 | multimon-ng | 24/24 mensajes, iguales |
| FLEX 1600/2 | multimon-ng | 20 mensajes con texto idéntico |
| POCSAG | multimon-ng | mismos mensajes; 0 erróneos en la rejilla de calibración |
| VDL2 | dumpvdl2 | 38 de 41 tramas (93 %) |
| ISM 433/868 | rtl_433 | 8 modelos, mismas lecturas (rtl_433 conoce más de 200) |
| ACARS | acarsdec | 11/11 bloques, iguales |
| GSM BCCH | — | 42 de 42 bloques con SI1–SI4 (antes, 0) |
| LTE | — | MIB y SIB1 en el aire: PCI 417, PLMN 214-01, TAC 1792 (Pamplona) |

**Sensibilidad medida** (punto del 50 % de decodificación frente a SNR en ruido blanco, 3 semillas): AIS 10,2 dB · ADS-B 6,7 dB · APRS 9,3 dB · POCSAG 0,9 dB · LoRa −4,8 dB. Lo que **falta** es la misma curva para cada herramienta de referencia sobre las mismas capturas. Es la tarea M1 de la [hoja de ruta](openspec/HOJA_DE_RUTA.md), y sin ella no afirmamos ser más sensibles que nadie.

**Dónde BladeRF Lab todavía pierde:**
- solo funciona con una placa;
- rtl_433 cubre muchos más modelos ISM;
- ADS-B y AIS no se han comparado en el aire con readsb y AIS-catcher;
- SDRangel tiene una emisión mucho más madura;
- OpenWebRX+ ofrece más decodificadores gracias a sus programas externos.

---

## Protocolos y bandas

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/mapa-bandas-dark.png">
  <img src="docs/img/mapa-bandas-light.png" alt="Mapa de bandas de 47 MHz a 6 GHz con cada protocolo del catálogo">
</picture>

| Grupo | Protocolos | Alcance |
|---|---|---|
| Radiodifusión | **RDS**, **DAB/DAB+** | PI, PS, PTY, RT, CT, AF · conjunto, servicios y subcanales |
| Aviación | **ADS-B/Mode S**, **ACARS**, **VDL2** | CPR, confianza por bit, corrección de 1–2 bits · MSK 2400 · D8PSK, RS, AVLC y ACARS sobre AVLC |
| Marítimo | **AIS**, **DSC** | Tipos 1–5, 18, 19, 21, 24 en los dos canales · socorro y rutina, MMSI |
| Radioaficionado | **APRS**, **DMR** | AFSK 1200 · sincronías, CC, slot y LC (solo metadatos, sin voz) |
| Buscapersonas | **POCSAG**, **FLEX** | 512/1200/2400 con BCH corrector · 1600/3200/6400, 2/4-FSK |
| ISM y telemetría | **ISM**, **LoRa**, **Meshtastic**, **RS41** | Analizador de pulsos + modelos · SF7–12 · AES-CTR con la clave pública por defecto · posición y PTU |
| Telefonía y redes | **LTE**, **5G NR**, **GSM**, **WiFi** | PCI, MIB, SIB1 · SSB y MIB · FCCH/SCH/BCCH · beacons DSSS y OFDM 6–54 Mb/s |
| Televisión | **DVB-T**, **TDT** | TPS · TS completo con vídeo y audio |

Solo se decodifica información de difusión o de sistema: nada de voz digital, identidades de abonados ni tráfico cifrado (la única excepción es la clave pública por defecto de Meshtastic). Hay una ficha por protocolo en [docs/uso/PROTOCOLOS.md](docs/uso/PROTOCOLOS.md) y el detalle técnico en `docs/protocolos/`.

---

## Arquitectura

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/arquitectura-dark.png">
  <img src="docs/img/arquitectura-light.png" alt="Hilos y flujo de datos: lector, hilo DSP, host de decodificadores, servidor WebSocket, TX y TV">
</picture>

- Un **hilo lector** solo lee de la placa y llena un anillo.
- El **hilo DSP** calcula el espectro, el detector, los canales de audio y la grabación, y reparte los bloques. **No se bloquea nunca**: `dec_host_feed()` solo encola punteros a bloques compartidos con contador de referencias.
- Cada **instancia de decodificador** tiene su hilo y su DDC (o el DDC por lotes en GPU).
- La **emisión** usa su propio hilo y la **TV** su propia cadena.

Más detalle en [ARQUITECTURA](docs/arquitectura/ARQUITECTURA.md), [WEBSOCKET](docs/arquitectura/WEBSOCKET.md), [DSP](docs/arquitectura/DSP.md), [CUDA](docs/arquitectura/CUDA.md) y [RENDIMIENTO](docs/arquitectura/RENDIMIENTO.md).

<details>
<summary><b>Estructura del repositorio</b></summary>

```
src/
  main.c            programa principal, opciones y órdenes del WebSocket
  engine.*          hilo lector + hilo DSP: espectro, detector, audio, grabación, reparto
  sdr/              fuente (bladeRF o fichero), carga de la FPGA lab en RAM, formatos de muestra
  dsp/              FFT, filtros, DDC, canal de audio, detector, FEC, CRC, sincronía, pulsos
  decoders/         un fichero por protocolo + host de decodificadores
  tv/               receptor DVB-T, demux TS/PSI, PES, audio MP2 y reproductor
  tx/               moduladores, política y emisión
  gpu/              espectro y canalizadores en CUDA (con sustitutos sin GPU)
  net/              servidor HTTP/WebSocket, SHA-1
  util/             JSON, cadenas, registro, grabador SigMF, sesión, marcadores, histórico
web/                interfaz (HTML/CSS/JS sin dependencias)
tests/              tests C, pruebas en navegador, fuzzing, TSan, regresión real, guardián de entregas
firmware/           modelo C, bancos de simulación y guiones de la imagen FPGA lab
paper/              artículo: inyector, calibración y experimentos de aprendizaje
openspec/           plan de trabajo por cambios (OpenSpec) y hoja de ruta
docs/               documentación técnica, guía de uso y diagramas
```
</details>

---

## Estado y validación

Los 21 decodificadores superan la prueba de extremo a extremo: se genera la señal con su modulador, se le añade ruido, desvío de frecuencia (±¼ del canal) y error de reloj (±100 ppm), y se decodifica. Eso no basta, porque una constante equivocada pasaría los tests y fallaría con tráfico real. Por eso se contrastan con grabaciones públicas y con las herramientas de referencia (`acarsdec`, `dumpvdl2`, `multimon-ng`, `redsea`, `dump1090`, `direwolf`, `rtl_433`, gr-dtv) usadas como cajas negras.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/matriz-validacion-dark.png">
  <img src="docs/img/matriz-validacion-light.png" alt="Matriz de validación de los 21 decodificadores: en el aire, datos reales, sintético y pendiente">
</picture>

| Nivel | Protocolos |
|---|---|
| **En el aire (Pamplona, con la placa)** | RDS · LTE (MIB y SIB1) · WiFi DSSS con señal débil (43 tramas con FCS correcto en una captura propia) |
| **Con grabaciones reales** | AIS · ACARS · VDL2 · POCSAG · FLEX 1600 y 6400 · APRS · ISM (8 modelos) · RS41 · GSM (BCCH) · LTE (dos celdas con SIB1) · DVB-T (referencia gr-dtv) |
| **Solo sintético o vectores de referencia** | ADS-B · DSC · LoRa · Meshtastic · DMR · 5G NR (MIB) · DAB · TDT en el aire |

Lo que limita hoy:
- La antena actual (≈ ANT500) es buena de 700 MHz a 1 GHz y mala por encima de 2 GHz, así que WiFi OFDM, LTE 2600 y 5G n78 esperan otra antena.
- ADS-B y la TDT necesitan una antena mejor situada o la de televisión.

Detalle en [docs/calidad/VALIDACION.md](docs/calidad/VALIDACION.md).

---

## Calidad y pruebas

Una sola orden, **`make ci`**, ejecuta nueve puertas en unos 22 minutos. Todas están en verde a 2026-12-02.

| Paso | Qué comprueba |
|---|---|
| `check` (CUDA y sin CUDA) | Compilación con `-Werror` y 51 programas de test: un test sintético por protocolo, DSP, FEC, CRC, host, motor, fuente, FPGA, TV, emisión, sesión, grabador… |
| `san` | Todos los tests con AddressSanitizer y UBSan |
| `web` | 560 comprobaciones en Chromium real: manejo, accesibilidad, disposición de 360 a 1920 px, reconexión, persistencia, primer uso, fugas de memoria y FPS |
| `fuzz` | Entradas hostiles para JSON, órdenes WebSocket, HTTP, SigMF, TS y los 21 decodificadores. Los fallos encontrados se guardan como casos de regresión |
| `tsan` | ThreadSanitizer sobre el host de decodificadores, el motor y el servidor |
| `realtest` | 26 grabaciones reales con el número de mensajes esperado |
| `bench` | Presupuesto de CPU por decodificador (≤ 30 % de un núcleo a su tasa) |
| `linkcheck` | Enlaces de toda la documentación |

Los commits pasan además por **`tests/entrega.sh`**. Este guardián exporta lo preparado con `git add` a una copia aparte y compila y prueba esa copia. También rechaza rutas del HOME, ficheros pesados y mensajes que no cumplan las reglas. El trabajo se organiza en cambios de [OpenSpec](openspec/LEEME.md) con tareas verificables una a una. Esos cambios los puede ejecutar incluso un modelo local, y las especificaciones publicadas están en `openspec/specs/`.

---

## Emisión

La emisión está desactivada por defecto y sigue una política estricta. Hay más detalle en [AGENTS.md §6](AGENTS.md) y [docs/arquitectura/TX.md](docs/arquitectura/TX.md).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/politica-tx-dark.png">
  <img src="docs/img/politica-tx-light.png" alt="Diagrama de decisión de la emisión: file, loopback y air con lista blanca, ciclo de trabajo y air_ok">
</picture>

- **file**: genera la señal en un fichero SigMF. Siempre disponible y validado con todos los decodificadores.
- **loopback**: bucle interno del transceptor; no sale nada por la antena. Requiere `--enable-tx`.
- **air**: requiere `--enable-tx-air` y solo en ISM 433 o SRD 868/869 MHz. En las bandas de radioaficionado hace falta además `--callsign`. La potencia, la duración (≤ 5 s) y el ciclo de trabajo (≤ 1 % por hora en 868 MHz) están limitados, y cada emisión queda registrada. Aviación, marítimo, radiosondas, telefonía, radiodifusión y emergencias **nunca** se pueden radiar.

`loopback` y `air` no se han probado todavía en la placa. La calibración de emisión por cable está planificada (fase E de la [hoja de ruta](openspec/HOJA_DE_RUTA.md)).

---

## FPGA propia

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/fpga-lab-dark.png">
  <img src="docs/img/fpga-lab-light.png" alt="Bloques de la imagen FPGA lab: motor de espectro, banco Wishbone y telemetría">
</picture>

La imagen **«lab»** parte del HDL oficial 0.16 de Nuand y se compila con Quartus Prime Lite 20.1.1 para el Cyclone V 5CEBA9.

| Versión | Qué añade | Estado |
|---|---|---|
| 1.2 | Motor de espectro en la FPGA, capacidades, saturación del ADC, tramas perdidas, marca de tiempo de 64 bits | Probada en placa |
| 1.3 (0.16.103) | SC8 con ganancia digital y contador de recortes; temporización cerrada con margen ≥ +0,355 ns | **Validada en placa** |
| 1.4 (0.16.104) | FFT de 256 a 8192 puntos, ventanas por ROM, promedio y retención de máximo/mínimo | En desarrollo (rama `wip/f12-lab-1.4`) |

- **Siempre en RAM, nunca en la flash.** Al desconectar la placa vuelve la imagen de serie.
- El servidor y `make fpga` cargan **solo** la imagen que nombra `firmware/lab_validada.txt`, y solo si su SHA-256 coincide. Si la lectura falla, vuelven a la de serie.
- Cada bloque nuevo se simula bit a bit contra un modelo en C.

Detalle en [docs/hardware/FIRMWARE.md](docs/hardware/FIRMWARE.md) y [docs/hardware/HARDWARE.md](docs/hardware/HARDWARE.md).

---

## Capturas

Capturas de la interfaz real a 1440 px.
- Las del receptor y la TV salen de un servidor propio con señales generadas con `--gen` y un TS de prueba.
- Las del mapa, las tablas y los mensajes usan **datos de demostración** (`tests/web_mock.js`), no radio real.

<table>
<tr>
<td width="50%"><img src="docs/img/screens/receptor.png" alt="Pestaña Receptor: espectro, cascada y panel RDS"><br><sub><b>Receptor.</b> Espectro, cascada, audio y panel RDS de una FM generada con <code>--gen</code>.</sub></td>
<td width="50%"><img src="docs/img/screens/mapa.png" alt="Pestaña Mapa con barcos, estaciones APRS, nodos y sondas"><br><sub><b>Mapa.</b> Barcos, APRS, Meshtastic y radiosondas. <i>Datos de demostración.</i></sub></td>
</tr>
<tr>
<td><img src="docs/img/screens/decodificadores.png" alt="Pestaña Decodificadores con las instancias en marcha"><br><sub><b>Decodificadores.</b> Instancias, estado, carga y descartes. <i>Datos de demostración.</i></sub></td>
<td><img src="docs/img/screens/tv.png" alt="Pestaña TV reproduciendo una carta de ajuste"><br><sub><b>TV.</b> Vídeo H.264 y audio MP2 desde un TS de prueba en bucle (<code>--tv-ts</code>).</sub></td>
</tr>
<tr>
<td><img src="docs/img/screens/protocolos.png" alt="Pestaña Protocolos con los perfiles agrupados"><br><sub><b>Protocolos.</b> Perfiles por grupo: un clic ajusta centro, tasa, audio y decodificadores.</sub></td>
<td><img src="docs/img/screens/mensajes.png" alt="Pestaña Mensajes con RDS, POCSAG y Meshtastic"><br><sub><b>Mensajes.</b> Flujo de eventos de todos los protocolos. <i>Datos de demostración.</i></sub></td>
</tr>
</table>

Más capturas, pestaña por pestaña, en la [guía de uso](docs/uso/GUIA.md).

---

## Hacia dónde va

La [hoja de ruta](openspec/HOJA_DE_RUTA.md) fija metas medibles para superar a las demás suites en tres terrenos:

- **Recepción:** marcador de sensibilidad frente a cada herramienta de referencia, ADS-B y AIS coherentes, decisión blanda en todos los protocolos, ISM al nivel de rtl_433 y recepción 2×2.
- **Emisión:** interoperabilidad comprobada con decodificadores de terceros, analizador de calidad (EVM y máscara) y calibración por cable.
- **Firmware:** DDC de 8 canales en la FPGA para decodificar desde 61,44 Msps sin pasar las muestras por USB, corrección de IQ en origen, captura con predisparo y barrido dirigido por la FPGA.

---

## Documentación

| | Documento | Contenido |
|---|---|---|
| <img src="docs/img/screens/receptor.png" width="96" alt=""> | [**Guía de uso**](docs/uso/GUIA.md) | Paso a paso con capturas: perfiles, decodificadores, mapa, grabación, barrido, emisión, TV y modo demostración |
| <img src="docs/img/mapa-bandas-light.png" width="96" alt=""> | [**Protocolos**](docs/uso/PROTOCOLOS.md) | Una ficha por protocolo con el mapa de bandas |
| <img src="docs/img/arquitectura-light.png" width="96" alt=""> | [Arquitectura](docs/arquitectura/ARQUITECTURA.md) | Hilos, host de decodificadores, módulos |
| <img src="docs/img/protocolo-ws-light.png" width="96" alt=""> | [Protocolo WebSocket](docs/arquitectura/WEBSOCKET.md) | Mensajes binarios y JSON |
| <img src="docs/img/canal-audio-light.png" width="96" alt=""> | [DSP](docs/arquitectura/DSP.md) | Filtros, remuestreo, DDC y canal de audio |
| <img src="docs/img/cadena-tdt-light.png" width="96" alt=""> | [TDT](docs/protocolos/tdt.md) | Receptor DVB-T, demux, audio MP2 y reproductor |
| <img src="docs/img/politica-tx-light.png" width="96" alt=""> | [Emisión](docs/arquitectura/TX.md) | Moduladores, política de `air`, calibración |
| <img src="docs/img/gpu-light.png" width="96" alt=""> | [CUDA](docs/arquitectura/CUDA.md) | DDC por lotes, PFB y espectro asíncrono, con medidas |
| <img src="docs/img/fpga-lab-light.png" width="96" alt=""> | [Hardware](docs/hardware/HARDWARE.md) · [Firmware/FPGA](docs/hardware/FIRMWARE.md) | Funciones del equipo y la imagen «lab» |
| <img src="docs/img/matriz-validacion-light.png" width="96" alt=""> | [Validación](docs/calidad/VALIDACION.md) | Qué se ha contrastado con señales reales |
| | [Rendimiento](docs/arquitectura/RENDIMIENTO.md) · [Calidad web](docs/calidad/QA_WEB.md) · [UX](docs/calidad/UX.md) · [Investigación](docs/investigacion/INVESTIGACION.md) | Medidas, pruebas de la interfaz y papers aplicados |
| | [Plan de trabajo (OpenSpec)](openspec/LEEME.md) · [Hoja de ruta](openspec/HOJA_DE_RUTA.md) · [AGENTS.md](AGENTS.md) | Cómo se trabaja, qué viene y los contratos entre módulos |

Los diagramas se generan con `python3 docs/img/src/gen.py` y se renderizan a PNG (claro y oscuro) con `docs/img/render.sh`.

---

## Aviso legal

Recibir señales de radio es legal en general, pero **interceptar, guardar o divulgar comunicaciones que no están destinadas al público** (por ejemplo, mensajes de buscapersonas) puede no serlo; infórmate de la normativa de tu país. Para transmitir hay que respetar el cuadro de atribución de frecuencias, los límites de potencia y de ciclo de trabajo de las bandas ISM/SRD y, en bandas de radioaficionado, tener licencia. Usar este software es responsabilidad de quien lo utiliza.
