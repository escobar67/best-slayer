#!/usr/bin/env bash
# Squelettes, clips et points de surface de tous ceux qui frappent, en texte : poses_coups.sh <dossier>.
# Un fichier est refait dès que le contenu de son modèle ou de l'outil qui l'écrit a changé (empreinte dans <dossier>/.empreintes).
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; repo="$here/../../.."; dest="$1"
mkdir -p "$dest/.empreintes"
# fait <nom> <fichiers sources…> -- <commande…>
fait() {
	local name="$1" from=(); shift
	while [ "$1" != -- ]; do from+=("$1"); shift; done; shift
	local mark="$dest/.empreintes/$name" now; now="$(cat "${from[@]}" | sha256sum)"
	if [ -f "$dest/$name" ] && [ "$(cat "$mark" 2>/dev/null)" = "$now" ]; then return 0; fi
	rm -f "$mark"; "$@"; echo "$now" > "$mark"
}
ouvre() { gunzip -c "$1" > "$2"; }
pose() {
	local name; name="$(basename "$1" .glb)"
	[ -f "$1" ] || return 0
	fait "$name.txt" "$1" "$here/glb_poses.py" -- python3 "$here/glb_poses.py" "$1" "$dest/$name.txt" -
	fait "$name.peau" "$1" "$here/glb_poses.py" "$here/peaux.py" "$here/planches.py" -- python3 "$here/peaux.py" "$1" "$dest/$name.txt" "$dest/$name.peau"
}
for f in "$here"/heros_poses/*.gz; do fait "$(basename "$f" .gz)" "$f" -- ouvre "$f" "$dest/$(basename "$f" .gz)"; done
walls="$repo/unreal/tools/props/wpn_remparts_breche.glb"
fait remparts.txt "$walls" "$here/peaux.py" "$here/planches.py" -- python3 "$here/peaux.py" "$walls" - "$dest/remparts.txt"
for m in faucheur fissureur; do pose "$repo/assets/models/enemies/enm_${m}_tripo_rig.glb"; done
# Modèles propres à Unreal, resculptés ou neufs
for m in tank_tripo_rig tireur_tripo_rig petard_tripo_rig arpenteur bourdon glaneur soigneur_jeu; do pose "$repo/unreal/tools/props/enm_$m.glb"; done
for m in volant; do pose "${ENM_JEU:-/root/.cache/best-slayer}/enm_${m}_jeu.glb"; done
for m in contremaitre_robot mere_crachat_tripo grand_recycleur_tripo astrarique_tripo; do pose "$repo/assets/models/bosses/bos_$m.glb"; done
