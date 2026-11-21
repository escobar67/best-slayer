#!/bin/bash
# PROTOTYPE - NOT FOR PRODUCTION
# Jetable. Usage: ./run.sh <mode naive|packed|delta> <hz> <moving%> <inp 1|3r|3g> <gen client> [dur]
# Ex: ./run.sh packed 20 100 1 1 8
D="$(cd "$(dirname "$0")" && pwd)"; mkdir -p "$D/logs"
M=${1:-packed}; HZ=${2:-20}; MV=${3:-100}; INP=${4:-1}; GEN=${5:-1}; DUR=${6:-8}; PORT=$((24000 + RANDOM % 2000))
export XDG_DATA_HOME=${XDG_DATA_HOME:-/tmp/gdproto/data} XDG_CONFIG_HOME=${XDG_CONFIG_HOME:-/tmp/gdproto/cfg}
A="--headless --path $D -s boot.gd --"
S="$D/logs/srv-$M-$HZ-$MV-$INP-$GEN.log"; C="$D/logs/cli-$M-$HZ-$MV-$INP-$GEN.log"
timeout 60 godot $A --server --mode=$M --hz=$HZ --moving=$MV --dur=$DUR --port=$PORT > "$S" 2>&1 &
sleep 1.5
timeout 60 godot $A --client --mode=$M --hz=$HZ --moving=$MV --inp=$INP --gen=$GEN --dur=$DUR --port=$PORT > "$C" 2>&1
wait
grep -h -E "RESULT|ERROR|SCRIPT|Parse|REFUSE|ACCEPTE" "$S" "$C"
