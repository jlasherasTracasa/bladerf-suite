# Hoja de ruta: ser la mejor suite en recepción, emisión y firmware

Este documento dice **qué hay que conseguir, en qué orden y cómo se demuestra**
para que BladeRF Lab sea mejor que cualquier otra suite de SDR. No es una lista
de tareas ejecutable: cada fila se convierte en un cambio de OpenSpec propio
(`openspec/changes/NN-<id>`), con el mismo nivel de detalle que los cambios 01,
02 y 03 (decisiones cerradas, tests de aceptación en `anexos/`, `verificar.sh`).
Sustituye como guía de prioridades a `PLAN.md` §2; los identificadores entre
paréntesis (N4, F4, T1…) son los de `PLAN.md`.

## 0. Qué significa «mejor» (y cómo se mide)

«Mejor» no se afirma: **se mide contra la mejor herramienta de cada terreno y
se publica el resultado**. Sin esa tabla no se puede saber dónde se gana, dónde
se pierde ni si una mejora sirve.

| Terreno | Rival de referencia | Estado de BladeRF Lab hoy (medido) |
|---|---|---|
| ADS-B | `dump1090` / readsb | solo sintético y vectores; sin comparar en SNR |
| AIS | AIS-catcher | +2,3 dB frente a la versión anterior; SNR50 10,2 dB; sin comparar |
| ACARS / VDL2 | `acarsdec` / `dumpvdl2` | VDL2 38 de 41 tramas de `dumpvdl2` |
| POCSAG / FLEX | `multimon-ng` | iguales en las grabaciones reales (24/24 FLEX 6400) |
| APRS | `direwolf` | datos reales; SNR50 9,3 dB; sin comparar |
| ISM | `rtl_433` | 8 modelos iguales (rtl_433 conoce más de 200) |
| LoRa | gr-lora_sdr | SNR50 −4,8 dB; solo sintético |
| RDS | `redsea` | en el aire; sin comparar |
| Espectro y manejo | SDR++, SDRangel, OpenWebRX+ | cascada WebGL, 61,44 Msps sin pérdidas, espectro en FPGA con < 1 % de CPU |
| Emisión | SDRangel, GNU Radio, URH | 21 moduladores, solo modo fichero validado; sin calibrar |
| Firmware | imagen de serie de Nuand | imagen lab 1.3: espectro en FPGA, SC8 con ganancia, telemetría |

Lo que ya nos distingue y hay que conservar: un solo binario sin dependencias,
modulador y decodificador **emparejados** para 21 protocolos, etiquetado en tres
niveles para conjuntos de datos, imagen de FPGA propia y política de emisión con
lista blanca.

### Fase 0 — El marcador (obligatoria antes de todo lo demás)

| ID | Cambio | Terminado cuando | Necesita |
|---|---|---|---|
| M1 | **Marcador de sensibilidad** (T5): con el inyector (`paper/herramientas/inyector/`) se generan las mismas capturas con SNR conocida y se decodifican con BladeRF Lab y con cada rival que esté instalado (hoy: `dump1090`, `rtl_433`, `multimon-ng`, `dumpvdl2`, `direwolf`, `acarsdec`; no se instala nada: AIS-catcher, readsb, `redsea` o gr-lora_sdr solo entran si el usuario los instala). Una orden, `make marcador`, escribe `docs/calidad/MARCADOR.md` con SNR al 50 % y al 90 % por protocolo y herramienta, con 3 semillas | La tabla se regenera con una orden y entra en `make ci` como aviso (no bloquea) | Nada: sin placa |
| M2 | **Marcador de rendimiento**: Msps sostenidos sin pérdidas, CPU por decodificador, latencia de espectro a pantalla y de señal a evento, memoria tras 8 h | `docs/arquitectura/RENDIMIENTO.md` generado por guion | Placa para la parte USB |
| M3 | **Marcador de emisión**: EVM, rechazo de imagen, fuga de portadora y máscara espectral de cada modulador, medidos primero en fichero (modulador → analizador propio) y luego por cable | Tabla de los 21 moduladores en `docs/calidad/VALIDACION.md` | Fichero: nada. Cable: usuario |

**Regla desde aquí:** ningún cambio de recepción o emisión se da por bueno si no
mejora su fila del marcador o, como mínimo, no la empeora.

## 1. Recepción: ganar en sensibilidad, en ancho de banda útil y en manejo

Meta: **igualar o superar al rival en SNR50 en todos los protocolos compartidos
y ganar por ≥ 1 dB en al menos cinco**, decodificando todo el ancho de banda a
la vez (lo que ninguna herramienta de un solo protocolo hace).

| Orden | ID | Cambio | Meta medible | Necesita |
|---|---|---|---|---|
| 1 | R1 | **ADS-B a 2,4–8 Msps con demodulación por fase y corrección por confianza de bit** (ampliar D9, D10): más tasa, correlación de preámbulo fina, corrección de 1–2 bits solo en bits dudosos, CPR local | ≥ mensajes que `dump1090` en la misma captura real y SNR50 ≤ la suya | Captura real (antena 1090) |
| 2 | R2 | **AIS coherente** (D9): demodulador GMSK con Viterbi o PLVA, los dos canales con un DDC | SNR50 ≤ 8 dB (hoy 10,2) y más barcos que AIS-catcher en la misma captura | Nada (sintético) + captura |
| 3 | R3 | **Decisión blanda de extremo a extremo**: POCSAG/FLEX con BCH blando, APRS con corrección de un bit por CRC, ACARS con paridad blanda | −1 dB de SNR50 en cada uno sin subir los falsos positivos (0 en 1 h de ruido) | Nada |
| 4 | R4 | **ISM al nivel de `rtl_433`**: de 8 a ≥ 60 modelos, cada uno con vector real público y test | Mismos eventos que `rtl_433` en su colección de muestras para esos modelos | Nada (muestras públicas) |
| 5 | R5 | **Perfiles automáticos** (N2): el host crea decodificadores sobre lo que ve el detector, con clasificación por banda, ancho y forma | De señal desconocida a primer mensaje sin tocar nada, en < 5 s, en los 8 protocolos más comunes | Nada |
| 6 | R6 | **Recepción 2×2** (N4): RX1 + RX2 coherentes, diversidad por combinación y estimación de dirección | +2,5 dB de SNR con combinación en señal débil; rumbo con error < 10° en banco | Placa + 2 antenas |
| 7 | R7 | **Grabación completa** (resto de N6): predisparo, disparo por decodificador, reproducción desde la web con barra de tiempo y exportación de etiquetas | Capturar una ráfaga ISM entera con 0,5 s de predisparo y reproducirla en la web | Nada |
| 8 | R8 | **Protocolos que otros no juntan** (D11, uno por cambio): NAVTEX, radiosondas DFM/M10/M20, Meteor-M LRPT, TETRA (solo difusión), Iridium (anillo), DAB+ con audio (D7), TDT en el aire (D6) | Cada uno con modulador, test sintético y una grabación real | Varios: antena o decisión del usuario |
| 9 | R9 | **Interfaz** (W1, W2, W14, W16, W17, W18): vista de constelación/ojo por decodificador, mapa vectorial propio, paneles configurables, idiomas | Las 12 tareas de `docs/calidad/UX.md` con menos clics que en SDR++ y OpenWebRX+ (medidos igual) | Nada |

## 2. Emisión: de «genera ficheros» a transmisor calibrado y demostrado

Meta: **cada modulador demostrado con el decodificador de un tercero**, señal
calibrada y política de seguridad imposible de saltar. Todo lo que toque la
antena o un cable exige permiso expreso del usuario en ese momento.

| Orden | ID | Cambio | Meta medible | Necesita |
|---|---|---|---|---|
| 1 | E1 | **Interoperabilidad en fichero**: lo que generan nuestros moduladores lo decodifican `dump1090`, `multimon-ng`, `direwolf`, `rtl_433`, `dumpvdl2`, `acarsdec` y `redsea` | 100 % de las tramas generadas, decodificadas por el rival, en `make marcador` | Nada |
| 2 | E2 | **Analizador de calidad propio** (M3): EVM, error de frecuencia y de reloj, máscara y potencia de canal adyacente sobre cualquier SigMF | EVM < 3 % y máscara cumplida en los 21 moduladores, en fichero | Nada |
| 3 | E3 | **Seguridad de la emisión a prueba de ataques** (T3): tests que intentan saltarse lista blanca, ganancia, duración y ciclo de trabajo, también por WebSocket y con entradas hostiles | Ningún test consigue emitir fuera de política; fuzz de la orden `tx` 10 min sin fallos | Nada |
| 4 | E4 | **Simulador de canal y reproducción** con desvanecimiento, multitrayecto, Doppler y deriva de reloj, usable desde la web | Curvas de BER frente a canal para 5 protocolos, por guion | Nada |
| 5 | E5 | **Calibración real por cable** (T1): rechazo de imagen y fuga de portadora de TX, potencia absoluta en dBm, tablas por frecuencia guardadas | Imagen y portadora ≤ −50 dBc de 70 MHz a 6 GHz | Usuario: cable TX→RX con atenuador ≥ 30 dB y permiso |
| 6 | E6 | **Bucle completo por cable** (T2): emitir cada modulador y decodificarlo con la propia placa | Tabla de los 21 en `docs/calidad/VALIDACION.md` | Usuario: cable y permiso |
| 7 | E7 | **Emisión programada y por ráfagas** con marca de tiempo de la FPGA (F17) | Instante de salida con error < 1 muestra respecto al programado | Placa + F17 |

## 3. Firmware: que la FPGA haga lo que el USB y la CPU no pueden

Meta: **decodificar muchos canales estrechos y ver todo el espectro a la vez
desde 61,44–122,88 Msps sin pasar las muestras por USB**. Eso no lo ofrece
ninguna suite sobre esta placa. Cada cambio de HDL exige: simulación bit a bit
contra el modelo C, temporización con margen ≥ +0,1 ns en los 4 modelos con 2
semillas, prueba en placa en RAM (nunca la flash) y solo entonces actualizar
`firmware/lab_validada.txt`.

| Orden | ID | Cambio | Meta medible | Necesita |
|---|---|---|---|---|
| 1 | F-A | **Cerrar la lab 1.4** (F12, rama `wip/f12-lab-1.4`): FFT 256–8192, ventanas, promedio y retención de máximo; parche `0005` reproducible | Simulación igual al modelo C en ≥ 200 tramas por caso; validada en placa | Quartus + placa |
| 2 | F-B | **Verificación automática** (F8, F18): `firmware/ci.sh`, registros generados desde un único fichero, bancos con estímulos aleatorios y aserciones | Una orden lanza todo; cada bloque con ≥ 1000 tramas aleatorias | Questa (sin placa) |
| 3 | F-C | **Espectro y muestras a la vez** (F3) y trama con CRC (F2) | Decodificar y ver el espectro de la FPGA al mismo tiempo, sin tramas corruptas | Quartus + placa |
| 4 | F-D | **DDC en la FPGA** (F4): NCO + CIC + FIR, 8 canales configurables | AIS + ACARS + POCSAG a la vez desde 61,44 Msps con < 5 % de CPU y la misma SNR50 que en CPU | Quartus + placa |
| 5 | F-E | **Corrección en origen** (F13): bloqueo de continua, desequilibrio IQ, saturación | Continua e imagen ≥ 20 dB más bajas que sin corregir | Quartus + placa |
| 6 | F-F | **Detector y captura con predisparo** (F5, F14) | Ráfagas ISM capturadas enteras desde 61,44 Msps | Quartus + placa |
| 7 | F-G | **Barrido dirigido por la FPGA** (F15) | 47 MHz–6 GHz en < 1 s por pasada, sin tramas mal etiquetadas | Quartus + placa |
| 8 | F-H | **122,88 Msps y dos canales** (F6) | Espectro de 122,88 MHz sin pérdidas por USB 3 | Quartus + placa |
| 9 | F-I | **ADS-B en la FPGA** (F16) y **emisión desde la FPGA** (F17) | Mismas tramas que en CPU ±1 % con CPU ≈ 0; tono y barrido para E5 | Quartus + placa; F17 con permiso |

## 4. Orden global recomendado

1. Cambios **01, 02 y 03** (en curso).
2. **M1** (marcador de sensibilidad) y **E1** (interoperabilidad en fichero): sin placa, y dicen dónde estamos.
3. En paralelo, sin placa: **R3**, **R2**, **R4**, **E2**, **E3**, **F-B**.
4. Con placa y antena: **R1**, **F-A**, **F-C**, **F-D** (el salto mayor frente a los demás), **M2**.
5. Con cable y permiso: **E5**, **E6**.
6. Después: **R5**, **R6**, **R7**, **F-E** a **F-I**, **E4**, **E7**, **R8**, **R9**.

## 5. Quién puede hacer cada cosa

| Tipo de cambio | Quién lo ejecuta | Por qué |
|---|---|---|
| Marcadores, interoperabilidad, tests de seguridad, modelos ISM con vector, documentación, interfaz | Cualquier agente siguiendo `tasks.md` | Son verificables por orden: el test dice si está bien |
| DSP de sensibilidad (R1–R3), concurrencia (R5), simulador de canal | Agente fuerte para el diseño y el test de aceptación; después, cualquiera para ejecutar | El riesgo está en el diseño, no en teclear |
| HDL (F-A a F-I) | Agente fuerte + usuario | Temporización y prueba en placa no se pueden delegar a ciegas |
| Cable, antena, emisión | Usuario presente | Reglas de `AGENTS.md` §6 |

## 6. Cómo se convierte una fila en un cambio

1. Proponerlo con la habilidad `openspec-propose` (`NN-<id>`), copiando la
   estructura de `openspec/changes/archive/*02-limite-disco-grabaciones`.
2. Escribir **primero** el test de aceptación y medir la línea base en el
   marcador; apuntarla en `design.md`.
3. Implementar una referencia, comprobar que el test pasa y que el marcador
   mejora; guardar test y parche en `anexos/`.
4. Escribir `tasks.md` con ancla, texto nuevo, orden de comprobación y salida
   esperada, y `verificar.sh` por grupo.
5. Ensayar las tareas en un clon antes de darlas por buenas.

## 7. Lo que no se va a hacer (límites que también nos distinguen)

- Decodificar voz, identidades de abonado o tráfico cifrado (`AGENTS.md` §0.12).
- Emitir fuera de la lista blanca, ni «para probar».
- Escribir la flash de la placa o el firmware del FX3.
- Añadir dependencias de terceros para ganar un decibelio.
