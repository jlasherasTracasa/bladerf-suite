# carga-fpga-validada Specification

## Purpose

Garantiza que el servidor y los objetivos de `make` solo cargan en la RAM de la FPGA una imagen «lab» que ha sido validada en la placa, identificada por nombre y SHA-256, y que la flash nunca se escribe.

## Requirements

### Requirement: Solo la imagen validada

La imagen lab que se carga por defecto SHALL ser exactamente la que nombra `firmware/lab_validada.txt` (formato `<nombre.rbf> <sha256>`), y solo si el SHA-256 del fichero coincide. Una imagen de versión más alta presente en `firmware/out/` MUST NOT cargarse por defecto. La carga SHALL ser siempre en RAM; la flash MUST NOT escribirse.

#### Scenario: Hay una imagen más nueva sin validar
- **WHEN** `firmware/out/` contiene la 0.16.103 (validada) y la 0.16.104 (sin validar)
- **THEN** la imagen elegida es la 0.16.103

#### Scenario: La suma no coincide
- **WHEN** el fichero de la imagen validada tiene un SHA-256 distinto del escrito en `firmware/lab_validada.txt`
- **THEN** no se carga ninguna imagen lab y el servidor sigue con la imagen que haya en la placa

#### Scenario: Cubierto por test
- **WHEN** se ejecuta `make BUILD=build/local test T=fpga_load`
- **THEN** la salida contiene `tests/test_fpga_load.c:` y `0 fallos`

### Requirement: Fichero de validación coherente

`firmware/lab_validada.txt` SHALL nombrar una imagen cuyo fichero `.sha256` versionado en `firmware/out/` contiene la misma suma.

#### Scenario: Sumas iguales
- **WHEN** se ejecuta `grep -v '^#' firmware/lab_validada.txt | awk 'NF{print $2}'` y `awk '{print $1}' firmware/out/hosted-xA9-lab-0.16.103.rbf.sha256`
- **THEN** las dos órdenes imprimen la misma cadena de 64 caracteres hexadecimales
