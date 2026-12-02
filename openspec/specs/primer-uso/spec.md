# primer-uso Specification

## Purpose

Hace que una persona sin experiencia en radio pueda entender la interfaz web y dar los primeros pasos sin salir de ella: glosario de términos, recorrido guiado, aviso de primera visita y estados vacíos que dicen qué hacer.

## Requirements

### Requirement: Glosario de términos

La interfaz SHALL ofrecer un glosario con al menos 12 términos, entre ellos dBFS, squelch y CFAR, cada uno con una definición breve y la referencia a un apartado de la guía de uso. El glosario SHALL abrirse desde la ayuda, desde la paleta de órdenes y al pulsar un elemento marcado con `data-term`, y SHALL tener un buscador que filtra los términos.

#### Scenario: Abrir desde la ayuda
- **WHEN** se abre la ayuda y se pulsa el botón «Glosario»
- **THEN** la ayuda se cierra y se abre el diálogo `#gloss-dlg` con al menos 12 elementos `dt`, entre ellos `#gl-dbfs`, `#gl-squelch` y `#gl-cfar`

#### Scenario: Referencia a la guía
- **WHEN** el glosario está abierto sin filtro
- **THEN** el texto de cada `dd` contiene `Guía de uso, §` seguido de un número

#### Scenario: Buscar
- **WHEN** se escribe `squelch` en `#gloss-q`
- **THEN** quedan menos términos que antes y al menos uno; y con `zzzz` aparece el texto `Ningún término`

#### Scenario: Término de la interfaz
- **WHEN** se pulsa el medidor de nivel `#sm-txt`
- **THEN** se abre el glosario y `#gl-dbfs` tiene la clase `sel`

#### Scenario: Cerrar con el teclado
- **WHEN** el glosario está abierto y se pulsa Escape
- **THEN** el diálogo se cierra

### Requirement: Recorrido guiado

La interfaz SHALL ofrecer un recorrido de exactamente 6 pasos en una tarjeta no modal `#tour` que indica «Paso N de 6», muestra un título y un texto distintos por paso y resalta con el atributo `data-tour-on` un único control. El recorrido SHALL poder abrirse desde la ayuda, desde la paleta de órdenes y con `#tour` en la dirección, y MUST NOT abrirse solo en una visita normal.

#### Scenario: No se abre solo
- **WHEN** se carga la página por primera vez
- **THEN** `#tour` está oculto

#### Scenario: Primer paso
- **WHEN** se pulsa «Recorrido guiado» en la ayuda
- **THEN** la ayuda se cierra, `#tour` es visible, `#tour-n` dice `Paso 1 de 6`, solo `#st-dev` tiene el atributo `data-tour-on` y «Anterior» está desactivado

#### Scenario: Cambia de pestaña
- **WHEN** se avanza hasta el paso 4
- **THEN** la dirección termina en `#protocolos` y `#tab-protocolos` está seleccionada y resaltada

#### Scenario: Último paso y final
- **WHEN** se llega al paso 6
- **THEN** el botón de avance dice `Terminar`; y al pulsarlo `#tour` se oculta y ningún elemento conserva `data-tour-on`

#### Scenario: Salir con Escape
- **WHEN** el recorrido está abierto con el foco en la tarjeta y se pulsa Escape
- **THEN** `#tour` se oculta y el foco queda en `#btn-help`

#### Scenario: Dirección con #tour
- **WHEN** se abre la página con `#tour` al final de la dirección
- **THEN** el recorrido se muestra

### Requirement: Aviso de primera visita

En la primera visita el botón de ayuda `#btn-help` SHALL llevar la clase `hint` (un punto de aviso). Al terminar o cerrar el recorrido SHALL quitarse y recordarse en `localStorage` con la clave `tour-done` y el valor `1`.

#### Scenario: Primera y segunda visita
- **WHEN** se carga la página sin `tour-done`, se completa el recorrido y se vuelve a cargar
- **THEN** en la primera carga `#btn-help` tiene la clase `hint` y en la segunda no

### Requirement: Estados vacíos con instrucciones

Los textos que la interfaz muestra cuando no hay datos SHALL decir qué puede hacer el usuario. Los textos `Estado vacío.` y `Catálogo vacío.` MUST NOT aparecer en `web/js/`.

#### Scenario: Textos antiguos retirados
- **WHEN** se ejecuta `grep -rc 'Estado vacío\.\|Catálogo vacío\.' web/js/ | grep -v ':0' | wc -l`
- **THEN** el resultado es `0`

### Requirement: Sin recursos externos y sin regresiones

El glosario y el recorrido MUST NOT cargar bibliotecas, fuentes ni recursos de otro origen, y la batería web completa SHALL seguir pasando.

#### Scenario: Batería propia
- **WHEN** se ejecuta `BIN=$PWD/build/local/bladerf-lab node tests/web_e2e.mjs --only primeruso`
- **THEN** la última línea de resultados es `31/31 comprobaciones correctas`

#### Scenario: Batería completa
- **WHEN** se ejecuta `make BUILD=build/local webtest`
- **THEN** los dos números de `N/N comprobaciones correctas` son iguales y no aparece `PROCESO CAÍDO`
