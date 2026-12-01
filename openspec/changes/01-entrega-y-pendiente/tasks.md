# Tasks

Antes de empezar lee enteros `openspec/LEEME.md`, `proposal.md` y `design.md` de este cambio.
Todas las órdenes se ejecutan desde la **raíz del repositorio**.
`V` es una abreviatura de `openspec/changes/01-entrega-y-pendiente/verificar.sh`.
Cada tarea termina con **Comprueba** (orden) y **Esperado** (salida). Sin la salida esperada no se marca.

Este cambio no escribe código: solo ordena, verifica, confirma y sube. No abras ningún fichero de `src/` para editarlo.

## 1. Estado inicial

- [x] 1.1 Crea la bitácora: fichero nuevo `openspec/changes/01-entrega-y-pendiente/BITACORA.md` con una sola línea: `# Bitácora de 01-entrega-y-pendiente`. **Comprueba:** `head -1 openspec/changes/01-entrega-y-pendiente/BITACORA.md` **Esperado:** `# Bitácora de 01-entrega-y-pendiente`
- [x] 1.2 Comprueba la rama y el remoto. **Comprueba:** `git fetch origin && git status -sb | head -1` **Esperado:** exactamente `## main...origin/main` (sin `ahead` ni `behind`). Si dice otra cosa: BLOQUEO.
- [x] 1.3 Comprueba las herramientas. **Comprueba:** `openspec/changes/01-entrega-y-pendiente/verificar.sh inicio` **Esperado:** última línea `VERIFICAR inicio: PASA`
- [x] 1.4 Comprueba que OpenSpec valida el plan. **Comprueba:** `OPENSPEC_TELEMETRY=0 openspec validate --all --strict | tail -1` **Esperado:** `Totals: 3 passed, 0 failed (3 items)`

## 2. Apartar el cambio TPMS del modulador ISM (design.md, decisión 4)

- [x] 2.1 Guarda el cambio como parche fuera de git. Ejecuta estas dos órdenes: `mkdir -p build/pendiente` y `git diff -- src/decoders/ism_protocols.c src/decoders/ism_protocols.h src/tx/mod_ism.c tests/test_ism.c > build/pendiente/ism_tpms.patch`. **Comprueba:** `grep -c '^diff --git' build/pendiente/ism_tpms.patch` **Esperado:** `4`. Si sale `0` y la tarea 2.2 ya estaba hecha de una sesión anterior, no repitas 2.1: pasa a 2.3.
- [x] 2.2 Solo si 2.1 dio `4`: restaura esos 4 ficheros (única vez que se usa esta orden): `git checkout -- src/decoders/ism_protocols.c src/decoders/ism_protocols.h src/tx/mod_ism.c tests/test_ism.c`. **Comprueba:** `git diff --stat -- src/decoders/ism_protocols.c src/decoders/ism_protocols.h src/tx/mod_ism.c tests/test_ism.c | wc -l` **Esperado:** `0`
- [x] 2.3 **Comprueba:** `openspec/changes/01-entrega-y-pendiente/verificar.sh tpms` **Esperado:** última línea `VERIFICAR tpms: PASA`. Apunta en la bitácora: `2 hecho: parche TPMS en build/pendiente/ism_tpms.patch (decide el usuario)`.

## 3. Vaciar el índice (se prepara de nuevo commit a commit)

- [x] 3.1 Saca todo del índice sin tocar los ficheros: `git restore --staged .` **Comprueba:** `git diff --cached --name-only | wc -l` **Esperado:** `0`
- [x] 3.2 Comprueba que no se ha perdido nada: **Comprueba:** `git status --short | wc -l` **Esperado:** un número entre `45` y `60` (los cambios siguen en el árbol de trabajo). Si sale menos de `40`: BLOQUEO.

## 4. Commit C1 — plan OpenSpec y guardián

- [x] 4.1 Prepara: `git add .gitignore openspec tests/entrega.sh` **Comprueba:** `git diff --cached --name-only | grep -v '^openspec/'` **Esperado:** exactamente dos líneas: `.gitignore` y `tests/entrega.sh`
- [x] 4.2 Verifica: `tests/entrega.sh verificar` (tarda unos 3 min). **Esperado:** última línea `ENTREGA: PASA (nivel c, ...)`
- [x] 4.3 Mensaje: `tests/entrega.sh mensaje "OpenSpec: plan de trabajo en tres cambios, reglas para agentes y guardián de entregas tests/entrega.sh"` **Esperado:** `MENSAJE: VALE` y debajo la orden `git commit`.
- [x] 4.4 Confirma con la orden que imprimió 4.3: `git commit -m "OpenSpec: plan de trabajo en tres cambios, reglas para agentes y guardián de entregas tests/entrega.sh"` **Comprueba:** `openspec/changes/01-entrega-y-pendiente/verificar.sh c1` **Esperado:** `VERIFICAR c1: PASA`

## 5. Commit C2 — solo la imagen FPGA validada

- [x] 5.1 Prepara exactamente estos 5 ficheros: `git add firmware/lab_validada.txt src/sdr/fpga_lab.c src/sdr/fpga_lab.h src/sdr/source.c tests/test_fpga_load.c` **Comprueba:** `git diff --cached --name-only | wc -l` **Esperado:** `5`
- [x] 5.2 Verifica: `tests/entrega.sh verificar` **Esperado:** última línea `ENTREGA: PASA (nivel c, ...)` y una línea `vale:  check (Resumen: 47 correctos, 0 fallidos)`
- [x] 5.3 Mensaje: `tests/entrega.sh mensaje "FPGA: el servidor carga solo la imagen lab validada (firmware/lab_validada.txt con sha256) y vuelve a la de serie si la lectura falla"` **Esperado:** `MENSAJE: VALE`
- [x] 5.4 Confirma: `git commit -m "FPGA: el servidor carga solo la imagen lab validada (firmware/lab_validada.txt con sha256) y vuelve a la de serie si la lectura falla"` **Comprueba:** `openspec/changes/01-entrega-y-pendiente/verificar.sh c2` **Esperado:** `VERIFICAR c2: PASA`

## 5b. Commit C2b — guardián con los datos de prueba enlazados y hoja de ruta

Por qué: la primera versión de `tests/entrega.sh` (commit C1) exportaba el índice sin las grabaciones reales
(`tests/data/real/*.sigmf-data` no están en git), y tres baterías web no arrancaban en la copia. La versión
actual del fichero las enlaza. Hay que confirmarla **antes** de C3. Si en una sesión anterior C3 dio
`ENTREGA: FALLA` en `webtest`, era por esto y por el botón de la tarea 6.0.

- [x] 5b.1 Si hay algo preparado de un intento anterior, sácalo del índice (no toca los ficheros): `git restore --staged .` **Comprueba:** `git diff --cached --name-only | wc -l` **Esperado:** `0`
- [x] 5b.2 El guion es el nuevo: **Comprueba:** `grep -c 'grabaciones reales enlazadas' tests/entrega.sh; ls tests/data/real/*.sigmf-data | wc -l` **Esperado:** `1` y un número mayor que `20`. Si el segundo es `0`: ejecuta `python3 -I tests/data/real/mkfixtures.py` (descarga las grabaciones con su suma) y repite.
- [ ] 5b.3 Prepara: `git add tests/entrega.sh openspec` **Comprueba:** `git diff --cached --name-only | grep -v '^openspec/'` **Esperado:** exactamente `tests/entrega.sh`
- [ ] 5b.4 `tests/entrega.sh verificar` **Esperado:** una línea `grabaciones reales enlazadas` con un número mayor que 20 y última línea `ENTREGA: PASA (nivel c, ...)`
- [ ] 5b.5 `tests/entrega.sh mensaje "Guardián de entregas: enlaza las grabaciones reales en la copia del índice; hoja de ruta de recepción, emisión y firmware"` **Esperado:** `MENSAJE: VALE`. Después: `git commit -m "Guardián de entregas: enlaza las grabaciones reales en la copia del índice; hoja de ruta de recepción, emisión y firmware"` **Comprueba:** `git status --short tests/entrega.sh | wc -l` **Esperado:** `0`

## 6. Commit C3 — puerto aleatorio y persistencia N5

- [ ] 6.0 Comprueba que el botón de quitar marcador tiene tamaño táctil suficiente (ya está corregido en el árbol de trabajo: con 28 px la batería `responsive` fallaba en móvil cuando había un marcador). **Comprueba:** `grep -c 'bm-del { flex: 0 0 auto; width: 32px' web/css/app.css` **Esperado:** `1`. Si sale `0`: en `web/css/app.css`, en la regla `.bm-item .bm-del`, cambia `width: 28px` por `width: 32px`.
- [ ] 6.1 Prepara exactamente estos 28 ficheros (una sola orden, cópiala entera): `git add src/main.c src/net/server.c src/net/server.h src/util/bookmarks.c src/util/bookmarks.h src/util/evlog.c src/util/evlog.h src/util/persist.c src/util/persist.h src/util/session.c src/util/session.h tests/test_evlog.c tests/test_port.c tests/test_session.c tests/fuzz/fuzz_http.c tests/fuzz/fuzz_ws_cmd.c tests/web_e2e.mjs web/css/app.css web/index.html web/js/bookmarks.js web/js/history.js web/js/main.js web/js/palette.js web/js/spectrum.js web/js/util.js web/js/ws.js docs/arquitectura/WEBSOCKET.md PLAN.md` **Comprueba:** `git diff --cached --name-only | wc -l` **Esperado:** `28`
- [ ] 6.2 Verifica: `tests/entrega.sh verificar` (unos 10 min: compila, tests C y toda la batería web). **Esperado:** `Nivel: web`, una línea `vale:  check (Resumen: 50 correctos, 0 fallidos)`, una línea `vale:  webtest` y última línea `ENTREGA: PASA (nivel web, ...)`
- [ ] 6.3 Mensaje: `tests/entrega.sh mensaje "Puerto aleatorio por defecto y persistencia N5: sesión, marcadores, registro de eventos con límite de disco, API de eventos y panel de histórico"` **Esperado:** `MENSAJE: VALE`
- [ ] 6.4 Confirma: `git commit -m "Puerto aleatorio por defecto y persistencia N5: sesión, marcadores, registro de eventos con límite de disco, API de eventos y panel de histórico"` **Comprueba:** `openspec/changes/01-entrega-y-pendiente/verificar.sh c3` **Esperado:** `VERIFICAR c3: PASA`

## 7. Commit C4 — objetivos de make y documentación

- [ ] 7.1 Prepara exactamente estos 5 ficheros: `git add Makefile docs/uso/GUIA.md docs/PLAN_CONTINUACION.md README.md AGENTS.md` **Comprueba:** `git diff --cached --name-only | wc -l` **Esperado:** `5`
- [ ] 7.2 Verifica: `tests/entrega.sh verificar` **Esperado:** última línea `ENTREGA: PASA (nivel c, ...)`
- [ ] 7.3 Mensaje: `tests/entrega.sh mensaje "Makefile: objetivos run, fpga, fpga-stock, fpga-info y help; guía, README y AGENTS al día con el puerto aleatorio y la imagen validada"` **Esperado:** `MENSAJE: VALE`
- [ ] 7.4 Confirma: `git commit -m "Makefile: objetivos run, fpga, fpga-stock, fpga-info y help; guía, README y AGENTS al día con el puerto aleatorio y la imagen validada"` **Comprueba:** `openspec/changes/01-entrega-y-pendiente/verificar.sh c4` **Esperado:** `VERIFICAR c4: PASA`
- [ ] 7.5 No ejecutes `make run`, `make fpga` ni `make fpga-stock` para «probarlos»: abren la placa. El único objetivo nuevo que se puede ejecutar es `make help`. **Comprueba:** `make help | grep -c 'make fpga'` **Esperado:** `3`

## 8. F12 (FPGA lab 1.4) a una rama `wip/` (design.md, decisión 5)

- [ ] 8.1 Crea la rama desde `main`: `git switch -c wip/f12-lab-1.4` **Comprueba:** `git branch --show-current` **Esperado:** `wip/f12-lab-1.4`
- [ ] 8.2 Prepara exactamente estos 8 ficheros: `git add firmware/build_lab.sh firmware/model/spec_model.c firmware/model/spec_model.h firmware/model/spec_tool.c firmware/out/hosted-xA9-lab-0.16.104.rbf.sha256 firmware/sim/run_lab_f12.sh firmware/sim/tb_lab_regs.vhd firmware/sim/tb_rx_lab.vhd` **Comprueba:** `git diff --cached --name-only | wc -l` **Esperado:** `8`
- [ ] 8.3 Verifica: `tests/entrega.sh verificar` **Esperado:** `Nivel: politica` y última línea `ENTREGA: PASA (nivel politica, ...)`
- [ ] 8.4 Mensaje: `tests/entrega.sh mensaje "WIP F12 lab 1.4: modelo C, bancos de simulación y suma de la 0.16.104, sin validar; depende de HDL sin confirmar en firmware/bladeRF"` **Esperado:** `MENSAJE: VALE`
- [ ] 8.5 Confirma: `git commit -m "WIP F12 lab 1.4: modelo C, bancos de simulación y suma de la 0.16.104, sin validar; depende de HDL sin confirmar en firmware/bladeRF"` **Comprueba:** `git log --oneline -1` **Esperado:** una línea que empieza por un hash y sigue con `WIP F12 lab 1.4`
- [ ] 8.6 Sube la rama: `tests/entrega.sh push` **Esperado:** `PUSH: LISTO` y la orden `git push -u origin wip/f12-lab-1.4`. Ejecuta esa orden. Nota: esta subida incluye también los commits C1–C4, es correcto.
- [ ] 8.7 Vuelve a `main`: `git switch main` **Comprueba:** `openspec/changes/01-entrega-y-pendiente/verificar.sh f12` **Esperado:** `VERIFICAR f12: PASA`

## 9. Subir `main`

- [ ] 9.1 `tests/entrega.sh push` **Esperado:** lista de 5 commits (C1, C2, C2b, C3 y C4), `PUSH: LISTO` y la orden `git push origin main`
- [ ] 9.2 Ejecuta `git push origin main`. **Comprueba:** `openspec/changes/01-entrega-y-pendiente/verificar.sh push` **Esperado:** `VERIFICAR push: PASA`

## 10. Puerta completa sobre `main`

- [ ] 10.1 Ejecuta la integración continua local (15–25 min, no la interrumpas): `make ci 2>&1 | tee build/ci_cambio01.log` **Comprueba:** `grep -c 'FALLO' build/ci_cambio01.log` **Esperado:** `0`. Copia en la bitácora la tabla final (`PASO DESCRIPCIÓN ESTADO TIEMPO`).
- [ ] 10.2 Si 10.1 dio un número distinto de `0`: mira qué paso falló en la tabla. Si es solo `bench` o un test de coste de CPU, repite ese paso una vez con `tests/ci.sh <paso>` (por ejemplo `tests/ci.sh bench`). Si sigue fallando o es otro paso: BLOQUEO con las líneas `| ` que imprimió `make ci`. Si 10.1 dio `0`, marca esta tarea sin hacer nada.

## 11. Cierre del cambio

- [ ] 11.1 **Comprueba:** `openspec/changes/01-entrega-y-pendiente/verificar.sh todo` **Esperado:** última línea `VERIFICAR todo: PASA`
- [ ] 11.2 Marca esta tarea y las tres siguientes de este grupo en `tasks.md` ahora (antes del commit de cierre), y confirma el estado final de la carpeta: `git add openspec` → `tests/entrega.sh verificar` (`ENTREGA: PASA (nivel politica, ...)`) → `tests/entrega.sh mensaje "OpenSpec: cierre del cambio 01, trabajo pendiente integrado y subido"` → `git commit -m "OpenSpec: cierre del cambio 01, trabajo pendiente integrado y subido"`. **Comprueba:** `git status --short | wc -l` **Esperado:** `0`
- [ ] 11.3 Archiva: `OPENSPEC_TELEMETRY=0 openspec archive 01-entrega-y-pendiente --yes` **Comprueba:** `ls openspec/specs` **Esperado:** cuatro carpetas: `carga-fpga-validada`, `entrega-verificada`, `persistencia-sesion`, `puerto-servidor`
- [ ] 11.4 Confirma el archivado: `git add openspec` → `tests/entrega.sh verificar` → `tests/entrega.sh mensaje "OpenSpec: archivado el cambio 01 y publicadas sus cuatro especificaciones"` → `git commit -m "OpenSpec: archivado el cambio 01 y publicadas sus cuatro especificaciones"`.
- [ ] 11.5 Sube: `tests/entrega.sh push` → `git push origin main`. **Comprueba:** `git status -sb | head -1` **Esperado:** `## main...origin/main`
- [ ] 11.6 `[usuario]` Escribe al usuario este resumen y espera: «Cambio 01 cerrado. En main: C1 plan y guardián, C2 FPGA validada, C3 puerto y N5, C4 make y documentación. F12 está en la rama wip/f12-lab-1.4. El cambio TPMS del modulador ISM está apartado en build/pendiente/ism_tpms.patch porque rompía test_ism y el modulador ISM puede emitirse por aire: ¿lo descarto, lo dejo solo para tests o lo retomamos como cambio propio?». Añade la tabla de `make ci`.
