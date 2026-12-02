#!/usr/bin/env bash
# Lance des parties mesurées (tools/balance/partie_mesuree.gd) deux par deux, chacune avec son propre profil joueur.
# Usage : tools/balance/lancer_parties.sh <godot> <dossier de sortie> <héros:graine:jeu>...
#   ex. tools/balance/lancer_parties.sh ~/godot/Godot_v4.7.2-stable_linux.x86_64 /tmp/mesures fantassin:1:habile severe:1:moyen
# Puis : python3 tools/balance/rapport_parties.py <dossier de sortie>
set -euo pipefail
GODOT="$1"; OUT="$2"; shift 2
mkdir -p "$OUT"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
JOBS="${JOBS:-2}"
printf '%s\n' "$@" | xargs -P "$JOBS" -I{} bash -c '
  IFS=: read -r hero seed jeu <<< "{}"
  name="${hero}_${jeu}_${seed}"
  mkdir -p "'"$OUT"'/profil_$name"
  XDG_DATA_HOME="'"$OUT"'/profil_$name" timeout 3600 "'"$GODOT"'" --headless --path "'"$ROOT"'" --fixed-fps 60 \
    --audio-driver Dummy -s res://tools/balance/partie_mesuree.gd -- "$hero" "$seed" "'"$OUT"'/$name.json" "jeu=$jeu" \
    > "'"$OUT"'/$name.log" 2>&1 || echo "échec $name ($?)"
  grep "MESURE fin" "'"$OUT"'/$name.log" || true
'
