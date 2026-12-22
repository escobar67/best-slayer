#!/usr/bin/env bash
# Contrôle au cloud de TOUT le code moteur (Source/BestSlayer) sans Unreal : syntaxe, types, includes manquants, masquages
# (C4456 à C4459 de MSVC), règles d'UHT, noms en double entre .cpp (compilation unity).
# Ce n'est PAS une compilation : les signatures d'Unreal viennent d'en-têtes factices (engine-shim/README.md).
# Usage : bash unreal/tools/cloud-tests/check-engine.sh [dossier Source/BestSlayer d'un autre clone]
#         bash unreal/tools/cloud-tests/check-engine.sh --selftest   (vérifie que le filet attrape les fautes connues)
# Sortie : ERREUR = à corriger avant le PC ; ALERTE = à regarder. Code de retour 1 s'il reste une ERREUR.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
if [ "${1:-}" = "--selftest" ]; then
	# Chaque ligne « ATTENDU: motif » du module piégé doit ressortir dans le rapport : prouve que le filet mord.
	report="$(bash "$0" "$here/engine-shim/selftest")"; miss=0; n=0
	while IFS=: read -r file line rest; do
		n=$((n + 1)); want="${rest##*ATTENDU: }"
		grep -F "$(basename "$file"):$line " <<< "$report" | grep -qF -- "$want" || { echo "MANQUÉ $(basename "$file"):$line $want"; miss=$((miss + 1)); }
	done < <(grep -rn "ATTENDU: " "$here/engine-shim/selftest")
	got="$(grep -oE '(ERREUR|ALERTE) [^ ]+' <<< "$report" | sort -u | wc -l)"
	echo "Autotest : $((n - miss))/$n pièges détectés, $got lignes signalées"
	[ "$miss" -eq 0 ] && [ "$got" -eq "$n" ]; exit
fi
src="$(cd "${1:-$here/../../BestSlayer/Source/BestSlayer}" && pwd)" || exit 2
command -v clang++ > /dev/null && command -v g++ > /dev/null || { echo "clang++ ou g++ manque" >&2; exit 2; }
out="$(mktemp -d "${TMPDIR:-/tmp}/bs-check-engine.XXXXXX")"
trap 'rm -rf "$out"' EXIT
mkdir -p "$out/gen" "$out/log"
python3 -I "$here/mini_uht.py" "$src" "$out/gen" > "$out/uht.txt" || { cat "$out/uht.txt"; echo "mini_uht.py a échoué" >&2; exit 2; }
export BS_FLAGS="-std=c++20 -fsyntax-only -ferror-limit=0 -fno-caret-diagnostics -fno-color-diagnostics -Wno-everything -Wshadow -Wshadow-field-in-constructor -Wshadow-uncaptured-local -Wreturn-type -Wunused-result -Wdeprecated-declarations -Winconsistent-missing-override -Woverloaded-virtual -Wdelete-incomplete -Wuninitialized -Wformat -Wunused-variable -Wswitch -isystem $here/engine-shim -I$out/gen -I$src/Public -I$src/Private -I$src"
export BS_SHIM="$here/engine-shim" BS_OUT="$out" BS_SRC="$src"
# Trois passes : avec le PCH partagé du moteur (comme le PC) ; sans (ce qui ne tient que grâce à lui = include à ajouter) ;
# g++ pour les masquages de membres hérités (Owner, Instigator, Children…), que clang ne voit pas dans les fonctions.
check() {
	local f="$1" log; log="$BS_OUT/log/$(echo "${1#"$BS_SRC"/}" | tr '/' '_')"
	clang++ $BS_FLAGS -include ShimPCH.h -I"$(dirname "$f")" "$f" > "$log.log" 2>&1
	clang++ $BS_FLAGS -I"$(dirname "$f")" "$f" > "$log.nopch" 2>&1
	g++ -std=c++20 -fsyntax-only -Wshadow -fno-diagnostics-show-caret -fdiagnostics-color=never -isystem "$BS_SHIM" -I"$BS_OUT/gen" -I"$BS_SRC/Public" -I"$BS_SRC/Private" -I"$BS_SRC" -include ShimPCH.h -I"$(dirname "$f")" "$f" 2>&1 | grep -F "[-Wshadow" > "$log.gcc"
	return 0
}
export -f check
find "$src" -name '*.cpp' -print0 | xargs -0 -P "$(nproc)" -I{} bash -c 'check "$1"' _ {}
check "$out/gen/uht_check.cpp"
# Compilation unity : tous les .cpp dans une seule unité, tout nom en double entre fichiers sort (en ALERTE, voir README).
find "$src" -name '*.cpp' | LC_ALL=C sort | sed 's/.*/#include "&"/' > "$out/unity.cpp"
dirs="$(find "$src" -name '*.cpp' -printf '-I%h\n' | sort -u)"
clang++ $BS_FLAGS -include ShimPCH.h $dirs "$out/unity.cpp" > "$out/unity.txt" 2>&1
python3 -I "$here/check_engine_report.py" "$src" "$out"
