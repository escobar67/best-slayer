#!/bin/bash
# Harnais réseau à deux processus (plan multijoueur E10b) : un hôte et un invité du VRAI jeu, sans écran, en ENet sur
# 127.0.0.1, chacun avec son propre profil utilisateur (HOME / XDG séparés : le profil de Juan David n'est pas touché).
# Les deux jouent avec le bot scripté (--bot) ; la sonde du jeu (src/net/net_probe.gd) écrit des lignes « NETPROBE »
# que ce script compare. Une seule commande, un verdict : « OK » (code 0) ou « ÉCHEC : motif » (code 1).
#
# Usage : tools/net/run_two.sh connect|match|predict|reconnect|replay <secondes> [--guest-data-version=N] [--guest-hero=ID] [--burst] [--map=ID]
#   connect 10                          OK si l'invité est accepté, que la partie démarre et que les deux postes voient
#                                       les mêmes héros (même liste, mêmes positions aux mêmes ticks, héros de l'invité
#                                       qui bouge chez l'hôte d'après SES entrées)
#   connect 10 --guest-data-version=27  l'invité annonce une autre data_version : il doit être refusé (verdict ÉCHEC)
#   match 60                            partie mesurée : l'hôte garde 60 ennemis de charge vivants (Faucheurs et Tireurs) et
#                                       fait venir le Contremaître ; en plus de « connect » : empreintes d'état toutes
#                                       identiques, ennemis vus chez l'invité, mêmes éliminations, débit descendant moyen
#                                       ET pointe ≤ 40 ko/s
#   predict 60                          comme « match », sous latence et perte simulées (ping + 100 ms, 2 % des messages
#                                       non fiables perdus dans chaque sens, src/net/net_session.gd > sim_lag_ms) avec un
#                                       héros PRÉDIT chez l'invité (E19, Fantassin par défaut) : en plus, écart moyen
#                                       prédit / confirmé < 10 cm et moins d'une correction visible (> 0,5 m, hors recul)
#                                       par minute
#   predict 60 --guest-hero=breche      même mesure avec un autre héros chez l'invité (fantassin, breche, severe, demain_9)
#   predict 60 --burst                  pertes EN RAFALES de 3 à 8 messages (Gilbert-Elliott, 2 % en moyenne)
#   reconnect 40                        comme « match », l'invité coupe sa liaison 12 s après le départ pendant 6 s puis
#                                       revient avec son secret (E26) : même emplacement, empreintes identiques après
#   replay 30                           « Rejouer ensemble » (retour du test du 2026-11-22) : l'hôte perd la partie 20 s
#                                       après le départ ; chacun appuie sur « Rejouer » de son écran de fin, l'invité se
#                                       remet prêt au salon rouvert, l'hôte relance : seconde partie jouée <secondes> s,
#                                       mêmes contrôles que « connect », sans nouvelle connexion
# Variables : GODOT (exécutable, « godot » par défaut), NET_PORT (port, tiré entre 24000 et 25999 sinon),
#   GODOT_BIN (jeu EXPORTÉ à tester à la place du projet, lancé sans --path : il joue son pck intégré). La sonde n'existe
#   que dans un build de debug : GODOT_BIN=build/verif/BestSlayer-debug.x86_64 (export debug du preset « Linux », fait
#   par tools/release/build_alpha.sh --verif), pas le build release distribué.
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
GODOT="${GODOT:-godot}"
GODOT_BIN="${GODOT_BIN:-}"
if [ -n "$GODOT_BIN" ]; then
	GODOT_BIN="$(cd "$(dirname "$GODOT_BIN")" && pwd)/$(basename "$GODOT_BIN")"
	[ -x "$GODOT_BIN" ] || { echo "GODOT_BIN introuvable ou non exécutable : $GODOT_BIN"; exit 2; }
fi
SCENARIO="${1:-connect}"
SECONDS_RUN="${2:-10}"
if [ "$SCENARIO" != "connect" ] && [ "$SCENARIO" != "match" ] && [ "$SCENARIO" != "predict" ] \
		&& [ "$SCENARIO" != "reconnect" ] && [ "$SCENARIO" != "replay" ]; then
	echo "Scénario inconnu : $SCENARIO (« connect », « match », « predict », « reconnect » ou « replay »)"; exit 2
fi
HOST_EXTRA=""; VERDICT_EXTRA=""; GUEST_HERO="breche"; LINK=""
if [ "$SCENARIO" = "match" ]; then HOST_EXTRA="--net-stress=60 --net-boss=contremaitre"; VERDICT_EXTRA="--match"; fi
if [ "$SCENARIO" = "predict" ]; then
	HOST_EXTRA="--net-stress=60 --net-boss=contremaitre"; VERDICT_EXTRA="--match --predict=$SECONDS_RUN"
	GUEST_HERO="fantassin"; LINK="--net-lag=100 --net-loss=0.02"
fi
PORT="${NET_PORT:-$((24000 + RANDOM % 2000))}"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/bs-net-XXXXXX")"
LIMIT=$((SECONDS_RUN + 120))
GUEST_ARGS=""
if [ "$SCENARIO" = "reconnect" ]; then
	HOST_EXTRA="--net-stress=30"; VERDICT_EXTRA="--match --reconnect"; GUEST_ARGS="--net-cut=12:6"
fi
if [ "$SCENARIO" = "replay" ]; then
	HOST_EXTRA="--net-replay=20"; GUEST_ARGS="--net-replay=20"; VERDICT_EXTRA="--replay"; LIMIT=$((SECONDS_RUN + 240))
fi
for EXTRA in "${@:3}"; do
	case "$EXTRA" in
		--guest-data-version=*) GUEST_ARGS="$GUEST_ARGS --net-fake-data-version=${EXTRA#--guest-data-version=}";;
		--guest-hero=*) GUEST_HERO="${EXTRA#--guest-hero=}";;
		--map=*) HOST_EXTRA="$HOST_EXTRA $EXTRA";;
		--burst) LINK="$LINK --net-burst=3-8";;
		*) echo "Option inconnue : $EXTRA"; exit 2;;
	esac
done

run() {   # run <nom> <arguments du jeu…>  : lance un poste avec son propre profil, sortie dans $WORK/<nom>.log
	local name="$1"; shift
	mkdir -p "$WORK/$name/home" "$WORK/$name/data" "$WORK/$name/cfg" "$WORK/$name/cache"
	local exe=("$GODOT" --headless --path "$ROOT")
	[ -n "$GODOT_BIN" ] && exe=("$GODOT_BIN" --headless)
	HOME="$WORK/$name/home" XDG_DATA_HOME="$WORK/$name/data" XDG_CONFIG_HOME="$WORK/$name/cfg" \
		XDG_CACHE_HOME="$WORK/$name/cache" \
		timeout "$LIMIT" "${exe[@]}" -- "$@" > "$WORK/$name.log" 2>&1
	echo $? > "$WORK/$name.code"
}

echo "Harnais réseau : port $PORT, $SECONDS_RUN s de partie, journaux dans $WORK${GODOT_BIN:+, jeu exporté $GODOT_BIN}"
run host --net=host:"$PORT" --expect=1 --bot --mode=tranche --hero=fantassin --quit-after="$SECONDS_RUN" $HOST_EXTRA $LINK &
HOST_PID=$!
sleep 3
run guest --net=join:127.0.0.1:"$PORT" --bot --hero="$GUEST_HERO" --quit-after="$SECONDS_RUN" $GUEST_ARGS $LINK
if [ "$(cat "$WORK/guest.code")" != "0" ]; then
	pkill -TERM -P "$HOST_PID" 2>/dev/null; sleep 1   # l'invité a échoué : inutile d'attendre l'hôte jusqu'à son délai
fi
wait "$HOST_PID" 2>/dev/null

for f in "$WORK/host.log" "$WORK/guest.log"; do
	grep -h "NETPROBE" "$f" | grep -v " pos \| stats " | sed "s/^/[$(basename "$f" .log)] /" | head -20
	if grep -q -E "SCRIPT ERROR|Parse Error" "$f"; then
		echo "Erreurs de script dans $(basename "$f") :"; grep -E -A2 "SCRIPT ERROR|Parse Error" "$f" | head -20
	fi
done
if [ -n "$GODOT_BIN" ] && ! grep -q "NETPROBE" "$WORK/host.log"; then
	echo "Aucune ligne NETPROBE : $GODOT_BIN est-il un export de DEBUG ? (la sonde n'existe pas en release)"
fi
python3 "$ROOT/tools/net/verdict.py" $VERDICT_EXTRA "$WORK/host.log" "$(cat "$WORK/host.code")" "$WORK/guest.log" "$(cat "$WORK/guest.code")"
