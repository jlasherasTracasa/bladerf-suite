#!/usr/bin/env bash
# entrega.sh — Guardián de entregas: comprueba lo que se va a confirmar ANTES del commit y del push.
#
# Por qué existe: el árbol de trabajo suele tener cambios de varias tareas a la vez. Compilar
# el árbol de trabajo no dice nada del commit: lo que se confirma es el ÍNDICE (lo preparado
# con `git add`). Este guion exporta el índice a build/entrega/arbol y compila y prueba ESA
# copia, así un commit nunca depende de ficheros que se han quedado fuera.
#
# No hace commit ni push: solo comprueba e imprime la orden exacta que toca ejecutar después.
#
# Uso:
#   tests/entrega.sh verificar [--nivel auto|politica|c|web|completo]
#       Comprueba lo preparado. Última línea: "ENTREGA: PASA ..." o "ENTREGA: FALLA (...)".
#         politica  solo las reglas (segundos)
#         c         reglas + `make check` sobre la copia del índice
#         web       c + `make webtest`
#         completo  web + `make CUDA=0 check` + `make SAN=1 test`
#         auto      (por defecto) elige según los ficheros preparados
#   tests/entrega.sh mensaje "Texto del commit"
#       Comprueba el mensaje y que `verificar` pasó para este mismo índice. Si todo está bien
#       imprime "MENSAJE: VALE" y la orden `git commit` exacta.
#   tests/entrega.sh push
#       Comprueba rama, commits pendientes y que no haga falta forzar. Si todo está bien
#       imprime "PUSH: LISTO" y la orden `git push` exacta.
#
# Códigos de salida: 0 pasa, 1 falla, 2 uso incorrecto.

set -u
cd "$(git rev-parse --show-toplevel)" || exit 2

OUT=build/entrega
LOG="$OUT/entrega.log"
SELLO="$OUT/sello"
mkdir -p "$OUT"

# Nombres que no pueden aparecer en commits ni en líneas añadidas (asistentes y coautorías).
# Se construye por trozos para que este fichero no contenga las palabras enteras.
VETO="co-authored-by|generated with|cl""aude|anth""ropic|anti""gravity|cop""ilot|chat""gpt|gem""ini|bon""sai"
# Ficheros que nunca se versionan.
RUTAS_VETADAS='\.rbf$|\.sigmf-data$|\.cs16$|\.cs8$|\.cu8$|^build/|^recordings/|^firmware/bladeRF/|^\.cl'"aude/"'|^\.agents/|(^|/)\.env$|api-key'
TAM_MAX=1048576

fallos=0
falla() { echo "  FALLA: $*"; fallos=$((fallos + 1)); }
vale() { echo "  vale:  $*"; }

# ------------------------------------------------------------------ política
politica() {
    echo "== Reglas sobre lo preparado =="
    local lista
    lista=$(git diff --cached --name-only --diff-filter=ACMR)
    if [ -z "$lista" ] && [ -z "$(git diff --cached --name-only)" ]; then
        falla "no hay nada preparado (usa: git add <rutas exactas>)"
        return
    fi
    vale "$(git diff --cached --name-only | wc -l) ficheros preparados"

    local malas
    malas=$(echo "$lista" | grep -E "$RUTAS_VETADAS" || true)
    if [ -n "$malas" ]; then falla "rutas que no se versionan: $(echo $malas)"; else vale "ninguna ruta prohibida"; fi

    local grandes=""
    while IFS= read -r f; do
        [ -z "$f" ] && continue
        local t
        t=$(git cat-file -s ":$f" 2>/dev/null || echo 0)
        [ "$t" -gt "$TAM_MAX" ] && grandes="$grandes $f($t)"
    done <<EOF
$lista
EOF
    if [ -n "$grandes" ]; then falla "ficheros de más de 1 MB:$grandes"; else vale "ningún fichero de más de 1 MB"; fi

    # Solo líneas añadidas; este guion se excluye porque contiene las listas de palabras.
    local anadidas
    anadidas=$(git diff --cached -U0 --no-color -- . ':(exclude)tests/entrega.sh' | grep -E '^\+' | grep -vE '^\+\+\+ ' || true)
    local hit
    hit=$(echo "$anadidas" | grep -inE "$VETO" | head -5 || true)
    if [ -n "$hit" ]; then falla "líneas añadidas que nombran asistentes o coautorías:"; echo "$hit" | sed 's/^/      /'; else vale "sin menciones a asistentes ni coautorías"; fi
    hit=$(echo "$anadidas" | grep -nE '/home/[a-z_][a-z0-9_-]*|/tmp/cl''aude' | head -5 || true)
    if [ -n "$hit" ]; then falla "líneas añadidas con rutas absolutas del HOME:"; echo "$hit" | sed 's/^/      /'; else vale "sin rutas absolutas del HOME"; fi
    hit=$(echo "$anadidas" | grep -nE '^\+(<<<<<<<|=======$|>>>>>>>)' | head -3 || true)
    if [ -n "$hit" ]; then falla "marcas de conflicto de fusión"; else vale "sin marcas de conflicto"; fi

    # Guiones de shell preparados: al menos deben analizarse sin error.
    while IFS= read -r f; do
        case "$f" in
        *.sh)
            if git show ":$f" | bash -n 2>/dev/null; then vale "sintaxis de $f"; else falla "sintaxis de shell en $f"; fi
            ;;
        esac
    done <<EOF
$lista
EOF
}

# Nivel que exigen los ficheros preparados.
nivel_auto() {
    local l
    l=$(git diff --cached --name-only)
    if echo "$l" | grep -qE '^(web/|tests/.*\.(mjs|js)$|src/main\.c$|src/net/)'; then
        echo web
    elif echo "$l" | grep -qE '^(src/|tests/|Makefile$)'; then
        echo c
    else
        echo politica
    fi
}

# Ejecuta una orden dentro de la copia del índice, con registro. $1 = nombre del paso.
paso() {
    local nombre="$1"
    shift
    echo "== $nombre: $* =="
    local reg="$OUT/$nombre.log"
    if (cd "$OUT/arbol" && "$@") >"$reg" 2>&1; then
        vale "$nombre ($(grep -E '^Resumen:' "$reg" | tail -1))"
        return 0
    fi
    # Los tests de coste de CPU fallan a veces con la máquina cargada: un segundo intento.
    echo "  primer intento fallido; se repite una vez (registro en $reg)"
    if (cd "$OUT/arbol" && "$@") >"$reg" 2>&1; then
        vale "$nombre al segundo intento ($(grep -E '^Resumen:' "$reg" | tail -1))"
        return 0
    fi
    falla "$nombre. Últimas líneas de $reg:"
    tail -25 "$reg" | sed 's/^/      /'
    return 1
}

exportar() {
    echo "== Copia del índice en $OUT/arbol =="
    # Ruta fija dentro de build/: es lo único que se borra.
    rm -rf "$OUT/arbol"
    mkdir -p "$OUT/arbol"
    git checkout-index -a --prefix="$OUT/arbol/" || { falla "no se pudo exportar el índice"; return 1; }
    # Datos de prueba que no están en git (se regeneran con tests/data/real/mkfixtures.py o los
    # crea otra batería): se enlazan desde el árbol de trabajo para que la copia pruebe lo mismo
    # que el repositorio. Sin ellos, las baterías web que reproducen grabaciones reales no arrancan.
    local raiz="$PWD" f n=0
    for f in tests/data/real/*.sigmf-data; do
        [ -e "$f" ] || continue
        ln -sf "$raiz/$f" "$OUT/arbol/$f"
        n=$((n + 1))
    done
    if [ -d build/tv2/data ]; then
        mkdir -p "$OUT/arbol/build/tv2"
        ln -sfn "$raiz/build/tv2/data" "$OUT/arbol/build/tv2/data"
    fi
    vale "índice exportado ($(git write-tree)); $n grabaciones reales enlazadas"
    if [ "$n" -eq 0 ]; then
        echo "  aviso: no hay tests/data/real/*.sigmf-data; genera las grabaciones con: python3 -I tests/data/real/mkfixtures.py"
    fi
}

cmd_verificar() {
    local nivel=auto
    while [ $# -gt 0 ]; do
        case "$1" in
        --nivel) nivel="${2:-}"; shift 2 ;;
        *) echo "uso: tests/entrega.sh verificar [--nivel auto|politica|c|web|completo]"; exit 2 ;;
        esac
    done
    rm -f "$SELLO"
    politica
    local pedido
    pedido=$(nivel_auto)
    [ "$nivel" = auto ] && nivel="$pedido"
    case "$nivel" in politica | c | web | completo) ;; *) echo "nivel desconocido: $nivel"; exit 2 ;; esac
    # No se deja bajar el nivel por debajo de lo que piden los ficheros.
    if [ "$nivel" = politica ] && [ "$pedido" != politica ]; then
        falla "estos ficheros exigen el nivel '$pedido'; no vale --nivel politica"
    fi
    if [ "$nivel" = c ] && [ "$pedido" = web ]; then
        falla "estos ficheros exigen el nivel 'web'; no vale --nivel c"
    fi
    echo "Nivel: $nivel"
    if [ "$fallos" -eq 0 ] && [ "$nivel" != politica ]; then
        exportar &&
            paso check make BUILD=build/e check &&
            { [ "$nivel" = c ] || paso webtest make BUILD=build/e webtest; } &&
            { [ "$nivel" != completo ] || paso check-sin-gpu make BUILD=build/e0 CUDA=0 check; } &&
            { [ "$nivel" != completo ] || paso sanitizadores make BUILD=build/es SAN=1 test; }
    fi
    if [ "$fallos" -eq 0 ]; then
        echo "$(git write-tree) $nivel" >"$SELLO"
        echo "ENTREGA: PASA (nivel $nivel, árbol $(git write-tree))"
        exit 0
    fi
    echo "ENTREGA: FALLA ($fallos comprobaciones)"
    exit 1
}

# Comprueba un mensaje de commit. Devuelve 0 si es válido.
mensaje_valido() {
    local m="$1"
    [ "$(printf '%s' "$m" | wc -l)" -eq 0 ] || { echo "  FALLA: el mensaje debe ser una sola línea"; return 1; }
    local n=${#m}
    { [ "$n" -ge 15 ] && [ "$n" -le 300 ]; } || { echo "  FALLA: el mensaje debe tener entre 15 y 300 caracteres (tiene $n)"; return 1; }
    if printf '%s' "$m" | grep -qiE "$VETO"; then echo "  FALLA: el mensaje nombra un asistente o una coautoría"; return 1; fi
    if printf '%s' "$m" | grep -qE '["`$\\]'; then echo "  FALLA: el mensaje no puede llevar comillas dobles, acentos graves, \$ ni barras invertidas"; return 1; fi
    return 0
}

cmd_mensaje() {
    [ $# -eq 1 ] || { echo 'uso: tests/entrega.sh mensaje "Texto del commit"'; exit 2; }
    local rama
    rama=$(git rev-parse --abbrev-ref HEAD)
    case "$rama" in main | wip/*) ;; *) echo "MENSAJE: FALLA (rama '$rama': solo main o wip/...)"; exit 1 ;; esac
    mensaje_valido "$1" || { echo "MENSAJE: FALLA"; exit 1; }
    if [ ! -f "$SELLO" ] || [ "$(cut -d' ' -f1 "$SELLO")" != "$(git write-tree)" ]; then
        echo "  FALLA: lo preparado no es lo que se verificó. Ejecuta antes: tests/entrega.sh verificar"
        echo "MENSAJE: FALLA"
        exit 1
    fi
    echo "MENSAJE: VALE"
    echo "Ejecuta ahora exactamente:"
    echo "  git commit -m \"$1\""
}

cmd_push() {
    local rama
    rama=$(git rev-parse --abbrev-ref HEAD)
    case "$rama" in main | wip/*) ;; *) echo "PUSH: FALLA (rama '$rama': solo main o wip/...)"; exit 1 ;; esac
    git fetch origin >/dev/null 2>&1 || { echo "PUSH: FALLA (git fetch origin no funciona: ¿hay red?)"; exit 1; }
    local base="" extra=""
    if git rev-parse -q --verify "origin/$rama" >/dev/null; then
        if ! git merge-base --is-ancestor "origin/$rama" HEAD; then
            echo "PUSH: FALLA (origin/$rama tiene commits que no están aquí; no se fuerza nunca: para y avisa al usuario)"
            exit 1
        fi
        base="origin/$rama"
    else
        base="origin/main"
        extra="-u "
    fi
    local n
    n=$(git rev-list --count "$base..HEAD")
    [ "$n" -gt 0 ] || { echo "PUSH: NADA QUE SUBIR"; exit 0; }
    local malo=0 h
    for h in $(git rev-list "$base..HEAD"); do
        if [ -n "$(git log -1 --format=%b "$h")" ]; then echo "  FALLA: $(git log -1 --format='%h %s' "$h") tiene cuerpo (debe ser una línea)"; malo=1; fi
        if git log -1 --format=%B "$h" | grep -qiE "$VETO"; then echo "  FALLA: $(git log -1 --format='%h %s' "$h") nombra un asistente o una coautoría"; malo=1; fi
    done
    [ "$malo" -eq 0 ] || { echo "PUSH: FALLA"; exit 1; }
    echo "Commits que se suben ($n):"
    git log --oneline "$base..HEAD" | sed 's/^/  /'
    echo "PUSH: LISTO"
    echo "Ejecuta ahora exactamente:"
    echo "  git push ${extra}origin $rama"
}

case "${1:-}" in
verificar) shift; cmd_verificar "$@" ;;
mensaje) shift; cmd_mensaje "$@" ;;
push) shift; cmd_push "$@" ;;
*)
    echo 'uso: tests/entrega.sh verificar [--nivel N] | mensaje "texto" | push'
    exit 2
    ;;
esac
