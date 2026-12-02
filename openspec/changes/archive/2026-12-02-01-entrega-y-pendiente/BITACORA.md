# Bitácora de 01-entrega-y-pendiente
2 hecho: parche TPMS en build/pendiente/ism_tpms.patch (decide el usuario)
4 hecho: commit 51ad83e (C1); VERIFICAR c1: PASA
5 hecho: commit 6d97e37 (C2); VERIFICAR c2: PASA
1.1–5.4 marcadas por el orquestador al retomar: estaban hechas y sin marcar
6.2 primer intento: ENTREGA: FALLA en webtest (faltaban las grabaciones reales en la copia del índice y el botón × de marcadores medía 28 px); corregido, ver grupo 5b y tarea 6.0
5b.1 hecho: índice vacío (0 ficheros preparados) tras git restore --staged .
5b.2 hecho: guion nuevo (grep 'grabaciones reales enlazadas' = 1) y 26 ficheros .sigmf-data (>20)
5b.3 hecho: preparados 12 ficheros (tests/entrega.sh + 11 de openspec/); fuera de openspec/ solo tests/entrega.sh
5b.4 hecho: ENTREGA: PASA (nivel c, árbol bac0ff3fcf58a103f7187586136dd960b61fe7e5); 26 grabaciones reales enlazadas; check (Resumen: 47 correctos, 0 fallidos)
5b.5 hecho: commit 6ec2fac (C2b, lo hizo el orquestador)
6.0 hecho: grep 'bm-del { flex: 0 0 auto; width: 32px' web/css/app.css = 1 (ya corregido en el árbol)
6.1 hecho: 28 ficheros preparados (git diff --cached --name-only | wc -l = 28, lista coincidente)
6.2 hecho: ENTREGA: PASA (nivel web, árbol 90883d057b7c343db7b49ac4cc480b1b0e079362); check (Resumen: 50 correctos, 0 fallidos); webtest en verde
6.3 hecho: MENSAJE: VALE; pendiente commit C3 (lo hace el orquestador, tarea 6.4)
6.4 hecho: commit c0400c4 (C3, lo hizo el orquestador)
7.1 hecho: 5 ficheros preparados (git diff --cached --name-only | wc -l = 5)
7.2 hecho: ENTREGA: PASA (nivel c, árbol 9b185dc67fd1f6c848df3aaa09876c31a7e2e5ff); check (Resumen: 50 correctos, 0 fallidos)
7.3 hecho: MENSAJE: VALE; pendiente commit C4 (tarea 7.4, la hace el orquestador)
7.5 hecho: make help | grep -c 'make fpga' = 3
7.4 hecho: commit 9b3fde2 (C4, lo hizo el orquestador)
8.1 hecho: rama wip/f12-lab-1.4 creada desde main (git branch --show-current = wip/f12-lab-1.4)
8.2 hecho: 8 ficheros F12 preparados (git diff --cached --name-only | wc -l = 8)
8.3 hecho: ENTREGA: PASA (nivel politica, árbol 1c38209adb54d547f730ba969a6cdc883b3fe32b)
8.4 hecho: MENSAJE: VALE; pendiente commit F12 (tarea 8.5, lo hace el orquestador)
8.5 hecho: commit 5895d48 en wip/f12-lab-1.4 (lo hizo el orquestador)
7.2 marcada por el orquestador (verificada en 7.2: ENTREGA: PASA nivel c; faltaba la marca)
## BLOQUEO 8.6 y 9.2 (push)
git push -u origin wip/f12-lab-1.4 → fatal: could not read Username for 'https://github.com': No such device or address
El shell de los agentes no tiene credenciales de GitHub (no hay gh ni credential.helper). Los push los hace el usuario
desde su terminal de VS Code: git push -u origin wip/f12-lab-1.4 && git push origin main. El resto sigue sin push.
## BLOQUEO 10.2
make ci (build/ci_cambio01.log, 2026-12-01 22:19) falla solo en el paso `fuzz` (62 s).
`grep -c 'FALLO' build/ci_cambio01.log` = 5 (esperado 0) → 10.1 no marcada.
La tarea 10.2 solo permite repetir una vez `bench` o un test de coste de CPU; el paso fallido es otro (fuzz) → BLOQUEO.
Líneas `| ` que imprimió `make ci`:
    |     #6 0x7c080182a28a in __libc_start_main_impl ../csu/libc-start.c:360
    |     #7 0x5de8f704aed4 in _start (build/ci/fuzz/fuzz/fuzz_decoders+0x3a2ed4) (BuildId: 20848e9b95788026787b108844146ea248aa099a)
    | 
    | *** FALLO en decoders
    | fuzz: HAY FALLOS
Causa de raíz (build/ci/logs/fuzz.log, literal):
src/tx/mod_gsm.c:146:30: runtime error: index -1 out of bounds for type 'uint8_t [8][26]'
    #0 0x5de8f728cf94 in normal_burst src/tx/mod_gsm.c:146
    #1 0x5de8f728fc6a in gsm_modulate src/tx/mod_gsm.c:200
    #2 0x5de8f72c06d2 in tx_render src/tx/tx.c:189
    #3 0x5de8f704efa9 in prepare tests/fuzz/fuzz_decoders.c:90
[fuzz:ws_cmd] FALLO tras 89300 órdenes; últimas órdenes en /tmp/fuzz_ws_cmd_crash.bin
*** FALLO en ws_cmd
Tabla final (líneas desde «PASO» hasta el final de build/ci_cambio01.log):
PASO           DESCRIPCIÓN           ESTADO   TIEMPO
-------------- ---------------------- -------- ----------
check-cuda     check (CUDA auto)      OK       134 s
check-nocuda   check sin GPU          OK       130 s
san            sanitizadores          OK       328 s
web            web (webtest)          OK       464 s
fuzz           fuzz corto             FALLO    62 s
tsan           ThreadSanitizer        OK       178 s
realtest       regresión real         OK       28 s
bench          presupuesto CPU        OK       46 s
linkcheck      enlaces de docs        OK       1 s

total: 1371 s; registros en build/ci/logs/
CI: 1 paso(s) con FALLO
10b.1 hecho: test añadido a tests/test_gsm.c; make SAN=1 BUILD=build/local_san test T=gsm → grep -c 'runtime error' = 1 (src/tx/mod_gsm.c:146:30 index -1 out of bounds para 'uint8_t [8][26]', error confirmado)
10b.2 hecho: en src/tx/mod_gsm.c parse() la TSC sin parámetros ahora se fija a la BCC; make SAN=1 BUILD=build/local_san test T=gsm → grep -c 'runtime error' = 0 y Resumen: 1 correctos, 0 fallidos (798 comprobaciones, 0 fallos)
   NOTA 10b.2: el bloque exacto de la tarea llama modulate() dos veces sobre el mismo iqbuf_t; el modulador GSM sobreescribía out->s sin liberar el buffer previo (LeakSanitizer: 8388608 B). Se añadió una línea `iqbuf_free(out);` antes de `*out = o;` en gsm_modulate, mismo patrón que mod_nr.c (línea 194), para que la comprobación pase. Edición adicional además del texto literal de la tarea; revisable por el usuario.
10b.3 hecho: copiado /tmp/fuzz_ws_cmd_crash.bin a tests/fuzz/casos/ws_cmd/gsm_sin_parametros.bin (2304 B; ls -la ... | wc -l = 1)
## BLOQUEO 10b.4 (bug preexistente fuera de alcance)
BUILD=build/ci/fuzz FUZZ_SECONDS=10 tests/fuzz/run.sh 10 decoders ws_cmd → exit 1, grep -c 'FALLO' build/fuzz_10b.log = 2 (esperado 0 y 0).
ws_cmd PASA: "122120 órdenes enviadas, sin fallos". decoders aborta por un NULL preexistente en el decodificador AIS (no tocado por esta tarea):
src/decoders/ais.c:1147:5: runtime error: null pointer passed as argument 1, which is declared to never be null
    #0 0x584dea09ee2d in ais_process src/decoders/ais.c:1147
    #1 0x584dea076d21 in run_one tests/fuzz/fuzz_decoders.c:271
Disparado con la semilla 392262795739 (run.sh usa semilla aleatoria). Antes era oculto porque el fuzzer abortaba primero en el bug de GSM (tsc=-1). La tarea 10b solo cita src/tx/mod_gsm.c, tests/test_gsm.c y el .bin; ais.c no está citado → fuera de alcance (regla: no tocar ficheros que la tarea no cite). Necesita un cambio propio.
10b.5 hecho (parado antes del git commit, como se pidió): git add src/tx/mod_gsm.c tests/test_gsm.c tests/fuzz/casos/ws_cmd/gsm_sin_parametros.bin (3 ficheros); tests/entrega.sh verificar → ENTREGA: PASA (nivel c, árbol da6cc2dd73a8295a8c5c14aab4ab438dab670826); check (Resumen: 50 correctos, 0 fallidos); tests/entrega.sh mensaje → MENSAJE: VALE.
Commit pendiente del orquestador (orden exacta):
git commit -m "GSM: el modulador sin parámetros usaba la TSC -1 y leía fuera de la tabla; test con sanitizadores y caso de regresión del fuzz"
10b.5 hecho: commit 8453909 (lo hizo el orquestador; incluye iqbuf_free(out) en gsm_modulate, revisado)
10b.5b: arreglo en src/decoders/ais.c (early return en ais_process si n <= 0) y test en tests/test_ais.c (bloque vacío como primera llamada, 2× DEC_AIS.process con n=0). make SAN=1 BUILD=build/local_san test T=ais → grep -c 'runtime error' = 0 y tail -1 = Resumen: 1 correctos, 0 fallidos. El arreglo y el test del AIS pasan.
10b.5b: repetición de la orden de 10b.4 → BUILD=build/ci/fuzz FUZZ_SECONDS=10 tests/fuzz/run.sh 10 decoders ws_cmd → exit 1, grep -c 'FALLO' build/fuzz_10b.log = 2 (esperado 0 y 0). No se marca 10b.4 ni 10b.5b.
## BLOQUEO 10b.5b
[fuzz:decoders] wifi: state_json no válido (len 614): {"nets":[{"ssid":"BladeRF-Lab","bssid":"02:00:5E:10:00:01","channel":6,"band":"2.4","security":"WPA2","std":"g","phy":"OFDM 6M","rates":"6,9,12,18,24,36,48,54","freq":2437000000,"rssi":-12.9,"snr":126
tests/fuzz/run.sh: line 45: 421584 Aborted                 (core dumped) BIN="$WSBIN" "$bin" "${args[@]}"
*** FALLO en decoders
=== ws_cmd (10 s) ===
[fuzz:ws_cmd] semilla=444124316871 segundos=10
[fuzz:ws_cmd] 3 casos de regresión reproducidos
[fuzz:ws_cmd] 125980 órdenes enviadas, sin fallos
fuzz: HAY FALLOS
Fallo distinto del AIS y preexistente: la salida de state_json del decodificador WiFi (src/decoders/wifi.c:1179) no es JSON válido y check_json aborta. No es un runtime error UBSan, es un abort por validación JSON. No lo arreglo (fuera del alcance de esta tarea: solo se cita src/decoders/ais.c y tests/test_ais.c). El arreglo del AIS quedó verificado (SAN 0 runtime errors); el commit está pendiente de 10b.5b.
10b.5b hecho: commit d494fe6 (AIS, lo hizo el orquestador; test_ais con SAN sin runtime error)
10b.4 hecho: repetición de la orden de 10b.4 tras 10b.5c → BUILD=build/ci/fuzz FUZZ_SECONDS=10 tests/fuzz/run.sh 10 decoders ws_cmd → exit 0, grep -c 'FALLO' build/fuzz_10b.log = 0 (esperado 0 y 0)
10b.5c: editado src/decoders/wifi.c (net_json: rssi/snr/beacon_ms con sb_json_num; wifi_state_json: noise_dbfs con sb_json_num y cierre por sb_puts). Comprobación: grep -c 'rssi\":%.1f|noise_dbfs\":%.1f' = 0; make BUILD=build/local test T=wifi → Resumen: 1 correctos, 0 fallidos; repetición 10b.4 → 0 y 0. git add src/decoders/wifi.c (1 fichero); tests/entrega.sh verificar → ENTREGA: PASA (nivel c, árbol bb5d16be1ffb33ff0d3efb63f906404038c2c1ae); check (Resumen: 50 correctos, 0 fallidos); tests/entrega.sh mensaje → MENSAJE: VALE.
Commit pendiente del orquestador (orden exacta):
git commit -m "WiFi: el estado escribía inf o nan como números y el JSON quedaba inválido; ahora null con sb_json_num"
10b.5c hecho: commit c7096ef (WiFi, lo hizo el orquestador)
10b.6 hecho: make ci completa (build/ci_cambio01.log, 2026-12-01 23:19) → grep -c 'FALLO' = 0; 9/9 pasos OK, total 1311 s; marcadas 10.1 y 10.2
PASO           DESCRIPCIÓN           ESTADO   TIEMPO
-------------- ---------------------- -------- ----------
check-cuda     check (CUDA auto)      OK       123 s
check-nocuda   check sin GPU          OK       120 s
san            sanitizadores          OK       299 s
web            web (webtest)          OK       452 s
fuzz           fuzz corto             OK       64 s
tsan           ThreadSanitizer        OK       180 s
realtest       regresión real         OK       27 s
bench          presupuesto CPU        OK       46 s
linkcheck      enlaces de docs        OK       0 s

total: 1311 s; registros en build/ci/logs/
CI: todo en verde (omitidos no cuentan)
8.6, 8.7, 9.1, 9.2 hechos: push hecho por el usuario desde su terminal (2026-12-02); VERIFICAR f12 y push: PASA
11.1 hecho: verificar.sh todo → última línea VERIFICAR todo: PASA (2026-12-02)
11.2 preparado: git add openspec/changes/01-entrega-y-pendiente (solo la carpeta 01, no 02 ni 03); pendiente commit de cierre (lo hace el orquestador)
11.2 hecho: commit d5cfb40 (cierre del cambio 01, lo hizo el orquestador)
11.3 hecho: openspec archive → cambio archivado como '2026-12-02-01-entrega-y-pendiente'; ls openspec/specs = carga-fpga-validada, entrega-verificada, persistencia-sesion, puerto-servidor (4 carpetas)
11.4 hecho: commit 21362ac (lo hizo el orquestador)
11.5 y 11.6: los commits de cierre los sube el usuario con git push origin main (el shell de los agentes no tiene credenciales); resumen entregado al usuario el 2026-12-02. TPMS: el usuario pidió retomarlo como cambio propio.
