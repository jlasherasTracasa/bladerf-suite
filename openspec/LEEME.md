# Plan de trabajo con OpenSpec — léelo entero antes de la primera tarea

Este plan está escrito para que lo ejecute **cualquier agente de programación**,
también uno pequeño, sin el contexto de sesiones anteriores. No hay que decidir
nada: cada tarea dice qué fichero tocar, qué orden ejecutar y qué salida
demuestra que está bien. Si algo no coincide con lo escrito, **para y apúntalo**
(apartado 7); no improvises.

Manda `AGENTS.md` sobre este fichero, y este fichero sobre tu intuición.

---

## 1. Los cambios y su orden

Se hacen **en este orden y de uno en uno**. No se empieza un cambio hasta que el
anterior está cerrado (todas sus tareas marcadas y `verificar.sh todo` en PASA).

| Orden | Cambio (carpeta en `openspec/changes/`) | Qué consigue | Tiempo orientativo |
|---|---|---|---|
| 1 | `01-entrega-y-pendiente` | Lleva a `main`, verificado y en commits limpios, el trabajo que estaba sin confirmar; deja el guardián `tests/entrega.sh`; sube todo a GitHub | 1 h |
| 2 | `02-limite-disco-grabaciones` | Las grabaciones IQ dejan de poder llenar el disco: tope de carpeta y reserva de espacio libre | 1–2 h |
| 3 | `03-primer-uso` | Glosario, recorrido guiado de 6 pasos, textos de estado vacío que dicen qué hacer y `make demo` (sin placa) | 1–2 h |

Cada carpeta tiene:

- `proposal.md` — por qué y qué cambia.
- `design.md` — las decisiones ya tomadas, con nombres de fichero, función y campo.
- `specs/<capacidad>/spec.md` — el comportamiento exigido, con escenarios comprobables.
- `tasks.md` — **la lista que ejecutas**, en orden.
- `verificar.sh` — comprueba el resultado de cada grupo de tareas y dice `PASA` o `FALLA`.
- `anexos/` — código de referencia ya probado (tests de aceptación, ficheros nuevos y un parche).
- `BITACORA.md` — lo creas tú; ahí apuntas lo que hagas y lo que falle.

## 2. Cómo se empieza

En la raíz del repositorio:

```
export OPENSPEC_TELEMETRY=0
openspec list                      # deben salir los tres cambios
openspec validate --all --strict   # debe terminar sin errores
```

Luego ejecuta la habilidad `openspec-apply-change` con el nombre del cambio
(por ejemplo `01-entrega-y-pendiente`). Si tu herramienta no tiene habilidades,
abre `openspec/changes/<cambio>/tasks.md` y sigue la lista a mano: es lo mismo.

Antes de la primera tarea de cada cambio lee, enteros: `proposal.md`,
`design.md` y `tasks.md` de ese cambio.

## 3. Cómo se hace UNA tarea

1. Lee la tarea entera. Lee los ficheros que cita (o la zona citada).
2. Haz exactamente lo que dice. No toques ficheros que no cite.
3. Ejecuta su línea **Comprueba**. Compara con la salida **Esperado**.
4. Si coincide: cambia `- [ ]` por `- [x]` en `tasks.md` y apunta una línea en
   `BITACORA.md` (`<número de tarea> hecho: <dato medido>`).
5. Si no coincide: apartado 7.

Nunca marques una tarea sin haber visto la salida esperada. Nunca saltes tareas.

Las tareas marcadas **`[usuario]`** no las haces tú: escribe al usuario lo que
pide la tarea y espera su respuesta.

## 4. Cómo se compila y se prueba

Siempre con directorio propio (`BUILD=build/local`). No borres otros directorios
de `build/`.

| Orden | Qué hace | Dura | Salida que indica éxito |
|---|---|---|---|
| `make BUILD=build/local` | Compila el servidor | 1 min | termina sin `error` ni `warning` |
| `make BUILD=build/local test T=recorder` | Compila y ejecuta **un** test (`tests/test_recorder.c`) | segundos | `Resumen: 1 correctos, 0 fallidos` |
| `make BUILD=build/local check` | Todo con `-Werror` y todos los tests C | 3 min | `Resumen: N correctos, 0 fallidos` |
| `BIN=$PWD/build/local/bladerf-lab node tests/web_e2e.mjs --only <suite>` | Una batería de la web en Chromium | 1 min | `N/N comprobaciones correctas` |
| `make BUILD=build/local webtest` | Todas las baterías de la web | 6 min | `N/N comprobaciones correctas` y ningún `PROCESO CAÍDO` |
| `make ci` | Todas las puertas (CUDA, sin CUDA, sanitizadores, web, fuzz, TSan, grabaciones reales, coste, enlaces) | 15–25 min | resumen final todo en verde |

Notas que ahorran tiempo:

- No lances dos baterías web a la vez: usan puertos fijos (8801–8816 y 9661).
- Los tests de **coste de CPU** (`test_dvbt_rx`, `test_wifi`, `test_nr`) fallan a
  veces si la máquina está ocupada. Si falla solo uno de esos, repítelo una vez
  (`make BUILD=build/local test T=wifi`) antes de darlo por roto.
- El servidor se arranca **siempre** con un fichero: `--replay <algo>.sigmf-meta`.
  Sin `--replay` intenta abrir la placa y cargarle la FPGA: prohibido.

## 5. Cómo se hace UN commit (siempre estos 6 pasos)

El guardián `tests/entrega.sh` comprueba **lo preparado con `git add`** (no el
árbol de trabajo): lo exporta a `build/entrega/arbol`, lo compila y lo prueba.
Así un commit nunca depende de ficheros que se quedaron fuera.

```
1. git add <las rutas exactas que dice la tarea>
2. git diff --cached --name-only            # debe listar SOLO esas rutas
3. tests/entrega.sh verificar               # última línea: ENTREGA: PASA ...
4. tests/entrega.sh mensaje "<el mensaje que dice la tarea>"   # MENSAJE: VALE
5. git commit -m "<el mismo mensaje>"       # la orden exacta la imprime el paso 4
6. git log --oneline -1                     # debe mostrar ese mensaje
```

Reglas del commit:

- Mensaje en español, una sola línea, sin punto final, sin comillas dobles.
- **Sin** líneas de coautoría y **sin** nombrar asistentes, modelos ni herramientas de IA.
- Prohibido: `git add -A`, `git add .`, `git commit -a`, `git commit --amend`,
  `git commit --no-verify`.
- Si el paso 3 da `ENTREGA: FALLA`, no hay commit: apartado 7.
- Si en el paso 2 sale una ruta de más: `git restore --staged <esa ruta>`.

## 6. Cómo se hace UN push

```
1. tests/entrega.sh push        # última línea útil: PUSH: LISTO, y debajo la orden exacta
2. git push origin main         # exactamente la orden que imprimió el paso 1
3. git status -sb | head -1     # debe decir: ## main...origin/main   (sin "ahead")
```

- Nunca `--force`. Si el paso 1 dice que `origin` tiene commits que no están
  aquí: **para** y avisa al usuario.
- Solo se sube `main` y ramas `wip/...`.
- Si `git push` pide usuario o contraseña y falla: es cosa del usuario. Apúntalo
  en la bitácora, díselo y sigue con las tareas que no dependan del push.

## 7. Si algo falla

| Qué pasa | Qué haces |
|---|---|
| Una orden **Comprueba** no da lo esperado | Relee la tarea y el apartado de `design.md` que cita. Corrige y repite. Máximo **2 intentos**. |
| Tras 2 intentos sigue fallando y la tarea tiene **Referencia** | Usa la referencia tal cual (la tarea dice la orden exacta) y repite la comprobación. |
| Sigue fallando, o la tarea no tiene referencia | Copia las últimas 20 líneas de la salida en `BITACORA.md` bajo `## BLOQUEO <tarea>`, **no marques la tarea**, **no sigas** y avisa al usuario. |
| `make` falla por `nvcc`/CUDA | Repite con `CUDA=0` y apunta en la bitácora que se compiló sin GPU. |
| `tests/entrega.sh verificar` falla en `webtest` por falta de `node` o de Chromium | Es el entorno: apúntalo como BLOQUEO y avisa. No bajes el nivel. |
| Un fichero no tiene el texto que la tarea dice que hay que cambiar | No adivines. BLOQUEO. |
| Has editado un fichero que no tocaba | `git diff -- <fichero>` para verlo y `git restore <fichero>` para dejarlo como estaba (solo ese fichero, y solo si no tenía cambios de la tarea). |
| No sabes si algo abre la placa o transmite | No lo ejecutes. Pregunta. |

Formato de la bitácora (`openspec/changes/<cambio>/BITACORA.md`):

```
# Bitácora de <cambio>
2.1 hecho: parche con 4 ficheros
4.3 hecho: ENTREGA: PASA (nivel c)
## BLOQUEO 6.2
<últimas 20 líneas de la salida>
```

## 8. Lo que no se hace nunca

- Abrir la placa: nada de `bladeRF-cli` (salvo `bladeRF-cli -p`), `make run`,
  `make fpga`, `make fpga-stock`, ni arrancar `bladerf-lab` sin `--replay`.
- Cargar o grabar FPGA o firmware. Transmitir (`--enable-tx`, `--enable-tx-air`).
- `sudo`, instalar paquetes, parar servicios, `pkill`, `killall`, `kill` con patrón.
- `git push --force`, `git reset --hard`, `git clean`, `git rebase`, `git stash`,
  `git checkout -- <ruta>` (salvo en la única tarea que lo ordena, la 2.2 del cambio 01).
- Añadir bibliotecas de terceros (C o JavaScript), CDNs o fuentes externas.
- Editar `firmware/bladeRF/` o cualquier cosa fuera de este repositorio.
- Leer historiales de otras sesiones de agentes.
- Decir que algo funciona sin haber visto la salida que lo demuestra.

## 9. Cómo se cierra un cambio

Las últimas tareas de cada `tasks.md` lo detallan. En resumen:
`verificar.sh todo` en PASA → commit de `tasks.md` y `BITACORA.md` → push →
`openspec archive <cambio> --yes` → commit de la carpeta `openspec/` → push.

## 10. Lo que queda fuera de estos tres cambios

La visión completa (cómo superar a las demás suites en recepción, emisión y
firmware, con metas medibles y orden) está en `openspec/HOJA_DE_RUTA.md`.

No lo empieces por tu cuenta. Cuando el usuario lo pida, se propone un cambio
nuevo con la habilidad `openspec-propose`, con el mismo nivel de detalle
(decisiones cerradas en `design.md`, tests de aceptación en `anexos/`,
`verificar.sh`). Siguen el orden de `docs/PLAN_CONTINUACION.md` §5:

| Tarea de `PLAN.md` | Por qué no está aquí |
|---|---|
| N6 (resto): disparo de la grabación por decodificador y reproducción desde la web con barra de tiempo | La reproducción exige cambiar de fuente en caliente (hoy la fuente solo se elige al arrancar): necesita diseño propio |
| N2 perfiles `auto:true` | Concurrencia en el host de decodificadores; `test_auto` es sensible a tiempos bajo TSan |
| T4 campaña de capturas reales, T5 comparación de sensibilidad | Necesitan la placa, antenas y al usuario |
| T6 (F12) FPGA lab 1.4 | Quartus, temporización y prueba en placa; el trabajo está en la rama `wip/f12-lab-1.4` |
| D11 protocolos nuevos, W14/W16/W17/W18/W1, D6, D7 | Uno por cambio; D6 y D7 dependen de decisiones del usuario |
| Codificadores TPMS en el modulador ISM | Decisión del usuario: el modulador ISM puede emitirse por aire (ver `design.md` del cambio 01, decisión 4) |
