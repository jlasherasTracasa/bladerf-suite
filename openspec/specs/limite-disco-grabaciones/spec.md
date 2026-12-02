# limite-disco-grabaciones Specification

## Purpose

Impide que las grabaciones IQ llenen el disco: cada grabación tiene un presupuesto en bytes calculado al empezar, se para sola al agotarlo y el usuario recibe una explicación. Nunca se borra una grabación de forma automática.

## Requirements

### Requirement: Presupuesto de disco al empezar

Al empezar una grabación el servidor SHALL calcular un presupuesto en bytes igual al menor de: (a) lo que falta para que la carpeta de grabaciones llegue a `--rec-max-mb`, y (b) el espacio libre del disco menos `--rec-min-free-mb`. Un valor 0 en una opción desactiva ese margen. Por defecto `--rec-max-mb` es 0 y `--rec-min-free-mb` es 1024.

#### Scenario: Carpeta con tope
- **WHEN** la carpeta contiene 1000 bytes en ficheros regulares visibles y el tope de carpeta es 5000 bytes sin reserva de disco
- **THEN** `recorder_budget` devuelve 4000

#### Scenario: Carpeta llena
- **WHEN** la carpeta contiene 1000 bytes y el tope de carpeta es 1000 bytes
- **THEN** `recorder_budget` devuelve 0

#### Scenario: Sin límites
- **WHEN** el tope de carpeta y la reserva de disco son 0
- **THEN** `recorder_budget` devuelve `UINT64_MAX` y la grabación empieza sin tope

#### Scenario: Qué cuenta como grabación
- **WHEN** la carpeta contiene un fichero regular de 1000 bytes, un fichero oculto de 500 bytes y una subcarpeta con un fichero de 700 bytes
- **THEN** `recorder_dir_bytes` devuelve 1000

#### Scenario: Opciones visibles
- **WHEN** se ejecuta `build/local/bladerf-lab --help`
- **THEN** la salida contiene `--rec-max-mb` y `--rec-min-free-mb`

### Requirement: Parada automática al agotar el presupuesto

Una grabación con presupuesto SHALL pararse sola cuando lo escrito alcanza el presupuesto, cerrando el `.sigmf-data` y escribiendo el `.sigmf-meta`. Lo escrito MUST NOT superar el presupuesto en más de un tramo de escritura (4 MiB). El servidor SHALL enviar un mensaje `error` que contenga `límite de disco` y un `recording` con `"on":false`.

#### Scenario: Se para sola
- **WHEN** el servidor arranca con `--rec-max-mb 2` sobre un fichero de 2,4 Msps y se pulsa Grabar
- **THEN** en menos de 10 s `recording.on` pasa a `false`, la web muestra un aviso con `límite de disco`, y en la carpeta hay exactamente un `.sigmf-data` y un `.sigmf-meta` que suman entre 2 MiB y 7 MiB

#### Scenario: El aviso llega una vez
- **WHEN** el escritor se para por el tope
- **THEN** `recorder_take_limit_hit` devuelve `true` la primera vez que se llama y `false` las siguientes

### Requirement: Sin presupuesto no se graba y no se borra

Si el presupuesto es 0, el servidor MUST NOT empezar la grabación y SHALL enviar un `error` que contenga `No se puede grabar`. El servidor MUST NOT borrar ninguna grabación para hacer sitio.

#### Scenario: Segundo intento con la carpeta llena
- **WHEN** tras pararse sola una grabación por el tope de carpeta se pulsa Grabar otra vez
- **THEN** `recording.on` sigue en `false`, la web muestra un aviso con `No se puede grabar` y la carpeta conserva los mismos dos ficheros

### Requirement: El tope se comunica al cliente

El mensaje `recording` SHALL incluir el campo `limit` con el presupuesto en bytes de la grabación en curso (0 = sin tope), y la interfaz web SHALL mostrarlo junto al tamaño cuando sea mayor que 0.

#### Scenario: Campo y texto
- **WHEN** una grabación está en marcha con `--rec-max-mb 2`
- **THEN** `recording.limit` es mayor que 0 y menor o igual que 2097152, y el texto de `#rec-info` contiene `límite`

#### Scenario: La reserva por defecto no estorba
- **WHEN** se graba sin opciones nuevas en un disco con más de 2 GB libres
- **THEN** la grabación empieza y la batería web `grabacion` sigue pasando sin cambios
