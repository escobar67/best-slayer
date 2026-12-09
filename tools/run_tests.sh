#!/usr/bin/env bash
# Script de test unique de Best Slayer (feuille de route, jalon M0) : le même pour la CI GitHub, le cloud et le PC.
# Lance la suite GdUnit4 SANS écran (--headless), comme les sessions de développement : un faux écran avec rendu
# logiciel rend les tests qui affichent des images des centaines de fois plus lents (CI du 2026-12-02 tuée à 50 min).
#
# Usage : tools/run_tests.sh [chemins…]        (défaut : res://tests)
#         tools/run_tests.sh --rapide           (suite rapide : res://tests/unit, ~2 min, ~2 000 cas ; audit AAA
#                                                2026-12-09 constat 26 : la suite complète prend ~20 min en CI)
#   ex.  tools/run_tests.sh res://tests/unit/perf
# Variables : GODOT=<binaire Godot 4.7.2> (sinon `godot` du PATH, sinon téléchargé dans ~/.cache/best-slayer)
#             BS_TEST_LOG=<journal> (défaut : reports/test-log.txt)
# Sortie : échecs puis bilan « Overall Summary » ; code de sortie de GdUnit4 (0 = vert, 100 = échecs).
# Windows : tools\run_tests.bat
set -uo pipefail

GODOT_VERSION="4.7.2"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

find_godot() {
	if [[ -n "${GODOT:-}" ]]; then echo "$GODOT"; return; fi
	if command -v godot >/dev/null 2>&1 && godot --version 2>/dev/null | grep -q "^${GODOT_VERSION}"; then
		command -v godot; return
	fi
	local dir="${HOME}/.cache/best-slayer/godot-${GODOT_VERSION}"
	local bin="${dir}/Godot_v${GODOT_VERSION}-stable_linux.x86_64"
	if [[ ! -x "$bin" ]]; then
		mkdir -p "$dir"
		echo "Téléchargement de Godot ${GODOT_VERSION}…" >&2
		curl -sSfLo "${dir}/godot.zip" \
			"https://github.com/godotengine/godot/releases/download/${GODOT_VERSION}-stable/Godot_v${GODOT_VERSION}-stable_linux.x86_64.zip" \
			&& unzip -qo "${dir}/godot.zip" -d "$dir" && rm -f "${dir}/godot.zip" || { echo "Godot introuvable." >&2; exit 2; }
	fi
	echo "$bin"
}

G="$(find_godot)"
LOG="${BS_TEST_LOG:-reports/test-log.txt}"
mkdir -p "$(dirname "$LOG")"
PATHS=("$@")
[[ ${#PATHS[@]} -eq 0 ]] && PATHS=("res://tests")
# Suite rapide (logique pure, sans scène d'arène) pour itérer ; la CI garde la suite complète.
[[ "${PATHS[0]}" == "--rapide" ]] && PATHS=("res://tests/unit")
ARGS=()
for p in "${PATHS[@]}"; do ARGS+=(-a "$p"); done

# Import (première ouverture : classes globales, ressources) ; sans lui, les scripts qui citent un class_name échouent.
if [[ ! -d .godot/imported ]] || [[ "${BS_FORCE_IMPORT:-0}" == "1" ]]; then
	timeout 900 "$G" --headless --path . --import >/dev/null 2>&1 || true
fi

timeout "${BS_TEST_TIMEOUT:-2400}" "$G" --headless --path . -s -d --remote-debug tcp://127.0.0.1:0 \
	res://addons/gdUnit4/bin/GdUnitCmdTool.gd "${ARGS[@]}" -c --ignoreHeadlessMode 2>&1 \
	| sed -r 's/\x1b\[[0-9;]*[A-Za-z]//g' > "$LOG"
CODE=${PIPESTATUS[0]}

grep -nE " FAILED| ERROR|SCRIPT ERROR|Parse Error" "$LOG" | cut -c1-220 | head -40
# Détail de chaque test en échec (rapport, erreur et suite précédente) : lisible dans le journal de la CI sans l'artefact
# (lignes du moteur entre le début du test et son échec comprises : une erreur dans un signal n'arrête pas le test)
awk '/^Run Test Suite:/ {prev=cur; cur=$0} / STARTED$/ {buf=""; k=0; next} / FAILED/ && !/^Statistics/ {print "---- " $0; print "     (suite précédente : " prev ")"; if (buf != "") printf "%s", buf; n=18; next} n>0 {print "     " $0; n--; next} {if (k < 40) {buf = buf "     | " $0 "\n"; k++}}' "$LOG" | cut -c1-240 | head -300
grep -E "^Overall Summary|^Total execution" "$LOG" | tail -2
if ! grep -q "^Overall Summary" "$LOG"; then
	echo "La suite ne s'est pas terminée (code ${CODE}) : voir ${LOG}" >&2
	[[ $CODE -eq 0 ]] && CODE=1
fi
exit "$CODE"
