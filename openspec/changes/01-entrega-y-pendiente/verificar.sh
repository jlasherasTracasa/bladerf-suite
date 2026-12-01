#!/usr/bin/env bash
# verificar.sh — Comprueba el resultado de cada grupo de tareas del cambio 01.
# Uso: openspec/changes/01-entrega-y-pendiente/verificar.sh <inicio|tpms|c1|c2|c2b|c3|c4|f12|push|todo>
# Solo lee: no cambia nada del repositorio. Última línea: "VERIFICAR <grupo>: PASA" o "... FALLA".
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
BASE=97c2cfe   # último commit de main antes de este cambio
ISM="src/decoders/ism_protocols.c src/decoders/ism_protocols.h src/tx/mod_ism.c tests/test_ism.c"
C2="firmware/lab_validada.txt src/sdr/fpga_lab.c src/sdr/fpga_lab.h src/sdr/source.c tests/test_fpga_load.c"
C3="src/main.c src/net/server.c src/net/server.h src/util/bookmarks.c src/util/bookmarks.h src/util/evlog.c src/util/evlog.h src/util/persist.c src/util/persist.h src/util/session.c src/util/session.h tests/test_evlog.c tests/test_port.c tests/test_session.c tests/fuzz/fuzz_http.c tests/fuzz/fuzz_ws_cmd.c tests/web_e2e.mjs web/css/app.css web/index.html web/js/bookmarks.js web/js/history.js web/js/main.js web/js/palette.js web/js/spectrum.js web/js/util.js web/js/ws.js docs/arquitectura/WEBSOCKET.md PLAN.md"
C4="Makefile docs/uso/GUIA.md docs/PLAN_CONTINUACION.md README.md AGENTS.md"
F12="firmware/build_lab.sh firmware/model/spec_model.c firmware/model/spec_model.h firmware/model/spec_tool.c firmware/sim/tb_lab_regs.vhd firmware/sim/tb_rx_lab.vhd"
F12_NUEVOS="firmware/out/hosted-xA9-lab-0.16.104.rbf.sha256 firmware/sim/run_lab_f12.sh"

mal=0
si() { echo "  vale:  $1"; }
no() { echo "  FALLA: $1"; mal=$((mal + 1)); }
ok() { if eval "$2" >/dev/null 2>&1; then si "$1"; else no "$1"; fi; }

# Cada fichero está confirmado en HEAD y el árbol de trabajo coincide con HEAD.
confirmados() {
    local f
    for f in "$@"; do
        if ! git cat-file -e "HEAD:$f" 2>/dev/null; then no "$f no está en el último commit de la rama"; continue; fi
        if git diff --quiet HEAD -- "$f"; then si "$f confirmado"; else no "$f tiene cambios sin confirmar"; fi
    done
}
# El commit más reciente que toca $1 es posterior a BASE y su mensaje contiene $2.
commit_de() {
    local m
    m=$(git log --format=%s "$BASE..HEAD" -- "$1" | grep -F -- "$2" | head -1)
    if [ -n "$m" ]; then si "commit de $1: $m"; else no "no hay commit nuevo de $1 cuyo mensaje contenga «$2»"; fi
}

g_inicio() {
    ok "rama main" '[ "$(git branch --show-current)" = main ]'
    ok "tests/entrega.sh existe y es ejecutable" '[ -x tests/entrega.sh ]'
    ok "tests/entrega.sh sin errores de sintaxis" 'bash -n tests/entrega.sh'
    ok "openspec instalado" 'command -v openspec'
    ok "node instalado (baterías web)" 'command -v node'
    ok "los tres cambios existen" '[ -f openspec/changes/02-limite-disco-grabaciones/tasks.md ] && [ -f openspec/changes/03-primer-uso/tasks.md ]'
    ok "se llega a origin" 'git ls-remote --heads origin main | grep -q main'
}
g_tpms() {
    ok "parche guardado con 4 ficheros" '[ "$(grep -c "^diff --git" build/pendiente/ism_tpms.patch)" = 4 ]'
    local f
    for f in $ISM; do ok "$f como en el último commit" "git diff --quiet HEAD -- $f"; done
}
g_c1() {
    local f
    for f in tests/entrega.sh openspec/LEEME.md openspec/config.yaml .gitignore; do ok "$f está en el historial" "git cat-file -e HEAD:$f"; done
    commit_de tests/entrega.sh "OpenSpec"
    ok ".gitignore excluye las carpetas locales de agentes" 'git check-ignore -q .agents'
}
g_c2() { confirmados $C2; commit_de firmware/lab_validada.txt "FPGA"; }
g_c2b() {
    confirmados tests/entrega.sh
    commit_de tests/entrega.sh "Guardián de entregas"
    ok "el guardián enlaza las grabaciones reales" 'grep -q "grabaciones reales enlazadas" tests/entrega.sh'
}
g_c3() { confirmados $C3; commit_de src/util/evlog.c "Puerto aleatorio"; }
g_c4() { confirmados $C4; commit_de Makefile "Makefile"; }
g_f12() {
    ok "rama actual main" '[ "$(git branch --show-current)" = main ]'
    ok "la rama wip/f12-lab-1.4 está en origin" 'git ls-remote --heads origin wip/f12-lab-1.4 | grep -q f12'
    local f
    for f in $F12; do ok "$f en main sin cambios" "git diff --quiet HEAD -- $f"; done
    for f in $F12_NUEVOS; do ok "$f no está en main" "[ ! -e $f ]"; done
    for f in $F12 $F12_NUEVOS; do ok "$f está en la rama wip" "git cat-file -e origin/wip/f12-lab-1.4:$f"; done
}
g_push() {
    git fetch origin >/dev/null 2>&1
    ok "origin/main contiene todos los commits de main" '[ "$(git rev-list --count origin/main..main)" = 0 ]'
    ok "main contiene todo origin/main" '[ "$(git rev-list --count main..origin/main)" = 0 ]'
}
g_mensajes() {
    local h
    for h in $(git rev-list "$BASE..HEAD"); do
        if [ -n "$(git log -1 --format=%b "$h")" ]; then no "$(git log -1 --format='%h %s' "$h"): el mensaje tiene más de una línea"; fi
    done
    ok "ningún commit nuevo lleva coautoría" '[ -z "$(git log --format=%B '"$BASE"'..HEAD | grep -i "co-authored-""by")" ]'
    ok "hay al menos 5 commits nuevos" '[ "$(git rev-list --count '"$BASE"'..HEAD)" -ge 5 ]'
}
g_limpio() {
    ok "nada preparado sin confirmar" 'git diff --cached --quiet'
    ok "sin cambios fuera de openspec/" '[ -z "$(git status --short | grep -v " openspec/")" ]'
}

case "${1:-}" in
inicio) g_inicio ;;
tpms) g_tpms ;;
c1) g_c1 ;;
c2) g_c2 ;;
c2b) g_c2b ;;
c3) g_c3 ;;
c4) g_c4 ;;
f12) g_f12 ;;
push) g_push ;;
todo) g_tpms; g_c1; g_c2; g_c2b; g_c3; g_c4; g_f12; g_push; g_mensajes; g_limpio ;;
*) echo "uso: $0 <inicio|tpms|c1|c2|c2b|c3|c4|f12|push|todo>"; exit 2 ;;
esac
if [ "$mal" -eq 0 ]; then echo "VERIFICAR $1: PASA"; exit 0; fi
echo "VERIFICAR $1: FALLA ($mal)"
exit 1
