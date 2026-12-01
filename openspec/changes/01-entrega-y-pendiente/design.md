# Design

## Context

Punto de partida (2026-12-01), rama `main` en el commit `97c2cfe`, igual que `origin/main`:

- 44 ficheros **preparados** (en el índice) sin confirmar.
- 4 ficheros con cambios **sin preparar**: `src/decoders/ism_protocols.c`, `src/decoders/ism_protocols.h`, `src/tx/mod_ism.c`, `tests/test_ism.c`.
- Ficheros que ha dejado listos quien escribió este plan (sin confirmar): `openspec/**`, `tests/entrega.sh`, `.gitignore`, y retoques en `README.md`, `AGENTS.md`, `docs/uso/GUIA.md`, `docs/PLAN_CONTINUACION.md` y `PLAN.md`.

Este cambio **no escribe código nuevo**: ordena, verifica, confirma y sube. Todas las ediciones de texto ya están hechas en el árbol de trabajo.

## Goals / Non-Goals

**Goals:**
- Que cada commit de `main` compile y pase sus tests por sí solo.
- Que el reparto en commits no exija partir ficheros por trozos (`git add -p`).
- Que nada sin validar llegue a `main`.
- Que cualquier agente pueda repetir el proceso con las mismas órdenes.

**Non-Goals:**
- Terminar F12 (FPGA lab 1.4): solo se guarda en su rama.
- Decidir si el modulador ISM debe generar TPMS: lo decide el usuario.
- Cualquier prueba con la placa.

## Decisions

### 1. Se verifica el índice, no el árbol de trabajo

`tests/entrega.sh verificar` hace `git checkout-index -a --prefix=build/entrega/arbol/` y ejecuta `make BUILD=build/e check` (y `webtest` si toca) **dentro de esa copia**. Motivo: el árbol de trabajo contiene cambios de varias tareas; compilarlo no demuestra que el commit, que solo lleva lo preparado, funcione. Alternativa descartada: `git stash` del resto (frágil y fácil de perder).

El nivel de comprobación lo decide el guion según los ficheros preparados:

| Ficheros preparados | Nivel | Qué ejecuta |
|---|---|---|
| Solo documentación, `openspec/`, `firmware/` | `politica` | reglas (segundos) |
| `src/`, `tests/` o `Makefile` | `c` | reglas + `make check` (3 min) |
| `web/`, `tests/*.mjs`, `tests/*.js`, `src/main.c`, `src/net/` | `web` | lo anterior + `make webtest` (6 min más) |

No se puede pedir un nivel inferior al que tocan los ficheros.

### 2. El guardián no confirma ni sube

`tests/entrega.sh mensaje "…"` y `tests/entrega.sh push` solo comprueban e imprimen la orden. El `git commit` y el `git push` los ejecuta el agente como órdenes propias. Motivo: el usuario tiene configurada una confirmación manual para `git commit` y `git push`; un guion que los ejecutara por dentro se la saltaría.

`mensaje` exige además que el sello de `verificar` (`build/entrega/sello`) corresponda al índice actual (`git write-tree`): si se prepara algo después de verificar, hay que verificar otra vez.

### 3. Reparto en commits (decidido y ya comprobado)

`src/main.c` y `src/net/server.*` mezclan el puerto aleatorio con la persistencia N5 en los mismos trozos, así que van **juntos** en un commit. El `Makefile` nuevo lee `firmware/lab_validada.txt`, así que va **después** del commit de la FPGA.

| Commit | Ficheros | Nivel | Resultado de la simulación del 2026-12-01 |
|---|---|---|---|
| C1 plan y guardián | `.gitignore`, `openspec/`, `tests/entrega.sh` | c | 47 tests, 0 fallos |
| C2 FPGA validada | 5 ficheros (tarea 5.1) | c | 47 tests, 0 fallos |
| C3 puerto + N5 | 28 ficheros (tarea 6.1) | web | 50 tests, 0 fallos |
| C4 make y documentación | 5 ficheros (tarea 7.1) | c | ver `BITACORA` al ejecutarlo |

La simulación se hizo con un índice temporal (`GIT_INDEX_FILE`) y este mismo guion, sin tocar el índice real. El número de tests sube de 47 a 50 en C3 porque ese commit añade `test_evlog`, `test_port` y `test_session`.

### 4. El cambio TPMS del modulador ISM se aparta

Los 4 ficheros sin preparar añaden los codificadores `TPMS-FSK` y `TPMS-OOK` a `MOD_ISM`. No se confirma porque:

1. **Rompe un test**: `tests/test_ism.c:403` (`modulador por defecto: falta TPMS-FSK`). El modulador solo emite OOK y TPMS-FSK necesita FSK.
2. **Contradice la política escrita**: `docs/protocolos/ism.md` («Los TPMS y cualquier mando/llavero/alarma no tienen codificador en el modulador») y la cabecera de `tests/test_ism.c`. `MOD_ISM` tiene `air_ok = true`: lo que genera puede radiarse en 433 MHz.

Se guarda como parche en `build/pendiente/ism_tpms.patch` (carpeta fuera de git, no se pierde nada) y se restauran los 4 ficheros con `git checkout --`. Es la **única** vez en todo el plan que se usa esa orden. Qué hacer con el parche lo decide el usuario.

### 5. F12 va a una rama `wip/`

Los 8 ficheros de F12 (tarea 8.2) dependen de 6 ficheros VHDL modificados y sin confirmar en el repositorio aparte `firmware/bladeRF` (rama `lab`), y no existe `firmware/patches/0005-*`. En `main` quedarían unos bancos de prueba que no corresponden a ningún HDL reproducible. `docs/PLAN_CONTINUACION.md` §0.8: «El trabajo a medias va a una rama `wip/...`, nunca a `main`».

Procedimiento: con los commits C1–C4 ya en `main`, `git switch -c wip/f12-lab-1.4` (los cambios sin confirmar viajan a la rama), commit, push de la rama y `git switch main`. Al volver, esos 8 ficheros quedan como en `main`.

`firmware/build_lab.sh` va entero a la rama (mezcla un comentario con el cambio de versión a 0.16.104).

### 6. Palabras vetadas

En mensajes de commit y en líneas añadidas no pueden aparecer coautorías ni nombres de asistentes o modelos de IA, ni rutas absolutas del HOME. La lista está en `tests/entrega.sh` (variable `VETO`), escrita por trozos para que el propio guion no las contenga.

### 7. Ficheros locales de agentes fuera de git

`openspec init` crea `.agents/` y otra carpeta de habilidades para el asistente. No se versionan (`.gitignore`): se regeneran con `openspec init --tools <herramientas> --language es`. Sí se versiona `openspec/`.

## Risks / Trade-offs

- **C2 confirma código de FPGA sin prueba en placa en este cambio** → Solo se confirma lo que ya se probó en placa el 2026-11-22 según `docs/PLAN_CONTINUACION.md` (T1); aquí se exige `test_fpga_load` en verde. La prueba en placa siguiente la hace el usuario.
- **El commit C3 es grande (28 ficheros)** → Partirlo exige dividir trozos a mano en `src/main.c`; el riesgo de romper la compilación es mayor que el beneficio.
- **`make webtest` usa puertos fijos** → No lanzar dos a la vez (LEEME §4).
- **Un test de coste de CPU falla por carga de la máquina** → El guardián repite una vez cada paso antes de dar FALLA.
- **El push falla por credenciales** → Es del usuario; el resto del cambio no depende de ello salvo las tareas de push.
