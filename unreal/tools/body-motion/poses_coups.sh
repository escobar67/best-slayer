#!/usr/bin/env bash
# Squelettes et clips de tous ceux qui frappent, en texte : poses_coups.sh <dossier>. Un fichier déjà là n'est pas refait.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; repo="$here/../../.."; dest="$1"
mkdir -p "$dest"
for h in fantassin severe demain_9 breche; do [ -f "$dest/$h.txt" ] || gunzip -c "$here/heros_poses/$h.txt.gz" > "$dest/$h.txt"; done
pose() { [ ! -f "$1" ] || [ -f "$dest/$(basename "$1" .glb).txt" ] || python3 "$here/glb_poses.py" "$1" "$dest/$(basename "$1" .glb).txt" -; }
for m in faucheur tank fissureur tireur petard; do pose "$repo/assets/models/enemies/enm_${m}_tripo_rig.glb"; done
for m in arpenteur bourdon glaneur; do pose "$repo/unreal/tools/props/enm_$m.glb"; done
for m in soigneur volant; do pose "${ENM_JEU:-/root/.cache/best-slayer}/enm_${m}_jeu.glb"; done
for m in contremaitre_robot mere_crachat_tripo grand_recycleur_tripo astrarique_tripo; do pose "$repo/assets/models/bosses/bos_$m.glb"; done
