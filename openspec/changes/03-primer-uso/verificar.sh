#!/usr/bin/env bash
# verificar.sh — Comprueba el resultado de cada grupo de tareas del cambio 03.
# Uso: openspec/changes/03-primer-uso/verificar.sh <web|demo|docs|todo>
# No edita ficheros del repositorio. Compila en build/local. Última línea: "VERIFICAR <grupo>: PASA|FALLA".
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
A=openspec/changes/03-primer-uso/anexos
mal=0
si() { echo "  vale:  $1"; }
no() { echo "  FALLA: $1"; mal=$((mal + 1)); }
ok() { if eval "$2" >/dev/null 2>&1; then si "$1"; else no "$1"; fi; }

g_web() {
    ok "web/js/glossary.js es el del anexo" "cmp -s web/js/glossary.js $A/glossary.js"
    ok "web/js/tour.js es el del anexo" "cmp -s web/js/tour.js $A/tour.js"
    local f
    for f in web/js/glossary.js web/js/tour.js web/js/main.js web/js/palette.js tests/web_e2e.mjs; do ok "sintaxis de $f" "node --check $f"; done
    ok "ids del glosario y del recorrido en index.html" 'for i in btn-tour btn-gloss gloss-dlg gloss-q gloss-list tour tour-n tour-t tour-b tour-skip tour-prev tour-next; do grep -q "id=\"$i\"" web/index.html || exit 1; done'
    ok "cada id nuevo aparece una sola vez" 'for i in btn-tour btn-gloss gloss-dlg gloss-q gloss-list tour tour-next; do [ "$(grep -o "id=\"$i\"" web/index.html | wc -l)" = 1 ] || exit 1; done'
    ok "el buscador del glosario es type=text" 'grep -q "id=\"gloss-q\" type=\"text\"" web/index.html'
    ok "términos marcados en la interfaz (dbfs y squelch)" 'grep -q "data-term=\"dbfs\"" web/index.html && grep -q "data-term=\"squelch\"" web/index.html'
    ok "textos antiguos de estado vacío retirados" '[ "$(grep -rc "Estado vacío\.\|Catálogo vacío\." web/js/ | grep -v ":0" | wc -l)" = 0 ]'
    ok "sin recursos externos en la web" '[ -z "$(grep -rlE "https?://" web/js/glossary.js web/js/tour.js)" ]'
    ok "la batería primeruso está una sola vez" '[ "$(grep -c "^suites.primeruso" tests/web_e2e.mjs)" = 1 ]'
    make BUILD=build/local >/dev/null 2>&1 || no "no compila (make BUILD=build/local)"
    local out
    out=$(BIN=$PWD/build/local/bladerf-lab node tests/web_e2e.mjs --only primeruso 2>&1)
    if echo "$out" | grep -qE '^([0-9]+)/\1 comprobaciones correctas' && ! echo "$out" | grep -q 'PROCESO CAÍDO'; then si "batería primeruso: $(echo "$out" | grep 'comprobaciones correctas')"; else no "batería primeruso:"; echo "$out" | grep -E 'FALLA|PROCESO|comprobaciones' | head -12 | sed 's/^/      /'; fi
}
g_demo() {
    ok "make help anuncia make demo" 'make help | grep -q "make demo"'
    ok "make demo no abre la placa (usa --replay y --no-fpga-lab)" 'make -n BUILD=build/local demo | grep -- "--replay" | grep -q -- "--no-fpga-lab"'
    ok "make demo no toca la configuración ni la sesión" 'make -n BUILD=build/local demo | grep -- "--config none" | grep -q -- "--state none"'
    ok "pista de make demo en el error de placa ausente" '[ "$(grep -c "Para conocer la interfaz sin placa: make demo" src/main.c)" = 1 ]'
    local out
    out=$(timeout 90 make BUILD=build/local demo DEMO_ARGS="--duration 8 --print --port 8990" 2>&1)
    if echo "$out" | grep -q '"proto":"rds"' && echo "$out" | grep -q 'Fichero fm.sigmf-data'; then si "la demo decodifica RDS desde un fichero ($(echo "$out" | grep -c '"proto":"rds"') eventos)"; else no "la demo no decodifica RDS:"; echo "$out" | tail -8 | sed 's/^/      /'; fi
}
g_docs() {
    ok "la guía explica make demo" 'grep -q "make demo" docs/uso/GUIA.md'
    ok "la guía nombra el recorrido guiado y el glosario" 'grep -q "recorrido guiado" docs/uso/GUIA.md && grep -q "glosario" docs/uso/GUIA.md'
    ok "PLAN.md anota W11a" 'grep -q "W11a✔" PLAN.md'
}
g_git() {
    ok "nada preparado sin confirmar" 'git diff --cached --quiet'
    ok "sin cambios fuera de openspec/" '[ -z "$(git status --short | grep -v " openspec/")" ]'
    local f
    for f in web/js/glossary.js web/js/tour.js web/index.html Makefile src/main.c tests/web_e2e.mjs docs/uso/GUIA.md; do
        ok "$f confirmado" "git cat-file -e HEAD:$f && git diff --quiet HEAD -- $f"
    done
    ok "ningún commit lleva coautoría" '[ -z "$(git log -8 --format=%B | grep -i "co-authored-""by")" ]'
}

case "${1:-}" in
web) g_web ;;
demo) g_demo ;;
docs) g_docs ;;
todo) g_web; g_demo; g_docs; g_git ;;
*) echo "uso: $0 <web|demo|docs|todo>"; exit 2 ;;
esac
if [ "$mal" -eq 0 ]; then echo "VERIFICAR $1: PASA"; exit 0; fi
echo "VERIFICAR $1: FALLA ($mal)"
exit 1
