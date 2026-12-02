# persistencia-sesion Specification

## Purpose

Describe lo que el servidor recuerda entre un arranque y el siguiente: la sesión de trabajo, los marcadores de frecuencia y el registro histórico de eventos decodificados, con un límite de disco.

## Requirements

### Requirement: Sesión restaurada

El servidor SHALL guardar en `session.json` el perfil, la configuración de recepción, el canal de audio, la fuente del espectro y los decodificadores añadidos a mano, y SHALL restaurarlos al arrancar salvo que se pase `--no-restore`. Un fichero de sesión corrupto MUST NOT impedir el arranque.

#### Scenario: Cubierto por test
- **WHEN** se ejecuta `make BUILD=build/local test T=session`
- **THEN** la salida contiene `tests/test_session.c:` y `0 fallos`

### Requirement: Registro de eventos con límite de disco

El servidor SHALL escribir los eventos de los decodificadores en un fichero por día (`events_AAAAMMDD.jsonl`) y SHALL mantener el total por debajo de `--events-max-mb` (512 por defecto) borrando los días más antiguos y nunca el día en curso. `GET /api/events` SHALL devolver los eventos paginados con filtros por protocolo, texto e intervalo.

#### Scenario: Cubierto por test
- **WHEN** se ejecuta `make BUILD=build/local test T=evlog`
- **THEN** la salida contiene `tests/test_evlog.c:` y `0 fallos`

### Requirement: Marcadores e histórico en la web

La interfaz web SHALL permitir guardar la frecuencia actual como marcador con nombre, grupo y notas, volver a ella con un clic, y consultar el histórico de eventos con búsqueda.

#### Scenario: Cubierto por la batería web
- **WHEN** se ejecuta `BIN=$PWD/build/local/bladerf-lab node tests/web_e2e.mjs --only persistencia`
- **THEN** la salida termina con `N/N comprobaciones correctas` (los dos números iguales)
