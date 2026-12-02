# Proposal

## Why

El repositorio tiene 48 ficheros con cambios sin confirmar en `main` (unas 3 600 líneas): la carga de la imagen FPGA validada, el puerto aleatorio, la persistencia N5, los objetivos `make run`/`fpga` y trabajo a medias de la FPGA lab 1.4. `docs/PLAN_CONTINUACION.md` los da por hechos, pero no están ni confirmados ni subidos, y mezclados con ellos hay un cambio que rompe un test. Mientras eso no se cierre no se puede construir nada encima con seguridad.

Estado medido el 2026-12-01 sobre el árbol de trabajo: `make check` da 49 tests correctos y 1 fallido (`test_ism`), y el fallo viene solo de los 4 ficheros del cambio TPMS sin terminar.

## What Changes

- Se añade el guardián `tests/entrega.sh`, que verifica **lo preparado con `git add`** (exporta el índice a `build/entrega/arbol`, compila y prueba esa copia), valida el mensaje del commit y comprueba el push. No hace ni el commit ni el push: imprime la orden exacta.
- Se confirma en `main`, en cuatro commits verificados uno a uno, el trabajo pendiente que sí está terminado:
  1. plan OpenSpec y guardián;
  2. carga de la imagen FPGA lab **validada** únicamente;
  3. puerto aleatorio por defecto y persistencia N5;
  4. objetivos de `make` y documentación al día.
- El trabajo de la FPGA lab 1.4 (F12), que depende de HDL sin confirmar y no tiene parche `0005`, va a la rama `wip/f12-lab-1.4`, no a `main`.
- El cambio de los codificadores TPMS del modulador ISM se **aparta** en `build/pendiente/ism_tpms.patch` (fuera de git) y se restauran sus 4 ficheros: rompe `test_ism` y contradice la política escrita del modulador.
- Todo se sube a GitHub (`origin`) y se pasa `make ci`.

## Capabilities

### New Capabilities
- `entrega-verificada`: cómo se comprueba, se confirma y se sube un cambio (guardián, reglas del mensaje, reglas del push).
- `puerto-servidor`: en qué puerto escucha el servidor y cómo lo comunica.
- `persistencia-sesion`: qué recuerda el servidor entre arranques (sesión, marcadores, registro de eventos).
- `carga-fpga-validada`: qué imagen de FPGA carga el servidor y con qué comprobaciones.

### Modified Capabilities

Ninguna (es el primer cambio con OpenSpec: todavía no hay especificaciones en `openspec/specs/`).

## Impact

- Ficheros nuevos de herramientas: `tests/entrega.sh`, `openspec/**`, entradas en `.gitignore`.
- Código que pasa a `main` (ya escrito, no se edita en este cambio): `src/main.c`, `src/net/server.{c,h}`, `src/sdr/{fpga_lab.c,fpga_lab.h,source.c}`, `src/util/{session,bookmarks,evlog,persist}.{c,h}`, `web/**`, `tests/**`, `Makefile`.
- Documentación: `README.md`, `AGENTS.md`, `docs/uso/GUIA.md`, `docs/PLAN_CONTINUACION.md`, `docs/arquitectura/WEBSOCKET.md`, `PLAN.md`.
- Remoto: 4 commits nuevos en `origin/main` (más los de cierre) y una rama nueva `origin/wip/f12-lab-1.4`.
- No se toca la placa, no se carga ninguna FPGA y no se transmite.
