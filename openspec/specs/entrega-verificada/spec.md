# entrega-verificada Specification

## Purpose

Define cómo se comprueba, se confirma y se sube un cambio en este repositorio, de forma que un commit nunca dependa de ficheros que se quedaron fuera y que el historial no lleve coautorías ni nombres de asistentes.

## Requirements

### Requirement: Verificación de lo preparado

El guion `tests/entrega.sh verificar` SHALL comprobar el contenido del índice de git (lo preparado con `git add`), no el árbol de trabajo, exportándolo a `build/entrega/arbol` y compilando y probando esa copia. Su última línea SHALL ser `ENTREGA: PASA ...` con código de salida 0, o `ENTREGA: FALLA (...)` con código de salida 1.

#### Scenario: Cambios sin preparar no influyen
- **WHEN** el árbol de trabajo tiene un fichero roto que no está preparado y lo preparado compila y pasa sus tests
- **THEN** `tests/entrega.sh verificar` termina con `ENTREGA: PASA`

#### Scenario: Nada preparado
- **WHEN** se ejecuta `tests/entrega.sh verificar` sin nada preparado
- **THEN** la salida contiene `no hay nada preparado` y la última línea es `ENTREGA: FALLA`

#### Scenario: Nivel según los ficheros
- **WHEN** lo preparado incluye algún fichero de `web/`
- **THEN** la salida contiene `Nivel: web` y se ejecutan `make check` y `make webtest` sobre la copia

#### Scenario: No se puede bajar el nivel
- **WHEN** lo preparado incluye `src/main.c` y se pide `--nivel politica`
- **THEN** la última línea es `ENTREGA: FALLA`

### Requirement: Reglas de contenido

El guardián SHALL rechazar lo preparado si contiene rutas que no se versionan (`*.rbf`, `*.sigmf-data`, `build/`, `recordings/`, `firmware/bladeRF/`, carpetas locales de agentes), ficheros de más de 1 MB, líneas añadidas con coautorías o nombres de asistentes de IA, líneas añadidas con rutas absolutas del HOME, o marcas de conflicto de fusión.

#### Scenario: Línea con ruta del HOME
- **WHEN** se prepara un fichero con una línea nueva que contiene `/home/` seguido de un nombre de usuario
- **THEN** `tests/entrega.sh verificar --nivel politica` informa `rutas absolutas del HOME` y termina con `ENTREGA: FALLA`

#### Scenario: Imagen de FPGA preparada por error
- **WHEN** se prepara un fichero `.rbf`
- **THEN** el guardián informa `rutas que no se versionan` y termina con `ENTREGA: FALLA`

### Requirement: Mensaje del commit

`tests/entrega.sh mensaje "<texto>"` SHALL aceptar solo mensajes de una línea, de 15 a 300 caracteres, sin coautorías ni nombres de asistentes, y SHALL exigir que `verificar` haya pasado para el índice actual. Si acepta, imprime `MENSAJE: VALE` y la orden `git commit` exacta. El guion MUST NOT ejecutar `git commit`.

#### Scenario: Sin verificar antes
- **WHEN** se prepara un fichero más después de `verificar` y se ejecuta `tests/entrega.sh mensaje "Un mensaje válido de prueba"`
- **THEN** la salida contiene `lo preparado no es lo que se verificó` y `MENSAJE: FALLA`

#### Scenario: Mensaje con coautoría
- **WHEN** el texto contiene `Co-Authored-` + `By`
- **THEN** la salida es `MENSAJE: FALLA`

### Requirement: Push comprobado

`tests/entrega.sh push` SHALL comprobar que la rama es `main` o `wip/...`, que `origin` no tiene commits que falten en local y que todos los commits pendientes cumplen las reglas del mensaje. Si todo es correcto imprime `PUSH: LISTO` y la orden `git push` exacta. El guion MUST NOT ejecutar `git push` y MUST NOT proponer nunca `--force`.

#### Scenario: Nada pendiente
- **WHEN** `main` y `origin/main` apuntan al mismo commit
- **THEN** la salida es `PUSH: NADA QUE SUBIR`

#### Scenario: El remoto va por delante
- **WHEN** `origin/main` tiene un commit que no está en `main`
- **THEN** la salida contiene `PUSH: FALLA` y `no se fuerza nunca`
