#!/bin/bash
# Mesure réseau du PvP Débordement sur UN PC (lot 10 du plan PvP) : un hôte et N invités du vrai jeu, sans écran, en
# ENet sur 127.0.0.1, chacun avec son propre profil (HOME / XDG séparés : le profil du joueur n'est pas touché).
# L'outil est tools/net/mesure_pvp.gd ; ce script lance les postes pour un profil de liaison et range les rapports.
#
# Usage : tools/net/mesure_pvp.sh <lag_ms> <perte> <secondes> [--clients=N] [--rewind-max=MS] [--interp=MS] [--free-breach] [--no-fallback]
#   tools/net/mesure_pvp.sh 100 0.01 60                    +100 ms d'aller-retour injectés, 1 % de perte, 60 s
#   tools/net/mesure_pvp.sh 100 0.01 60 --rewind-max=250   même profil, plafond de rembobinage à 250 ms
# <lag_ms> : aller-retour AJOUTÉ (chaque poste retarde de lag/2 ce qu'il reçoit).
# Variables : GODOT (exécutable Godot 4.7.2, « godot » par défaut), NET_PORT (port, tiré entre 24000 et 25999 sinon),
#   OUT (dossier des rapports, reports/mesure-pvp par défaut).
# Sortie : $OUT/<profil>-host.json / .txt (rapport complet de l'hôte) et $OUT/<profil>-join<i>.json ; code 0 si l'hôte
# a fini sa mesure. Deux PC ou plus : lancer l'outil à la main sur chacun (voir l'en-tête de mesure_pvp.gd) ou
# tools\net\mesure_pvp.bat sous Windows.
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
GODOT="${GODOT:-godot}"
LAG="${1:-0}"; LOSS="${2:-0}"; SECS="${3:-60}"
CLIENTS=1; EXTRA=""; TAG=""
for A in "${@:4}"; do
	case "$A" in
		--clients=*) CLIENTS="${A#--clients=}";;
		--rewind-max=*) EXTRA="$EXTRA $A"; TAG="$TAG-rewind${A#--rewind-max=}";;
		--interp=*) EXTRA="$EXTRA $A"; TAG="$TAG-interp${A#--interp=}";;
		--free-breach) EXTRA="$EXTRA $A";;
		--no-fallback) EXTRA="$EXTRA $A"; TAG="$TAG-sansrepli";;
		*) echo "Option inconnue : $A"; exit 2;;
	esac
done
PORT="${NET_PORT:-$((24000 + RANDOM % 2000))}"
OUT="${OUT:-$ROOT/reports/mesure-pvp}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
NAME="lag${LAG}-loss${LOSS}${TAG}"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/bs-mesure-XXXXXX")"
LIMIT=$((SECS + 300))
# Premier invité en mêlée (Demain-9) : seuls les coups directs sont rembobinés ; Brèche et Sévère frappent par projectiles
HEROES=(demain_9 breche severe)

run() {   # run <nom> <arguments de l'outil…>
	local name="$1"; shift
	mkdir -p "$WORK/$name/home" "$WORK/$name/data" "$WORK/$name/cfg" "$WORK/$name/cache"
	HOME="$WORK/$name/home" XDG_DATA_HOME="$WORK/$name/data" XDG_CONFIG_HOME="$WORK/$name/cfg" \
		XDG_CACHE_HOME="$WORK/$name/cache" \
		timeout "$LIMIT" "$GODOT" --headless --path "$ROOT" -s res://tools/net/mesure_pvp.gd -- "$@" \
		--lag="$LAG" --loss="$LOSS" --seconds="$SECS" $EXTRA > "$WORK/$name.log" 2>&1
	echo $? > "$WORK/$name.code"
}

echo "Mesure PvP : profil $NAME, $CLIENTS invité(s), port $PORT, $SECS s, journaux dans $WORK"
run host --role=host --port="$PORT" --clients="$CLIENTS" --hero=fantassin --out="$OUT/$NAME-host" &
HOST_PID=$!
sleep 4
PIDS=""
for i in $(seq 1 "$CLIENTS"); do
	run "join$i" --role=join --ip=127.0.0.1 --port="$PORT" --hero="${HEROES[$(((i - 1) % 3))]}" --out="$OUT/$NAME-join$i" &
	PIDS="$PIDS $!"
	sleep 1
done
wait $PIDS 2>/dev/null
wait "$HOST_PID" 2>/dev/null
for f in "$WORK"/*.log; do
	grep -h "MESUREPVP" "$f" | sed "s/^/[$(basename "$f" .log)] /"
	if grep -q -E "SCRIPT ERROR|Parse Error" "$f"; then
		echo "Erreurs de script dans $(basename "$f") :"; grep -E -A3 "SCRIPT ERROR|Parse Error" "$f" | head -30
	fi
done
CODE="$(cat "$WORK/host.code" 2>/dev/null || echo 1)"
echo "Rapports : $OUT/$NAME-host.txt (code de l'hôte : $CODE)"
exit "$CODE"
