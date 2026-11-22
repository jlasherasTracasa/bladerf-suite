# Plan de continuación de BladeRF Lab (traspaso a otro agente)

Escrito el 2026-11-22 para que un agente de programación distinto (por ejemplo
un modelo local de ~27B, Antigravity u otro) continúe el proyecto **sin el
contexto de las sesiones anteriores**. Está pensado para leerse de arriba abajo
y ejecutarse tarea a tarea. Si algo de aquí choca con el código, manda el
código; si choca con `AGENTS.md`, manda `AGENTS.md`.

Lee primero, en este orden y enteros: este fichero, `AGENTS.md` (reglas y
contratos), `PLAN.md` (hoja de ruta completa con el estado de cada tarea) y
`docs/README.md` (índice de la documentación).

---

## 0. Reglas que no se rompen nunca

1. **No escribas nunca la flash del bladeRF.** Prohibido `bladeRF-cli -L`,
   `bladeRF-cli -f`, `bladerf_flash_*`, autoload y cualquier escritura del
   firmware del FX3. Las imágenes de FPGA solo se cargan **en RAM**
   (`bladeRF-cli -l <rbf>` o `bladerf_load_fpga`), que es volátil: al
   desconectar la placa vuelve la imagen de serie 0.16.0 de la flash.
2. **No transmitas por antena.** La emisión se prueba solo en modo `file`.
   `loopback` y `air` necesitan permiso explícito del usuario cada vez.
3. **No uses `sudo`, no pares servicios del sistema** (`openwebrx` es un
   servicio que puede tener la placa abierta), no instales paquetes del sistema.
4. **No uses `pkill`, `killall` ni `kill` con patrones.** Mata solo los PID que
   hayas lanzado tú (guárdalos en una variable). Un agente anterior mató el
   servidor del usuario por usar patrones.
5. **Ética de decodificación** (`AGENTS.md` §0.12): solo información de
   difusión o de sistema. Nunca identidades de abonados (IMSI/TMSI/RNTI),
   nunca tráfico de usuarios, nunca voz, nunca descifrado (salvo la clave
   pública por defecto de Meshtastic).
6. **Sin dependencias de terceros** en el binario (`AGENTS.md` §0.3): C11 +
   POSIX + libbladeRF + libm + pthread + CUDA opcional. Sin bibliotecas JS ni
   CDNs en `web/`. Python con numpy/scikit-learn/PyTorch solo en `paper/` (fuera
   del binario).
7. **Commits**: mensajes en español, en una línea descriptiva. **No añadas
   ninguna línea de coautoría ni menciones a asistentes de IA** en commits ni
   en ficheros. No escribas rutas absolutas del tipo `/home/<usuario>` en
   ficheros versionados (usa rutas relativas al repositorio).
8. **Solo se hace commit de lo verificado** (ver §3). El trabajo a medias va a
   una rama `wip/...`, nunca a `main`.
9. **Comentarios del código en español**, explicando el porqué y la teoría,
   con referencia a la norma (sección/tabla). Identificadores en `snake_case`.

---

## 1. Qué es el proyecto (resumen)

BladeRF Lab es un servidor SDR escrito desde cero en C para el **bladeRF 2.0
micro xA9** (Nuand), con interfaz web propia (`web/`), 21 decodificadores de
protocolos con su modulador emparejado, espectro en CPU/GPU (CUDA) o en la
**FPGA** (imagen «lab» propia), grabación SigMF, emisión con lista blanca
legal, etiquetado de señales en tres niveles para un **artículo científico**
(`paper/`) y una imagen de FPGA propia (`firmware/`).

- Repositorio: `jlasherasTracasa/bladerf-suite` (privado), rama principal `main`.
- Estado de cada tarea: `PLAN.md` (las filas con ✔ están hechas y verificadas).
- Validación por protocolo frente a herramientas de referencia:
  `docs/calidad/VALIDACION.md` y la matriz `docs/img/matriz-validacion-*.png`.

---

## 2. Entorno

| Cosa | Dónde / cómo |
|---|---|
| Placa | bladeRF 2.0 micro xA9, FX3 2.6.0, libbladeRF 2.6.1. **Conéctala directamente a un puerto USB 3 del portátil** (no a hubs ni al adaptador USB-C): a veces aparece en el bus USB 2 y entonces el caudal cae de 61,44 a ~11 Msps. Comprueba con `bladeRF-cli -e info` (debe decir `USB speed: SuperSpeed`). Si `lsusb` no muestra `2cf0:5250 Nuand`, la placa no está conectada: díselo al usuario, no es un fallo de software. |
| Antena actual | Larga y fina, probablemente Nuand ANT500 (75 MHz–1 GHz). Medido: buena de ~700 MHz a 1 GHz, aceptable en VHF/FM, **mala por encima de 2 GHz** (−25 dB). WiFi, LTE 2600 y 5G n78 necesitan otra antena (2,4/5 GHz, conector **SMA**, no RP-SMA). |
| GPU | RTX 4080 Laptop, CUDA 13.2 en `/usr/local/cuda/bin` (sm_89). El Makefile la detecta sola; `make CUDA=0` compila sin GPU. |
| FPGA | Quartus Prime Lite 20.1.1 en `~/altera_lite/20.1/quartus/bin`, entorno en `firmware/env.sh`. Simulador Questa en `~/altera_lite/25.1std/questa_fse/bin/vsim`. Una compilación de la imagen lab tarda 17–35 min. |
| Imágenes FPGA | `firmware/out/*.rbf` (no van en git; sí su `.sha256`). **Validada: `hosted-xA9-lab-0.16.103.rbf`** (sha256 `452872280275b66cf627558cbfa55851b42b96a65a0f7b9d45c841ab72776c04`), probada en placa. La 0.16.104 **no** está validada (con ella la primera lectura falló). Serie: `hosted-xA9-stock-0.16.0.rbf`. |
| Grabaciones reales | `tests/data/real/*.sigmf-meta` en git; los `.sigmf-data` **no** van en git y se regeneran con `python3 -I tests/data/real/mkfixtures.py` (descarga con sha256 a `build/fuentes_real/`). |

---

## 3. Cómo se verifica (obligatorio antes de cada commit)

```
make BUILD=build/<tarea> check            # -Werror + todos los tests C (≈ 47)
make BUILD=build/<tarea>s SAN=1 test      # AddressSanitizer + UBSan
make BUILD=build/<tarea> CUDA=0 check     # sin GPU
make BUILD=build/<tarea> webtest          # pruebas de la web en Chromium (≈ 500 comprobaciones)
tests/realtest.sh                         # regresión con grabaciones reales (≈ 25 casos)
make ci                                   # todo lo anterior + fuzz, TSan, bench, enlaces (≈ 15 min)
```

Notas aprendidas:
- Con la máquina cargada fallan a veces los tests de **coste de CPU**
  (`test_dvbt_rx` «cpu < 1.5», `test_wifi` «[coste]», `test_nr`) y el FPS de la
  web. Repítelos solos (`make test T=<nombre>`) antes de concluir que hay un fallo.
- `make webtest` arranca servidores en puertos fijos (8806/8807…): no lances
  dos a la vez. Usa `WEB_PORT_OFF=200` si necesitas otra tanda en paralelo.
- Para probar en placa, compila en un **worktree limpio** de `origin/main`
  (`git worktree add build/hwtree origin/main`) más los ficheros de tu tarea,
  y ejecuta el binario **desde la raíz del repositorio** (para que encuentre
  `web/` y `firmware/out/`).
- Cada prueba en placa: anota resultados con cifras (tasa, overruns, eventos)
  en `PLAN.md` y guarda el log en `firmware/out/logs/hw_<fecha>/`. Al acabar,
  deja la placa con la imagen de serie: `bladeRF-cli -l firmware/out/hosted-xA9-stock-0.16.0.rbf`.

---

## 4. Estado a 2026-11-22

### 4.1 Hecho y verificado (en `main`)

- **Calidad**: `make ci` (9 pasos), ThreadSanitizer, fuzzing propio de 6
  objetivos, regresión real, presupuesto de CPU, comprobador de enlaces.
- **Decodificadores con señal real**: POCSAG y FLEX 1600/6400 (= multimon-ng),
  APRS, ACARS, ISM (8 modelos = rtl_433), RS41, AIS (+2,3 dB), VDL2 (38/41 de
  dumpvdl2), GSM (BCCH SI1–SI4), LTE con **SIB1 en el aire en Pamplona**
  (PCI 417, PLMN 214-01, TAC 1792, banda 20), RDS en el aire, WiFi DSSS en el
  aire (señal débil). Solo sintético/referencia: ADS-B, DSC, LoRa, Meshtastic,
  DMR, 5G NR (MIB), TDT en el aire.
- **TDT**: la exploración de canales ya no tumba el servidor.
- **FPGA**: lab 1.2 y 1.3 (espectro en la FPGA, telemetría, SC8 con ganancia,
  `CNT_SAT8`), probadas en placa; el servidor usa el espectro de la FPGA con
  < 1 % de CPU y cambia fps en caliente; formatos de RX de más caudal
  (`packed12`, `sc8g`) probados a 61,44 Msps sin pérdidas.
- **Carga de la lab en RAM al arrancar** (`--fpga-lab`, por defecto) y desde
  la web (`fpga_load`), con reapertura del dispositivo; probada en placa.
- **USB 3**: RX SC16 a 20/30,72/40/61,44 Msps sin pérdidas (DSP 2–3 %).
- **Web**: «¿Qué es esta señal?», paleta Ctrl+K, sintonía con rueda/arrastre,
  barra de estado, avisos con acción, reconexión, WebGL en worker,
  accesibilidad (teclado, ARIA, contraste AA, daltonismo).
- **Artículo**: etiquetado en tres niveles (`--labels`, posición por muestra),
  inyector, calibración completa (5 protocolos, 3 semillas), piloto de
  aprendizaje P6 (la corrección por propensión **no** gana; excluir la clase
  «unknown» **sí**: el argumento del artículo se ha ajustado en `PLAN.md` §5).

### 4.2 Trabajo a medias en la rama `wip/agentes-2026-11-22` (SIN verificar)

Tres tareas se interrumpieron. Su código está en esa rama (commit único). En el
momento del corte el árbol **compilaba** (un aviso de truncado en
`src/sdr/fpga_lab.c:682`), pero **no** se habían pasado los tests.

| Tarea | Qué contiene la rama | Qué falta |
|---|---|---|
| **N5** persistencia | `src/util/{session,bookmarks,evlog,persist}.*`, cambios en `src/main.c`, `src/net/server.*`, `web/js/{bookmarks,history}.js`, `tests/test_{session,evlog,port}.c`, fuzz | Terminar, y **puerto aleatorio por defecto** (petición del usuario, ver T2). Verificar todo (§3). |
| **F19b** solo imagen validada | `firmware/lab_validada.txt`, cambios en `src/sdr/fpga_lab.*`, `src/sdr/source.c` | Ver T1. Los cambios del Makefile **no** llegaron a aplicarse. |
| **F12** lab 1.4 | modelo C (`firmware/model/spec_*`), bancos (`firmware/sim/tb_*`, `run_lab_f12.sh`), `firmware/build_lab.sh`, `firmware/out/hosted-xA9-lab-0.16.104.rbf.sha256`, y cambios **sin commit** en la rama `lab` de `firmware/bladeRF` (repo aparte) | Ver T6. |
| `make run`, `fpga`, `fpga-stock`, `fpga-info`, `help` | En el `Makefile` y `docs/uso/GUIA.md` §18 | `make fpga` elige la versión más alta: debe usar la validada (T1). |

Para recuperarla: `git fetch && git checkout -b continuar origin/wip/agentes-2026-11-22`
y trabaja tarea a tarea, llevando a `main` solo lo verificado (puedes usar
`git checkout origin/wip/agentes-2026-11-22 -- <ficheros>` desde `main`).

---

## 5. Tareas, en orden

Cada tarea: lee los ficheros citados, haz el cambio, verifica (§3), actualiza
`PLAN.md` (marca ✔ con fecha y cifras) y haz commit en `main`. Una tarea por
commit. Si una tarea necesita la placa, prepárala sin placa y deja la prueba en
placa al final con la secuencia exacta escrita en el commit o en `PLAN.md`.

### T1 — Solo la imagen FPGA validada (F19b) · prioridad máxima

Problema: el servidor y `make fpga` cargan la imagen lab de **versión más
alta** de `firmware/out/`, aunque no esté validada (así cargó la 0.16.104 y la
recepción falló).

1. Fichero versionado `firmware/lab_validada.txt` con dos campos: nombre del
   `.rbf` y su sha256 (hoy la 0.16.103, sha arriba). Solo el responsable lo
   cambia tras probar una imagen en placa; `firmware/build_lab.sh` no lo toca.
2. En `src/sdr/fpga_lab.c` / `source.c` (función de carga al arrancar,
   `source_fpga_ensure`): por defecto cargar **solo** la indicada en
   `lab_validada.txt`, comprobando que su sha256 coincide con el fichero y con
   su `.sha256`. `--fpga-lab=<ruta>` explícita sigue permitiendo otra.
3. Si ya hay una lab cargada de **otra versión** (se lee con
   `bladerf_fpga_version`), recargar la validada (hoy dice «omitida»).
4. Robustez tras cargar: si el primer arranque del flujo da `sync_rx` *timed
   out* o *I/O failure*, cerrar y reabrir el dispositivo y reintentar 1 vez; si
   sigue fallando, cargar la de serie en RAM y seguir, avisando en `status`.
5. `Makefile`: `fpga` y `run` usan la validada; avisa si falta.
6. Tests con la fuente simulada en `tests/test_fpga_load.c` para 2–4.
7. En placa: arrancar desde la de serie → debe cargar la 0.16.103; arrancar
   con la 0.16.104 cargada → debe recargar la 0.16.103; FM con audio y RDS.

### T2 — Puerto aleatorio por defecto (petición del usuario) + N5

1. Sin `--port`, el servidor escucha en un puerto que elige el sistema (bind al
   puerto 0 y `getsockname`) e imprime de forma muy visible la URL
   `http://host:puerto/` por stdout y en el log. `--port N` sigue fijando uno.
   La sesión guardada **no** restaura el puerto.
2. Revisa todo lo que asuma 8090: ayuda de `main.c`, `docs/`, `README.md`,
   `AGENTS.md` §7 (cámbialo a «aleatorio salvo `--port`»). `make webtest` ya
   pasa puertos explícitos: compruébalo.
3. Test: dos instancias sin `--port` a la vez → puertos distintos y ambas
   responden (`tests/test_port.c` existe en la rama WIP).
4. Termina N5 (ver `PLAN.md` fila N5): sesión guardada y restaurada
   (`--no-restore`), marcadores de frecuencia con nombre (órdenes
   `bookmark_add/remove/list`, lista en la web, marcas en el espectro, Ctrl+K),
   registro de eventos rotado con límite de disco y API `GET /api/events`
   paginada con filtros, «buscar en el histórico» en la web. Los ficheros están
   en la rama WIP. Fuzz corto (`FUZZ_SECONDS=10 tests/fuzz/run.sh`) limpio.

### T3 — `make run` (petición del usuario)

`make run` compila y arranca el servidor con la FPGA optimizada cargada en RAM
(validada, T1) y puerto aleatorio (T2), mostrando la URL. `make run
RUN_ARGS="--profile fm"` pasa opciones. `make fpga`, `make fpga-stock`, `make
fpga-info`, `make help` como en la rama WIP. Documenta en `README.md` y en
`docs/uso/GUIA.md` (§18). Prueba en placa: `make run`, abrir la URL, perfil FM,
oír audio.

### T4 — Campaña de capturas reales con la antena actual (solo recepción)

Objetivo: primeras capturas reales para el artículo y para protocolos que nunca
han visto señal en el aire. **Nada transmite.** Con la antena actual (buena en
VHF/UHF hasta 1 GHz):

| Banda | Orden orientativa | Qué buscar |
|---|---|---|
| ADS-B 1090 MHz | `--profile adsb` | aviones; comparar con un decodificador de referencia si está instalado |
| VDL2 136,975 MHz | `--profile vdl2` | tramas AVLC/ACARS |
| ACARS 131,525/131,725 | `--profile acars` | mensajes |
| AIS 161,975/162,025 | `--profile maritimo` | barcos (Pamplona está lejos del mar: puede no haber nada) |
| ISM 433,92 / 868 MHz | `--profile ism433`, `ism868` | sensores |
| LoRa 868 MHz | `--profile lora` | tramas LoRaWAN |
| LTE banda 20 | `--freq 806000000 --rate 15360000 --decode lte` | celdas con SIB1 (ya funciona) |
| TDT | pestaña TV, exploración | múltiplex, vídeo y audio |

Graba 1–5 min por banda con la web (botón grabar) en `build/capturas/` (fuera
de git), ejecuta `--replay <captura> --labels <salida>` y documenta en
`PLAN.md` (P4) y `docs/calidad/VALIDACION.md` qué se decodificó. Si una captura
corta (≤ 2 MB) es buena para regresión, añádela como caso real con su entrada
en `mkfixtures.py` y `esperado.json` (fuente: «captura propia, Pamplona»; solo
datos de difusión).

### T5 — Comparación de sensibilidad frente a herramientas de referencia

Con el inyector (`paper/herramientas/inyector/`) genera el mismo conjunto de
capturas con SNR conocida y decodifícalo con BladeRF Lab y, si están
instaladas en el sistema (no se instalan, solo se usan si existen), con
readsb/dump1090, AIS-catcher, rtl_433 y multimon-ng. Tabla de SNR al 50 % y
al 90 % por herramienta en `paper/exp/comparacion/`. Sirve para el artículo y
para saber dónde mejorar.

### T6 — FPGA lab 1.4 (F12)

Motor de espectro configurable: FFT 256–8192, ventana por ROM (rectangular,
Hann, Blackman-Harris), promedio exponencial 2^-k, retención de máximo/mínimo,
bit 9 de CAPS, por defecto igual que la 1.3. Lo hecho está en la rama WIP
(modelo C, bancos) y en la rama `lab` de `firmware/bladeRF` sin commit.
Pasos: simulación bit a bit contra el modelo C (≥ 200 tramas aleatorias por
caso), `run_lab_regs.sh`, Quartus con **setup ≥ +0,1 ns en los 4 modelos con
2 semillas** (la colocación varía mucho entre semillas; segmenta los caminos
nuevos), `.rbf` 0.16.104 + `.sha256`, parche `firmware/patches/0005-*`,
`docs/hardware/FIRMWARE.md` §18. Prueba en placa y, solo si pasa, actualiza
`firmware/lab_validada.txt`. Después, la parte de host (selector de FFT,
ventana y modo en `web/js/hardware.js`).

### T7 — Resto del plan (ver `PLAN.md` para el detalle de cada una)

En este orden sugerido:
1. **W11** primer uso (recorrido guiado, modo demostración sin placa).
2. **N6** grabación mejor (disparo por squelch/decodificador, límite de disco,
   reproducción desde la web).
3. **N2** perfiles `auto:true` (el test `test_auto` es sensible a tiempos bajo TSan).
4. **D11** protocolos nuevos uno por tarea (NAVTEX, radiosondas DFM/M10/M20,
   Meteor-M LRPT, TETRA solo metadatos, Iridium), cada uno con modulador,
   test sintético y `dec_emit_span` (convención en `src/decoders/decoder.h`).
5. **W14** disposición de paneles; **W16** panel de hardware y FPGA;
   **W17** idiomas; **W18** sistema de diseño; **W1** mapa vectorial propio.
6. **D6** TDT en el aire (necesita la antena de TV del usuario); **D7** DAB+
   audio (pregunta antes al usuario).
7. **F2–F9, F13–F18** de la FPGA (cada una con simulación, temporización y
   prueba en placa; ver `PLAN.md` fase 5 y 5b).
8. **T1–T3** de emisión (calibración por cable con atenuador: **requiere
   permiso del usuario**).
9. **Artículo**: P4 (campaña ≥ 20 h, necesita USB 3 y antenas), P5
   (anonimizar y empaquetar), P6 completo con datos reales largos, P7
   (figuras por guion), P8 (LaTeX), P9 (revisión simulada). P0 y P10 los
   decide el usuario (revista, autoría, política de IA, publicación).
10. **Z1** cierre: curso (`docs/presentacion/`, `node` + `soffice`), README,
    guía, matriz de validación y etiqueta `v2.1.0`.

---

## 6. Errores que ya se cometieron (no los repitas)

- Matar procesos con `pkill -f <patrón>`: mató el servidor del usuario y el
  propio shell. Usa PID concretos.
- Guardar guiones en directorios temporales compartidos entre agentes: otro
  agente los sobrescribió y se lanzó una compilación de FPGA por error. Usa
  `build/<tarea>/`.
- Dar por buena una imagen de FPGA por compilar: hay que mirar
  `firmware/out/reports_lab/labxA9.sta.summary` (setup en los 4 modelos) y
  probar en placa.
- Exagerar la validación: un protocolo solo es «datos reales» si se ha
  decodificado una grabación o captura real; con vectores o referencia es
  «sintético/referencia».
- Comparar con umbrales absolutos de FPS o CPU en una máquina cargada: usa
  criterios relativos medidos en la misma ejecución.
- Dejar el servidor de prueba abierto: bloquea la placa para la siguiente prueba
  («No devices available»). Espera a que termine o mata su PID.
- Escribir el Makefile en el worktree de pruebas (`build/hwtree`) en lugar del
  repositorio principal.

---

## 7. Cómo informar al usuario

Español, frases cortas, con cifras medidas (tasas, eventos, SNR) y lo que no
funciona dicho claramente. Antes de cualquier acción con la placa que no sea
recibir (cargar otra imagen en RAM incluido), avisa; nunca escribas la flash ni
transmitas.
