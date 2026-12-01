#!/usr/bin/env bash
# verificar.sh — Comprueba el resultado de cada grupo de tareas del cambio 02.
# Uso: openspec/changes/02-limite-disco-grabaciones/verificar.sh <grabador|motor|web|docs|todo>
# No edita ficheros del repositorio. Compila en build/local. Última línea: "VERIFICAR <grupo>: PASA|FALLA".
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
A=openspec/changes/02-limite-disco-grabaciones/anexos
mal=0
si() { echo "  vale:  $1"; }
no() { echo "  FALLA: $1"; mal=$((mal + 1)); }
ok() { if eval "$2" >/dev/null 2>&1; then si "$1"; else no "$1"; fi; }
tiene() { ok "$1 contiene «$2»" "grep -qF -- '$2' $1"; }

g_grabador() {
    ok "tests/test_recorder.c es el test de aceptación sin modificar" "cmp -s tests/test_recorder.c $A/test_recorder.c"
    tiene src/util/recorder.h 'uint64_t recorder_dir_bytes(const recorder_t *r);'
    tiene src/util/recorder.h 'uint64_t recorder_budget(const recorder_t *r, uint64_t max_dir_bytes, uint64_t min_free_bytes);'
    tiene src/util/recorder.h 'bool recorder_take_limit_hit(recorder_t *r);'
    tiene src/util/recorder.h 'unsigned long long max_bytes;'
    local out
    out=$(make BUILD=build/local WERROR=1 test T=recorder 2>&1)
    if echo "$out" | grep -q 'tests/test_recorder.c: 27 comprobaciones, 0 fallos'; then si "test_recorder: 27 comprobaciones, 0 fallos (con -Werror)"; else no "test_recorder no pasa:"; echo "$out" | tail -12 | sed 's/^/      /'; fi
    ok "el test no deja carpetas temporales" '[ -z "$(ls -d /tmp/test_recorder_* 2>/dev/null)" ]'
}
g_motor() {
    tiene src/engine.h 'void engine_set_rec_limits(engine_t *e, uint64_t max_dir_bytes, uint64_t min_free_bytes);'
    tiene src/engine.c 'recorder_budget('
    tiene src/engine.c 'recorder_take_limit_hit('
    tiene src/engine.c 'No se puede grabar: se alcanzó el límite de disco de las grabaciones'
    tiene src/engine.c 'Grabación detenida: se alcanzó el límite de disco de las grabaciones'
    tiene src/main.c 'engine_set_rec_limits(app.eng'
    local out
    out=$(make BUILD=build/local WERROR=1 2>&1)
    if [ $? -eq 0 ] && ! echo "$out" | grep -qiE 'warning|error'; then si "compila con -Werror y sin avisos"; else no "la compilación falla o avisa:"; echo "$out" | grep -iE 'warning|error' | head -8 | sed 's/^/      /'; fi
    ok "la ayuda documenta --rec-max-mb" "build/local/bladerf-lab --help 2>&1 | grep -q -- '--rec-max-mb'"
    ok "la ayuda documenta --rec-min-free-mb" "build/local/bladerf-lab --help 2>&1 | grep -q -- '--rec-min-free-mb'"
}
g_web() {
    tiene web/js/hardware.js 'límite ${fmtBytes(r.limit)}'
    ok "el simulador envía limit en los dos mensajes recording" '[ "$(grep -c "dropped: 0, limit: 0" tests/web_mock.js)" = 2 ]'
    ok "la batería limitegrab está una sola vez" '[ "$(grep -c "^suites.limitegrab" tests/web_e2e.mjs)" = 1 ]'
    ok "tests/web_e2e.mjs sin errores de sintaxis" 'node --check tests/web_e2e.mjs'
    local out
    out=$(BIN=$PWD/build/local/bladerf-lab node tests/web_e2e.mjs --only 'limitegrab|^grabacion$' 2>&1)
    if echo "$out" | grep -qE '^([0-9]+)/\1 comprobaciones correctas' && ! echo "$out" | grep -q 'PROCESO CAÍDO'; then si "baterías web grabacion y limitegrab: $(echo "$out" | grep 'comprobaciones correctas')"; else no "baterías web:"; echo "$out" | grep -E 'FALLA|PROCESO|comprobaciones' | head -10 | sed 's/^/      /'; fi
}
g_docs() {
    tiene docs/arquitectura/WEBSOCKET.md '"dropped","limit"'
    tiene docs/uso/GUIA.md '--rec-min-free-mb'
    tiene docs/uso/GUIA.md '--rec-max-mb'
    tiene PLAN.md 'N6a✔'
}
g_git() {
    ok "nada preparado sin confirmar" 'git diff --cached --quiet'
    ok "sin cambios fuera de openspec/" '[ -z "$(git status --short | grep -v " openspec/")" ]'
    local f
    for f in src/util/recorder.c src/engine.c src/main.c tests/test_recorder.c tests/web_e2e.mjs docs/uso/GUIA.md; do
        ok "$f confirmado" "git cat-file -e HEAD:$f && git diff --quiet HEAD -- $f"
    done
    ok "ningún commit lleva coautoría" '[ -z "$(git log -8 --format=%B | grep -i "co-authored-""by")" ]'
}

case "${1:-}" in
grabador) g_grabador ;;
motor) g_motor ;;
web) g_web ;;
docs) g_docs ;;
todo) g_grabador; g_motor; g_web; g_docs; g_git ;;
*) echo "uso: $0 <grabador|motor|web|docs|todo>"; exit 2 ;;
esac
if [ "$mal" -eq 0 ]; then echo "VERIFICAR $1: PASA"; exit 0; fi
echo "VERIFICAR $1: FALLA ($mal)"
exit 1
