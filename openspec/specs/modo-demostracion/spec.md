# modo-demostracion Specification

## Purpose

Permite conocer BladeRF Lab sin tener la placa conectada: una orden genera una señal sintética y arranca el servidor sobre ella, sin abrir el hardware.

## Requirements

### Requirement: Objetivo `make demo`

`make demo` SHALL generar una emisora de FM con RDS sintética en `$(BUILD)/demo/` y arrancar el servidor reproduciéndola en bucle con el decodificador RDS activo. El objetivo MUST NOT abrir el bladeRF ni cargar ninguna imagen de FPGA, y MUST NOT leer ni modificar la configuración ni la sesión guardadas del usuario.

#### Scenario: Decodifica la señal de demostración
- **WHEN** se ejecuta `make BUILD=build/local demo DEMO_ARGS="--duration 8 --print --port 8990"`
- **THEN** la salida contiene `Fichero fm.sigmf-data`, al menos una línea con `"proto":"rds"` y el texto `BLADERF`, y la orden termina sola

#### Scenario: Aparece en la ayuda de make
- **WHEN** se ejecuta `make help`
- **THEN** la salida contiene una línea con `make demo`

### Requirement: Pista cuando no hay placa

Cuando el servidor no puede abrir el bladeRF, el mensaje de error SHALL incluir la línea `Para conocer la interfaz sin placa: make demo`.

#### Scenario: Texto en el código
- **WHEN** se ejecuta `grep -c 'Para conocer la interfaz sin placa: make demo' src/main.c`
- **THEN** el resultado es `1`
