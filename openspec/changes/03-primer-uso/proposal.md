# Proposal

## Why

La interfaz usa palabras de oficio (dBFS, squelch, CFAR, SigMF…) sin explicarlas, no tiene ninguna guía de primer uso y, sin placa conectada, el servidor termina con un error: quien llega por primera vez no puede ni mirar la aplicación. Es la tarea W11 de `PLAN.md` y la primera de la lista de `docs/PLAN_CONTINUACION.md` §5 (T7.1).

## What Changes

- **Glosario** emergente con 14 términos, buscador y referencia al apartado de la guía de uso. Se abre desde la ayuda («?»), desde la paleta (Ctrl+K) y pulsando un término marcado en la interfaz (`data-term`): el medidor en dBFS y el indicador SQL.
- **Recorrido guiado** de 6 pasos en una tarjeta no modal que resalta el control del que habla y cambia de pestaña cuando hace falta. Se abre desde la ayuda, desde la paleta o con `#tour` en la dirección. **No se abre solo.**
- **Aviso de primera visita**: un punto sobre el botón «?» hasta que se completa o se cierra el recorrido (se recuerda en `localStorage`, clave `tour-done`).
- **Estados vacíos con instrucciones**: los textos «Estado vacío.» y «Catálogo vacío.» pasan a decir qué hacer.
- **Modo demostración**: `make demo` genera una emisora de FM con RDS sintética y la reproduce en bucle, sin placa. El mensaje de error de «no hay placa» lo menciona.
- Batería web nueva `primeruso` (22 comprobaciones).

Nada de esto usa bibliotecas, CDNs ni recursos externos.

## Capabilities

### New Capabilities
- `primer-uso`: glosario, recorrido guiado, aviso de primera visita y textos de estado vacío de la interfaz web.
- `modo-demostracion`: arranque sin placa con una señal sintética mediante `make demo`.

### Modified Capabilities

Ninguna.

## Impact

- Web: ficheros nuevos `web/js/glossary.js` y `web/js/tour.js`; ediciones en `web/index.html`, `web/css/app.css`, `web/js/main.js`, `web/js/palette.js`, `web/js/tables.js`, `web/js/protocols.js`.
- Servidor: una línea de texto en `src/main.c` (pista de `make demo` cuando no hay placa).
- `Makefile`: objetivo `demo` y su línea en `make help`.
- Pruebas: batería `primeruso` en `tests/web_e2e.mjs`.
- Documentación: `docs/uso/GUIA.md` §1 y `PLAN.md`.
- Sin cambios en el protocolo WebSocket.
