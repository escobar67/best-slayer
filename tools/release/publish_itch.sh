#!/usr/bin/env bash
# Publication de l'alpha sur itch.io (2026-11-22, alpha coop 0.2.0) : envoie le zip Windows du build courant sur la page
# itch.io à accès restreint avec butler, l'outil officiel d'itch.io. Étapes uniques (compte, page, clé) et texte de la
# page : design/multijoueur/deploiement.md.
# Usage (Git Bash sous Windows, ou terminal Linux / macOS), depuis le dossier du projet :
#   export BUTLER_API_KEY=...            (clé API itch.io ; jamais dans un fichier du dépôt)
#   ITCH_USER=<utilisateur itch.io> tools/release/publish_itch.sh [--dry-run]
# Variables : ITCH_USER (obligatoire), ITCH_GAME (adresse de la page, « best-slayer » par défaut), ITCH_CHANNEL
#   (« windows-alpha » par défaut : itch.io en déduit la plateforme Windows), ITCH_ZIP (zip à envoyer ; par défaut
#   build/BestSlayer-alpha-<version>-b<build>-windows.zip, d'après assets/data/alpha.json).
# --dry-run : affiche ce qui serait envoyé, sans rien télécharger ni envoyer.
# --avec-musique-test : permet d'envoyer un zip de test qui contient le morceau sous droits (build_alpha.sh
#   --musique-test) ; sans elle, un tel zip est refusé. Seulement vers une page itch.io « Restricted » (mot de passe).
# butler est téléchargé à chaque lancement depuis broth.itch.zone (site officiel d'itch.io) dans build/butler/ (ignoré
# par Git). La clé n'est lue que dans BUTLER_API_KEY, que butler lit lui-même : elle n'est ni affichée ni écrite.
set -euo pipefail
cd "$(dirname "$0")/../.."
DRY=0
TEST_MUSIC_OK=0
for a in "$@"; do
	case "$a" in
		--dry-run) DRY=1;;
		--avec-musique-test) TEST_MUSIC_OK=1;;
		*) echo "Option inconnue : $a (« --dry-run » et « --avec-musique-test » existent)"; exit 2;;
	esac
done

# Version lue sans Python (Git Bash n'en a pas toujours)
VERSION=$(grep -o '"version": *"[^"]*"' assets/data/alpha.json | head -1 | sed 's/.*"\([^"]*\)"$/\1/')
BUILD=$(grep -o '"build": *[0-9]*' assets/data/alpha.json | head -1 | grep -o '[0-9]*$')
[ -n "$VERSION" ] && [ -n "$BUILD" ] || { echo "Version illisible dans assets/data/alpha.json"; exit 1; }
USERVERSION="${VERSION}-b${BUILD}"
ZIP="${ITCH_ZIP:-build/BestSlayer-alpha-${VERSION}-b${BUILD}-windows.zip}"
ITCH_GAME="${ITCH_GAME:-best-slayer}"
ITCH_CHANNEL="${ITCH_CHANNEL:-windows-alpha}"

if [ -z "${ITCH_USER:-}" ]; then
	echo "ITCH_USER manque : ton nom d'utilisateur itch.io (celui de https://<utilisateur>.itch.io)."; exit 1
fi
if [ ! -s "$ZIP" ]; then
	echo "Zip introuvable : $ZIP (lance d'abord tools/release/build_alpha.sh, ou donne ITCH_ZIP=<chemin du zip>)"; exit 1
fi
NAME="$(basename "$ZIP")"
# Zip de test avec le morceau sous droits (build_alpha.sh --musique-test) : seulement sur demande expresse
TEST_TRACK=$(grep -o '"test_track_file": *"[^"]*"' assets/data/audio.json | head -1 | sed 's/.*"\([^"]*\)"$/\1/')
if [[ "$NAME" == *-musique-test* ]] || { [ -n "$TEST_TRACK" ] && unzip -l "$ZIP" 2>/dev/null | grep -q "/${TEST_TRACK}\$"; }; then
	if [ "$TEST_MUSIC_OK" != "1" ]; then
		echo "$NAME contient $TEST_TRACK (musique sous droits, build de test) : refusé. Pour une page Restricted entre"
		echo "testeurs seulement : relance avec --avec-musique-test."
		exit 1
	fi
	echo "ATTENTION : $NAME contient $TEST_TRACK (musique sous droits). La page doit rester « Restricted »."
fi
if [ -f build/SHA256SUMS.txt ] && grep -q " ${NAME}\$" build/SHA256SUMS.txt; then
	EXPECTED=$(grep " ${NAME}\$" build/SHA256SUMS.txt | cut -d' ' -f1)
	ACTUAL=$(sha256sum "$ZIP" | cut -d' ' -f1)
	[ "$EXPECTED" = "$ACTUAL" ] || { echo "SHA-256 du zip différent de build/SHA256SUMS.txt : zip abîmé ou remplacé"; exit 1; }
	echo "SHA-256 vérifié : $ACTUAL"
fi
TARGET="${ITCH_USER}/${ITCH_GAME}:${ITCH_CHANNEL}"
echo "Envoi de $ZIP vers $TARGET (version $USERVERSION)"
if [ "$DRY" = "1" ]; then
	echo "(--dry-run : rien n'est téléchargé ni envoyé)"; exit 0
fi
if [ -z "${BUTLER_API_KEY:-}" ]; then
	echo "BUTLER_API_KEY manque : crée une clé sur https://itch.io/user/settings/api-keys puis « export BUTLER_API_KEY=... »"
	exit 1
fi

case "$(uname -s)" in
	Linux*) CHANNEL=linux-amd64; EXE=butler;;
	Darwin*) CHANNEL=darwin-amd64; EXE=butler;;
	MINGW*|MSYS*|CYGWIN*) CHANNEL=windows-amd64; EXE=butler.exe;;
	*) echo "Système non prévu : $(uname -s)"; exit 1;;
esac
DIR="build/butler/$CHANNEL"
rm -rf "$DIR" && mkdir -p "$DIR"
curl -fL --retry 3 -o "$DIR/butler.zip" "https://broth.itch.zone/butler/$CHANNEL/LATEST/archive/default"
if command -v unzip > /dev/null; then
	unzip -q -o "$DIR/butler.zip" -d "$DIR"
else
	powershell.exe -NoProfile -Command "Expand-Archive -Force -Path '$DIR/butler.zip' -DestinationPath '$DIR'"
fi
chmod +x "$DIR/$EXE" 2> /dev/null || true
"$DIR/$EXE" -V
"$DIR/$EXE" push "$ZIP" "$TARGET" --userversion "$USERVERSION"
"$DIR/$EXE" status "${ITCH_USER}/${ITCH_GAME}"
echo "Envoyé. Page : https://${ITCH_USER}.itch.io/${ITCH_GAME} (itch.io traite le build quelques minutes)."
