# Proposal

## Why

Una grabación IQ no tiene hoy ningún límite: el motor llama a `recorder_start(..., max_bytes = 0, ...)` (`src/engine.c`). A 61,44 Msps son 245 MB por segundo; una grabación olvidada llena el disco en minutos y deja sin sitio al registro de eventos, a la sesión y al resto del sistema. Es la parte de la tarea N6 de `PLAN.md` («límite de disco») que se puede hacer sin placa y sin rediseñar la fuente.

## What Changes

- Dos opciones nuevas del servidor:
  - `--rec-max-mb N`: tope de la carpeta de grabaciones en MB (0 = sin tope; valor por defecto 0).
  - `--rec-min-free-mb N`: espacio libre que debe quedar en el disco en MB (por defecto 1024; 0 = sin reserva).
- Al empezar una grabación el motor calcula un **presupuesto** en bytes (el menor de los dos márgenes) y se lo pasa al grabador como `max_bytes`, mecanismo que ya existe. Al agotarlo, la grabación **se para sola**, se cierra bien (con su `.sigmf-meta`) y el servidor envía un `error` que lo explica.
- Si no queda presupuesto, la grabación **no empieza** y se explica por qué.
- **Nunca se borra ninguna grabación** de forma automática.
- El mensaje `recording` lleva un campo nuevo `limit` (bytes; 0 = sin tope) y la web lo muestra junto al tamaño.
- Test unitario nuevo `tests/test_recorder.c` (el grabador no tenía ninguno) y batería web nueva `limitegrab`.

No hay cambios incompatibles: sin opciones nuevas, el único efecto es la reserva de 1024 MB libres.

## Capabilities

### New Capabilities
- `limite-disco-grabaciones`: presupuesto de disco de las grabaciones IQ, parada automática, avisos y opciones que lo configuran.

### Modified Capabilities

Ninguna.

## Impact

- C: `src/util/recorder.{h,c}` (3 funciones nuevas, 1 campo), `src/engine.{h,c}` (1 función nueva, presupuesto al empezar, aviso al parar), `src/main.c` (2 opciones).
- Web: `web/js/hardware.js` (una línea).
- Pruebas: `tests/test_recorder.c` (nuevo), `tests/web_e2e.mjs` (batería `limitegrab`), `tests/web_mock.js` (campo `limit`).
- Documentación: `docs/arquitectura/WEBSOCKET.md`, `docs/uso/GUIA.md` §10, `PLAN.md`.
- Protocolo WebSocket: campo añadido `limit` en `recording` (los clientes antiguos lo ignoran).
- Sin dependencias nuevas. Solo POSIX (`statvfs`, `opendir`).
