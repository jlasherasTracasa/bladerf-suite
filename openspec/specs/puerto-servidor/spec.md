# puerto-servidor Specification

## Purpose

Fija en qué puerto escucha el servidor web de BladeRF Lab y cómo se lo comunica al usuario, para que varias instancias puedan arrancar a la vez sin chocar.

## Requirements

### Requirement: Puerto aleatorio por defecto

Sin la opción `--port`, el servidor SHALL escuchar en un puerto libre asignado por el sistema operativo y SHALL imprimir por la salida estándar la URL completa `http://<host>:<puerto>/`. Con `--port N` SHALL escuchar exactamente en el puerto `N`.

#### Scenario: Dos instancias a la vez
- **WHEN** se arrancan dos servidores sin `--port` sobre ficheros (`--replay`)
- **THEN** los dos arrancan y cada uno imprime una URL con un puerto distinto

#### Scenario: Puerto fijo
- **WHEN** se arranca con `--port 8990 --replay <fichero>`
- **THEN** la URL impresa es `http://127.0.0.1:8990/` y `GET /` en ese puerto responde 200

#### Scenario: Cubierto por test
- **WHEN** se ejecuta `make BUILD=build/local test T=port`
- **THEN** la salida contiene `tests/test_port.c:` y `0 fallos`
