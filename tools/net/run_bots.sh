#!/bin/bash
# Bots réseau (plan multijoueur E10c) : 1 hôte + 3 invités du vrai jeu, tous joués par le bot scripté (--bot), sans
# écran, en ENet sur 127.0.0.1, chacun avec son propre profil (HOME / XDG séparés). Sert à tester une coop à 4 seul.
# Verdict commun avec run_two.sh (tools/net/verdict.py) : « OK » si les 3 invités sont acceptés, que les 4 postes voient
# les mêmes 4 héros aux mêmes positions et que le héros de chaque invité bouge chez l'hôte d'après ses entrées.
#
# Usage : tools/net/run_bots.sh [secondes=15]
# Variables : GODOT (exécutable, « godot » par défaut), NET_PORT (port, tiré entre 24000 et 25999 sinon).
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
GODOT="${GODOT:-godot}"
SECONDS_RUN="${1:-15}"
PORT="${NET_PORT:-$((24000 + RANDOM % 2000))}"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/bs-bots-XXXXXX")"
LIMIT=$((SECONDS_RUN + 150))
HEROES=(breche severe demain_9)

run() {   # run <nom> <arguments du jeu…>
	local name="$1"; shift
	mkdir -p "$WORK/$name/home" "$WORK/$name/data" "$WORK/$name/cfg" "$WORK/$name/cache"
	HOME="$WORK/$name/home" XDG_DATA_HOME="$WORK/$name/data" XDG_CONFIG_HOME="$WORK/$name/cfg" \
		XDG_CACHE_HOME="$WORK/$name/cache" \
		timeout "$LIMIT" "$GODOT" --headless --path "$ROOT" -- "$@" > "$WORK/$name.log" 2>&1
	echo $? > "$WORK/$name.code"
}

echo "Bots réseau : 1 hôte + 3 invités, port $PORT, $SECONDS_RUN s de partie, journaux dans $WORK"
run host --net=host:"$PORT" --expect=3 --bot --mode=tranche --hero=fantassin --quit-after="$SECONDS_RUN" &
HOST_PID=$!
sleep 3
PIDS=()
for i in 1 2 3; do
	run "guest$i" --net=join:127.0.0.1:"$PORT" --bot --hero="${HEROES[$((i - 1))]}" --quit-after="$SECONDS_RUN" &
	PIDS+=($!)
	sleep 1
done
for p in "${PIDS[@]}"; do wait "$p"; done
for i in 1 2 3; do
	if [ "$(cat "$WORK/guest$i.code")" != "0" ]; then pkill -TERM -P "$HOST_PID" 2>/dev/null; sleep 1; fi
done
wait "$HOST_PID" 2>/dev/null

for f in "$WORK"/host.log "$WORK"/guest*.log; do
	grep -h "NETPROBE" "$f" | grep -v " pos " | sed "s/^/[$(basename "$f" .log)] /" | head -12
	if grep -q -E "SCRIPT ERROR|Parse Error" "$f"; then
		echo "Erreurs de script dans $(basename "$f") :"; grep -E -A2 "SCRIPT ERROR|Parse Error" "$f" | head -20
	fi
done
ARGS=("$WORK/host.log" "$(cat "$WORK/host.code")")
for i in 1 2 3; do ARGS+=("$WORK/guest$i.log" "$(cat "$WORK/guest$i.code")"); done
python3 "$ROOT/tools/net/verdict.py" "${ARGS[@]}"
