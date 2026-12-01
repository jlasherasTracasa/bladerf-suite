# Design

## Context

Cómo es hoy la web (comprobado el 2026-12-01):

- Módulos ES sin paso de compilación. `web/js/main.js` importa cada módulo y `boot()` llama a su `init*()`. Estado compartido en `S` y eventos en `bus` (`web/js/util.js`). Ayudas de DOM: `$`, `$$` y `h(tag, attrs, ...hijos)`.
- La ayuda es `<dialog id="help-dlg">` en `web/index.html`; se abre con `?` o con `#btn-help`. `main.js` ya atrapa el foco con Tab dentro de cualquier `dialog[open]`.
- La paleta (`web/js/palette.js`) construye sus órdenes en `actions()` con `add(etiqueta, pista, función, palabras)`.
- Las pestañas cambian con `location.hash = '<id>'`; cada pestaña tiene el id `tab-<id>` (`tab-protocolos`, `tab-decoders`…).
- Las preferencias se guardan con `localStorage` dentro de `try/catch` (no hay ayudante común).
- El servidor no sirve `docs/`: la web no puede enlazar la guía.
- Sin placa, `src/main.c` imprime «No se pudo abrir el bladeRF…» y sale con código 1.
- Las pruebas web (`tests/web_e2e.mjs`) comprueban foco, teclado y tamaño de los controles: un diálogo modal que se abriera solo las rompería.

## Goals / Non-Goals

**Goals:**
- Que una persona sin experiencia sepa qué es cada cosa y por dónde empezar sin salir de la aplicación.
- Que la aplicación se pueda conocer sin placa con una sola orden.
- No romper ninguna comprobación existente de accesibilidad.

**Non-Goals:**
- Validar con una persona real (lo hace el usuario; W11 lo exige y queda anotado).
- Traducir la interfaz (W17).
- Que el servidor arranque solo en modo demostración cuando no hay placa: sería un cambio de comportamiento silencioso; se prefiere una orden explícita.
- Enlazar la guía desde la web (habría que servir `docs/`).

## Decisions

### 1. Glosario: datos en el propio módulo y `<dialog>` nativo

`web/js/glossary.js` exporta `TERMS` (lista de `{id, term, def, guide}`), `openGlossary(id)` e `initGlossary()`. El diálogo es `<dialog id="gloss-dlg">` con un campo `#gloss-q` (**`type="text"`**, no `search`: con `search` la tecla Escape borra el campo en vez de cerrar el diálogo) y una lista `<dl id="gloss-list">` donde cada término es un `<dt id="gl-<id>">` seguido de su `<dd>`.

- Cada `<dd>` termina con `Guía de uso, §N <título>.` (texto, no enlace).
- `openGlossary(id)` vacía el buscador, pinta todo, abre el diálogo si no lo está y, con `id`, pone la clase `sel` al `<dt>` y lo deja a la vista.
- Sin coincidencias: un `<dd class="muted">` con `Ningún término coincide con la búsqueda.`.
- `initGlossary()` conecta el buscador, el botón `#btn-gloss` de la ayuda (cierra la ayuda y abre el glosario) y un único escuchador de `click` en `document` para cualquier `[data-term]`.

Ids obligatorios (los usan las pruebas): `dbfs`, `squelch`, `cfar`. Mínimo 12 términos; la referencia trae 14.

### 2. Recorrido: tarjeta no modal

`web/js/tour.js` exporta `STEPS`, `startTour()`, `endTour()` e `initTour()`. La tarjeta es `<div class="tour" id="tour" role="dialog" hidden>` fija abajo a la derecha, con `#tour-n` («Paso N de 6»), `#tour-t` (título), `#tour-b` (texto) y los botones `#tour-skip` («Salir»), `#tour-prev` («Anterior») y `#tour-next` («Siguiente» o «Terminar» en el último).

Por qué no es `<dialog>` modal: señala controles reales y hay que poder verlos y usarlos.

Los 6 pasos (`sel` = control resaltado con el atributo `data-tour-on`; `tab` = pestaña que se muestra antes):

| Paso | `sel` | `tab` | Título |
|---|---|---|---|
| 1 | `#st-dev` | — | De dónde viene la señal |
| 2 | `#spec-wrap` | — | Espectro y cascada |
| 3 | `#btn-listen` | `receptor` | Escuchar |
| 4 | `#tab-protocolos` | `protocolos` | Perfiles por banda |
| 5 | `#tab-decoders` | `decoders` | Decodificadores |
| 6 | `#btn-help` | `receptor` | Ayuda siempre a mano |

Reglas:
- Solo un elemento tiene `data-tour-on` a la vez.
- «Anterior» está desactivado en el paso 1.
- `endTour()` (botón «Salir», «Terminar» o tecla Escape con el foco en la tarjeta) oculta la tarjeta, quita `data-tour-on`, guarda `localStorage['tour-done'] = '1'`, quita la clase `hint` de `#btn-help` y le devuelve el foco.
- `startTour()` cierra la ayuda si está abierta y pone el foco en `#tour-next`.
- `initTour()`: si `tour-done` no es `'1'`, añade la clase `hint` a `#btn-help`; si la dirección es `#tour`, cambia el hash a `receptor` y arranca el recorrido.
- **El recorrido no se abre nunca solo** en una visita normal.

### 3. Marcado y estilos

En `web/index.html`:
- Dentro de `#help-dlg`, justo antes de su `<form method="dialog">`: un `<h3 class="sub">¿Primera vez?</h3>` y una fila con `<button class="btn" id="btn-tour" type="button">Recorrido guiado</button>` y `<button class="btn" id="btn-gloss" type="button">Glosario</button>`.
- Entre el cierre de `#help-dlg` y `<dialog id="palette"`: el `<dialog id="gloss-dlg">` y el `<div id="tour">`.
- `data-term="dbfs"` en `#sm-txt` y `data-term="squelch"` en `#fl-sql`.

En `web/css/app.css`, al final: clases `.gloss`, `.tour`, `.tour[hidden]`, `[data-tour-on]`, `[data-term]` y `.icon-btn.hint::after` (punto de 8 px con `var(--warn)`). Solo variables de color existentes; ningún color suelto salvo las sombras.

### 4. Enganches

- `web/js/main.js`: dos `import` y la llamada `initGlossary(); initTour();` justo después de la línea que conecta `#btn-help`.
- `web/js/palette.js`: dos `import` y dos órdenes tras «Atajos de teclado»: `Recorrido guiado` y `Glosario de términos`.

### 5. Estados vacíos

| Fichero | Texto actual | Texto nuevo |
|---|---|---|
| `web/js/tables.js` | `Estado vacío.` | `Este decodificador todavía no ha publicado datos. Si sigue así, comprueba que su frecuencia cae dentro de la banda y que hay señal.` |
| `web/js/protocols.js` | `Catálogo vacío.` | `El servidor no ha enviado el catálogo de protocolos. Comprueba la conexión (arriba a la izquierda) y recarga la página.` |

### 6. `make demo`

Objetivo nuevo en el `Makefile`, antes del objetivo `fpga`:

```make
demo: $(BIN)
	@mkdir -p $(BUILD)/demo
	$(BIN) --gen rds --gen-freq 100400000 --gen-center 100000000 --gen-rate 2400000 --out $(BUILD)/demo/fm
	$(BIN) --web web --replay $(BUILD)/demo/fm.sigmf-meta --no-fpga-lab --config none --state none --decode rds@100400000 $(DEMO_ARGS)
```

- La fuente es un fichero: no abre la placa ni carga ninguna FPGA (`--no-fpga-lab` lo deja además escrito).
- `--config none --state none`: no lee ni pisa la configuración ni la sesión del usuario.
- `DEMO_ARGS` permite pruebas: `make demo DEMO_ARGS="--duration 6 --print --port 8990"`.
- `demo` se añade a `.PHONY` y a `make help`.
- `src/main.c`: al mensaje de «No se pudo abrir el bladeRF» se le añade la línea `Para conocer la interfaz sin placa: make demo`.

### 7. Pruebas de aceptación (ya escritas y probadas)

`anexos/suite_primeruso.mjs.txt` se inserta en `tests/web_e2e.mjs` antes de la línea `suites.persistencia = async (ctx) => {`. Son 22 comprobaciones; con `--only primeruso` el total es `31/31` (añade las 6 de `arranque` y las 3 de `errores`).

### 8. Código de referencia

`anexos/glossary.js` y `anexos/tour.js` son los dos ficheros nuevos completos. `anexos/referencia.patch` cubre el resto (`Makefile`, `web/index.html`, `web/css/app.css`, `web/js/main.js`, `web/js/palette.js`, `web/js/tables.js`, `web/js/protocols.js`, `src/main.c`) y `anexos/docs.patch` la documentación. Todo probado: batería `primeruso` completa en verde y `make demo` decodificando RDS.

A diferencia del cambio 02, aquí los dos ficheros nuevos **se copian** del anexo (tareas 2.1 y 3.1): son datos y texto de interfaz ya revisados, y reescribirlos no aporta nada. Las ediciones de ficheros existentes sí se hacen a mano, con el parche como último recurso.

## Risks / Trade-offs

- **Un botón más en la ayuda cambia el orden del foco** → las comprobaciones existentes solo exigen que el foco quede dentro del diálogo y vuelva a «?» al cerrar; la tarea 5.2 ejecuta la batería web entera.
- **`localStorage` no disponible** (modo privado estricto) → no se muestra el punto de aviso y el recorrido sigue disponible; nada falla.
- **Un paso apunta a un control que no existe** (por ejemplo, pestañas renombradas) → el paso se muestra sin resaltar; la batería lo detectaría en el paso 4.
- **`make demo` deja el servidor en primer plano** → se para con Ctrl+C; las pruebas usan `--duration`.
