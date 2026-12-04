#!/usr/bin/env bash
# Build alpha pour testeurs (2026-11-16 ; Linux, contrôle du pck et vérification réseau depuis l'alpha coop 0.2.0 du
# 2026-11-22). Procédure complète : design/multijoueur/deploiement.md.
# Usage : GODOT=/chemin/vers/godot tools/release/build_alpha.sh [--verif] [--musique-test]
#   1. Recopie « version.build » d'assets/data/alpha.json dans les propriétés de l'exe Windows (export_presets.cfg).
#   2. Exporte en release les presets « Windows Desktop » (build/BestSlayer.exe) et « Linux » (build/BestSlayer.x86_64),
#      pck intégré, puis contrôle chaque pck (tools/release/check_pck.py : données, fr.po et src/net/ présents ; tests,
#      outils, musique sous droits et sources brutes absents). Une erreur d'export ou un pck non conforme arrête tout.
#   3. Crée build/BestSlayer-alpha-<version>-b<build>-windows.zip (exe + README-testeurs.txt en CRLF, attributs DOS : l'outil
#      d'extraction de Windows l'ouvre sans erreur), le zip Linux (binaire exécutable + notice), build/SHA256SUMS.txt et
#      build/notes-github.md (texte de la GitHub Release).
#   --verif : exporte aussi le preset « Linux » en DEBUG (build/verif/BestSlayer-debug.x86_64 : même pck, mais la sonde
#      NETPROBE du harnais n'existe qu'en debug), lance dessus le harnais réseau (connect 10, match 30), puis le contrôle
#      réseau du build RELEASE (tools/release/smoke_net_release.py : hôte et invité réels, trafic de partie mesuré).
#   --musique-test : BUILD DE TEST SEULEMENT (amis, page itch.io protégée par mot de passe ; retour du test du
#      2026-11-22). Pose le morceau local sous droits (MUSIQUE_TEST, par défaut assets/audio/music/_local/override.mp3)
#      À CÔTÉ de l'exécutable dans les deux zips, sous le nom d'audio.json > music > test_track_file : le jeu le joue en
#      boucle à la place de la musique adaptative. Le pck n'en contient rien (check_pck.py le vérifie toujours) ; jamais
#      pour une build publique. Les zips portent alors le suffixe « -musique-test » (publish_itch.sh demande une option
#      exprès pour les envoyer).
# build/ est ignoré par Git : rien n'est commité.
set -euo pipefail
cd "$(dirname "$0")/../.."
GODOT="${GODOT:-godot}"
VERIF=0
TEST_MUSIC=0
PRIVATE_AUDIO=""
for a in "$@"; do
	case "$a" in
		--verif) VERIF=1;;
		--musique-test) TEST_MUSIC=1;;
		--audio-prive=*) PRIVATE_AUDIO="${a#--audio-prive=}";;
		*) echo "Option inconnue : $a (« --verif », « --musique-test » et « --audio-prive=<dossier> » existent)"; exit 2;;
	esac
done
if [ -n "$PRIVATE_AUDIO" ] && [ ! -d "$PRIVATE_AUDIO/music" ]; then
	echo "--audio-prive : $PRIVATE_AUDIO/music introuvable (attendu : le dossier tools/audio/SFX/.integration du PC)"; exit 2
fi
TEST_MUSIC_SRC="${MUSIQUE_TEST:-assets/audio/music/_local/override.mp3}"
TEST_MUSIC_NAME=$(python3 -I -c 'import json;print(json.load(open("assets/data/audio.json"))["music"]["test_track_file"])')
if [ "$TEST_MUSIC" = "1" ] && [ ! -s "$TEST_MUSIC_SRC" ]; then
	echo "--musique-test : morceau introuvable ($TEST_MUSIC_SRC) ; MUSIQUE_TEST=/chemin/vers/morceau.mp3 pour en donner un"
	exit 2
fi
if [ "$TEST_MUSIC" = "1" ] && { [ -z "$TEST_MUSIC_NAME" ] || [ "$(basename "$TEST_MUSIC_NAME")" != "$TEST_MUSIC_NAME" ]; }; then
	echo "--musique-test : audio.json > music > test_track_file doit être un nom de fichier (vide ou dossier : le jeu ne le lirait pas)"
	exit 2
fi

read -r VERSION BUILD < <(python3 -I -c 'import json;d=json.load(open("assets/data/alpha.json"));print(d["version"],d["build"])')
DATA=$(python3 -I -c 'import json;print(json.load(open("assets/data/data_manifest.json"))["data_version"])')
PORT=$(python3 -I -c 'import json;print(json.load(open("assets/data/net.json"))["port"])')
LABEL="${VERSION} (build ${BUILD}, données v${DATA})"
NAME="BestSlayer-alpha-${VERSION}-b${BUILD}"
[ "$TEST_MUSIC" = "1" ] && NAME="${NAME}-musique-test"   # jamais confondu avec la build publique
[ -n "$PRIVATE_AUDIO" ] && NAME="${NAME}-prive"            # idem : musiques sous droits non acquis à côté de l'exe

# 1. Version de l'exe Windows (Propriétés > Détails) = version.build d'alpha.json
python3 -I - "${VERSION}.${BUILD}" <<'PY'
import re, sys
v = sys.argv[1]
p = "export_presets.cfg"
s = open(p, encoding="utf-8").read()
n = re.sub(r'application/(file|product)_version="[^"]*"', lambda m: 'application/%s_version="%s"' % (m.group(1), v), s)
if n != s:
    open(p, "w", encoding="utf-8").write(n)
    print("export_presets.cfg : version de l'exe passée à " + v + " (à commiter avec alpha.json)")
PY

export_preset() {   # export_preset <release|debug> <preset> <sortie>
	local mode="$1" preset="$2" out="$3" log
	log="build/export-$(echo "$preset" | tr ' A-Z' '-a-z')-$mode.log"
	rm -f "$out"
	"$GODOT" --headless --path . "--export-$mode" "$preset" "$out" > "$log" 2>&1 || { tail -30 "$log"; exit 1; }
	sed 's/\x1b\[[0-9;]*m//g' "$log" | grep -E "^(USER )?(ERROR|WARNING)" | sort -u | sed "s/^/[$preset $mode] /" || true
	if sed 's/\x1b\[[0-9;]*m//g' "$log" | grep -q -E "^(USER )?ERROR"; then
		echo "Erreur pendant l'export « $preset » ($mode) : voir $log"; exit 1
	fi
	test -s "$out"
}

zip_dir() {   # zip_dir <zip> <dossier> <nom du dossier dans le zip> <windows|linux>
	python3 -I - "$@" <<'PY'
import os, sys, time, zipfile
out, stage, name, kind = sys.argv[1:5]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    files = sorted(os.path.relpath(os.path.join(d, f), stage).replace(os.sep, "/")
                   for d, _, fs in os.walk(stage) for f in fs)   # sous-dossiers compris (audio-prive/)
    for f in files:
        path = os.path.join(stage, f)
        info = zipfile.ZipInfo(f"{name}/{f}", time.localtime()[:6])
        info.compress_type = zipfile.ZIP_DEFLATED
        if kind == "windows":
            info.create_system = 0          # MS-DOS
            info.external_attr = 0x20       # attribut « archive », rien d'autre
        else:
            info.create_system = 3          # Unix : le binaire garde son droit d'exécution
            info.external_attr = (0o100755 if os.access(path, os.X_OK) else 0o100644) << 16
        info.file_size = os.path.getsize(path)   # ZIP64 seulement au-delà de 4 Go (zip classique sinon)
        with open(path, "rb") as src, z.open(info, "w") as dst:
            while chunk := src.read(1 << 20):
                dst.write(chunk)
PY
}

mkdir -p build
rm -f build/"${NAME}"-*.zip build/SHA256SUMS.txt
# 2. Exports release + contrôle des pck
export_preset release "Windows Desktop" build/BestSlayer.exe
python3 -I tools/release/check_pck.py build/BestSlayer.exe
export_preset release "Linux" build/BestSlayer.x86_64
python3 -I tools/release/check_pck.py build/BestSlayer.x86_64

# 3. Zips (notice : {VERSION} et {PORT} remplacés ; CRLF pour le Bloc-notes de Windows)
STAGE="build/stage"
rm -rf "$STAGE" && mkdir -p "$STAGE/windows" "$STAGE/linux"
cp build/BestSlayer.exe "$STAGE/windows/"
sed -e "s/{VERSION}/${LABEL}/g" -e "s/{PORT}/${PORT}/g" tools/release/README-testeurs.txt | sed 's/\r$//; s/$/\r/' \
	> "$STAGE/windows/README-testeurs.txt"
cp build/BestSlayer.x86_64 "$STAGE/linux/" && chmod 755 "$STAGE/linux/BestSlayer.x86_64"
sed -e "s/{VERSION}/${LABEL}/g" -e "s/{PORT}/${PORT}/g" tools/release/README-testeurs.txt | sed 's/\r$//' \
	> "$STAGE/linux/README-testeurs.txt"
if [ "$TEST_MUSIC" = "1" ]; then   # build de test : morceau sous droits à côté de l'exe, jamais dans le pck
	cp "$TEST_MUSIC_SRC" "$STAGE/windows/$TEST_MUSIC_NAME"
	cp "$TEST_MUSIC_SRC" "$STAGE/linux/$TEST_MUSIC_NAME"
	echo "Build de TEST : $TEST_MUSIC_NAME ajouté aux zips (à ne jamais publier)"
fi
if [ -n "$PRIVATE_AUDIO" ]; then   # build privée : dossier audio-prive/ à côté de l'exe (AudioService.local_wav)
	for os_dir in windows linux; do
		mkdir -p "$STAGE/$os_dir/audio-prive"
		cp -r "$PRIVATE_AUDIO/music" "$STAGE/$os_dir/audio-prive/"
		[ -d "$PRIVATE_AUDIO/sfx" ] && cp -r "$PRIVATE_AUDIO/sfx" "$STAGE/$os_dir/audio-prive/"
	done
	echo "Build PRIVÉE : audio-prive/ ajouté aux zips (page itch.io protégée par mot de passe seulement)"
fi
zip_dir "build/${NAME}-windows.zip" "$STAGE/windows" "$NAME" windows
zip_dir "build/${NAME}-linux.zip" "$STAGE/linux" "$NAME" linux
rm -rf "$STAGE"
(cd build && sha256sum "${NAME}-windows.zip" "${NAME}-linux.zip" > SHA256SUMS.txt)
# Notes de la GitHub Release (à coller, ou gh release create --notes-file build/notes-github.md)
cat > build/notes-github.md <<EOF
**Alpha coop en ligne ${VERSION}, build ${BUILD} (données v${DATA})** : pré-version pour amis testeurs.

**Windows 10/11 (64 bits)** : télécharger \`${NAME}-windows.zip\`, clic droit > « Extraire tout », lancer \`BestSlayer.exe\`,
lire \`README-testeurs.txt\` (section 3 : héberger, rejoindre, UPnP, Tailscale). \`${NAME}-linux.zip\` : même jeu, Linux x86_64.

**Tous les joueurs doivent avoir ce build** : l'hôte refuse une autre version ou d'autres données.

SHA-256 :
\`\`\`
$(cat build/SHA256SUMS.txt)
\`\`\`
Bug : bouton « Signaler un bug » de l'écran titre (version déjà remplie). Procédure : \`design/multijoueur/deploiement.md\`.
EOF

if [ "$VERIF" = "1" ]; then
	mkdir -p build/verif
	export_preset debug "Linux" build/verif/BestSlayer-debug.x86_64
	GODOT_BIN=build/verif/BestSlayer-debug.x86_64 tools/net/run_two.sh connect 10
	GODOT_BIN=build/verif/BestSlayer-debug.x86_64 tools/net/run_two.sh match 30
	python3 -I tools/release/smoke_net_release.py build/BestSlayer.x86_64 40
fi

ls -l build/BestSlayer.exe build/BestSlayer.x86_64 build/"${NAME}"-*.zip
cat build/SHA256SUMS.txt
echo "ZIP build/${NAME}-windows.zip — ${LABEL}"
