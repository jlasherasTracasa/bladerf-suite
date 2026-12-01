#!/usr/bin/env bash
# Verificación de la lab 1.4 (F12): motor de espectro configurable, exacta al bit frente al modelo en C.
#
#   firmware/sim/run_lab_f12.sh matrix            matriz completa (N 256/1024/8192 x ventanas x modos), en paralelo
#   firmware/sim/run_lab_f12.sh sizes             los 6 tamaños N = 256..8192 con la configuración de la 1.3
#   firmware/sim/run_lab_f12.sh extra             reinicio por registro y cambio de K en caliente en cada modo
#   firmware/sim/run_lab_f12.sh one <l> <k> <g> <escenario> <semilla> <pad> <win> <modo> <ek> [reinicio_en_grupo] [k2 g2]
#
# Cada caso: spec_tool vec (estímulo aleatorio con semilla + salida esperada del modelo) -> vsim del banco
# tb_rx_lab (motor dentro de rx_lab, FIFO real) -> spec_tool check (palabra a palabra, incluida la cabecera).
# Requiere el trabajo compilado por run_lab_spec.sh (firmware/sim/work_lab); si no existe lo compila.
# JOBS = nº de simulaciones en paralelo (por defecto 12).
set -u
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export HERE
export PATH="$HOME/altera_lite/25.1std/questa_fse/bin:$PATH"
export SALT_LICENSE_SERVER="$HOME/.altera.quartus/questa_lic.dat"
export W="$HERE/work_lab"
export MODEL="$HERE/../model"
make -s -C "$MODEL" spec_tool
if [ ! -d "$W/nuand" ] || [ -n "${RECOMPILE:-}" ]; then
    RECOMPILE=1 bash "$HERE/run_lab_spec.sh" 10 1 1 0 1 >/dev/null || { echo "no compila"; exit 1; }
fi

one() {
    local l=$1 k=$2 g=$3 sc=$4 seed=$5 pad=$6 win=$7 mode=$8 ek=$9 rst=${10:-0} k2=${11:-0} g2=${12:-0}
    local tag="n${l}_k${k}_g${g}_s${sc}r${seed}_p${pad}_w${win}_m${mode}_e${ek}_r${rst}_k${k2}x${g2}"
    local d="$W/f12_$tag"; rm -rf "$d"; mkdir -p "$d"
    local n=$((1<<l)) info nsamp ksw=0 rst_at=0
    info=$("$MODEL/spec_tool" vec "$l" "$k" "$g" "$sc" "$seed" "$pad" "$d/in.txt" "$d/exp.txt" "$win" "$mode" "$ek" "$rst" "$k2" "$g2")
    nsamp=$(sed -n 's/.*NSAMP=\([0-9]*\).*/\1/p' <<<"$info"); ksw=$(sed -n 's/.*KSW=\([0-9]*\).*/\1/p' <<<"$info"); ksw=${ksw:-0}
    # el reinicio se escribe a mitad del grupo anterior a 'rst' + 1/2 grupo: justo después de leerse el grupo rst-1
    [ "$rst" -gt 0 ] && rst_at=$(( (rst-1)*k*n + k*n + k*n/2 ))
    ( cd "$d" && ln -sf "$W/nuand" nuand && ln -sf "$W/rtl_work" rtl_work 2>/dev/null
      timeout "${SIM_TIMEOUT:-5400}" vsim -c -t 1ps -GLOG2N=$l -GK=$k -GPAD=$pad -GNSAMP=$nsamp -GEXTRA=$((2*n+256)) \
        -GWIN=$win -GMODE=$mode -GEK=$ek -GRST_AT=$rst_at -GK2=$k2 -GKSW=$ksw \
        -GINFILE="$d/in.txt" -GOUTFILE="$d/out.txt" nuand.tb_rx_lab -do "run -all; quit -f" > sim.log 2>&1 < /dev/null )
    local res
    res=$("$MODEL/spec_tool" check "$l" "$k" "$pad" "$d/exp.txt" "$d/out.txt" "$g" "$k2" | tail -2 | tr '\n' ' ')
    if grep -q "0 diferencias; marcas de tiempo OK" <<<"$res"; then echo "[$tag] OK  $res"; rm -f "$d/in.txt" "$d/out.txt" "$d/exp.txt"; else echo "[$tag] FALLO $res"; return 1; fi
}
export -f one

run_list() { # lee líneas de argumentos de one y las ejecuta en paralelo
    xargs -P "${JOBS:-12}" -L1 bash -c 'one "$@"' _
}

case "${1:-matrix}" in
one) shift; one "$@" ;;
sizes)
    # 6 tamaños con la configuración de la 1.3 (BH, modo bloque), >= 200 FFT por caso
    { for l in 8 9 10 11 12 13; do
        k=$(( l <= 9 ? 4 : l <= 11 ? 2 : 1 )); g=$(( l <= 9 ? 60 : l <= 11 ? 110 : 210 ))
        echo "$l $k $g 3 $((100+l)) $(( l % 2 )) 0 0 0"
      done; } | run_list ;;
matrix)
    # N = 256, 1024, 8192 x ventanas x modos (bloque, EMA ek 0/1/4/7, máximo, mínimo); >= 200 FFT por caso
    { for l in 8 10 13; do
        case $l in 8) k=4; g=50;; 10) k=2; g=100;; *) k=1; g=200;; esac
        for win in 0 1 2; do
          for mm in "0 0" "1 0" "1 1" "1 4" "1 7" "2 0" "3 0"; do
            set -- $mm
            sc=$(( (l + win + $1 + $2) % 2 == 0 ? 3 : 4 ))
            echo "$l $k $g $sc $((l*100+win*10+$1+$2)) $(( (win + $1) % 2 )) $win $1 $2"
          done
        done
      done; } | run_list ;;
extra)
    { # reinicio por registro (grupo 3 es el primero tras el reinicio), N=256 K=16 y N=1024 K=4
      for mm in "1 2" "2 0" "3 0"; do set -- $mm; echo "8 16 8 3 7$1 1 0 $1 $2 3"; echo "10 4 8 3 8$1 1 1 $1 $2 3"; done
      # cambio de K en caliente (K1 -> K2, fase 2 con estado nuevo) en cada modo
      for mm in "0 0" "1 2" "2 0" "3 0"; do set -- $mm; echo "8 4 12 3 9$1 0 0 $1 $2 0 8 10"; echo "10 8 6 3 6$1 1 1 $1 $2 0 4 8"; done
    } | run_list ;;
esac
