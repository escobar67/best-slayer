#!/usr/bin/env bash
# Compile et lance, sans Unreal, les tests de la logique pure avec g++ : combat (BestSlayer.Combat.*), HUD (BestSlayer.Hud.*) et ennemis
# (BestSlayer.Enemies.* : Faucheur, Tireur, Tank, Pétard, orbe du Tireur, règles communes).
# Les tests qui ont besoin du moteur (lecture des JSON par Unreal, composants, acteurs) ne tournent que sur le PC
# (build-and-test.ps1). Les fichiers compilés viennent de modules/*.txt (voir modules/README.md).
# Usage : bash unreal/tools/cloud-tests/run.sh [module...]
# BS_COMME_PC=1 : menus et interface mesurés comme les tests du PC (polices lues par BSTestPaint.h, tous les réglages d'Unreal).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
src="$here/../../BestSlayer/Source/BestSlayer"
out="${TMPDIR:-/tmp}/bs-cloud-tests"
mkdir -p "$out"
export BS_HERE="$here" BS_SRC="$src" BS_OUT="$out" BS_REPO="$(cd "$here/../../.." && pwd)"
# Modules : modules/<nom>.txt (un chemin par ligne, relatif à Source/BestSlayer) et modules/<nom>.fixture.sh facultatif.
# Sans argument : tous les modules ; sinon seulement ceux nommés.
if [ "$#" -gt 0 ]; then names=("$@"); else names=(); for f in "$here"/modules/*.txt; do names+=("$(basename "$f" .txt)"); done; fi
files=()
declare -A seen=()
for m in "${names[@]}"; do
	list="$here/modules/$m.txt"
	[ -f "$list" ] || { echo "Module inconnu : $m" >&2; exit 2; }
	if [ -f "$here/modules/$m.fixture.sh" ]; then bash "$here/modules/$m.fixture.sh"; fi
	while IFS= read -r line || [ -n "$line" ]; do
		line="${line%%#*}"; line="$(echo "$line" | xargs)"
		[ -n "$line" ] || continue
		[ -z "${seen[$line]:-}" ] || continue
		seen[$line]=1
		files+=("$src/$line")
	done < "$list"
done
cat > "$out/main.cpp" <<'CPP'
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "BSTestMacros.h"
int main()
{
	int Passed = 0;
	std::vector<BSCloud::FCase*> Drawing; // tests qui ont dessiné : rejoués en anglais (BSLangueProbe.h)
	const char* Only = std::getenv("BS_SEUL"); // BS_SEUL=Equilibre.Distances : les seuls tests dont le nom contient ce mot
	for (auto& C : BSCloud::Cases())
	{
		if (Only && !std::strstr(C.Name, Only)) { ++Passed; continue; }
		BSCloud::Current() = C.Name;
		const int Before = BSCloud::Failures();
		if (BSCloud::DrewHook()) { BSCloud::DrewHook()() = false; }
		C.Body();
		if (BSCloud::DrewHook() && BSCloud::DrewHook()()) { Drawing.push_back(&C); }
		if (BSCloud::Failures() == Before) { ++Passed; std::printf("ok      %s\n", C.Name); }
		else { std::printf("ÉCHEC   %s\n", C.Name); }
	}
	const int Tongue = Drawing.empty() ? 0 : BSCloud::ReplayHook()(Drawing);
	std::printf("\n%d / %zu tests verts\n", Passed, BSCloud::Cases().size());
	return BSCloud::Failures() + Tongue == 0 ? 0 : 1;
}
CPP
# Un objet par fichier, compilés en parallèle (un processus par cœur)
objs="$(mktemp -d "$out/obj.XXXXXX")"
trap 'rm -rf "$objs"' EXIT
export BS_OBJS="$objs" BS_SHIM="$here/shim"
compile_one() {
	local name; name="$(echo "${1#"$BS_SRC"/}" | tr '/' '_')"
	local opt=""; [ -n "${BS_FAST:-}" ] && grep -qxF "${1#"$BS_SRC"/}" "$BS_FAST" && opt=-O2
	g++ -std=c++20 $opt -Wall -Wextra -Wshadow -Werror -Wno-unused-parameter -DBS_CLOUD_TESTS ${BS_COMME_PC:+-DBS_COMME_PC} \
		-I"$BS_SHIM" -I"$BS_SRC/Public" -I"$BS_SRC/Private/Tests" -I"$BS_OUT" -c "$1" -o "$BS_OBJS/$name.o"
}
export -f compile_one
# Le banc d'équilibrage joue des milliers de combats : ses fichiers, et eux seuls, sont optimisés (dix fois plus vite)
[ -n "${seen[Private/Items/Tests/BSBalanceSimTest.cpp]:-}" ] && export BS_FAST="$here/modules/equilibre.txt"
printf '%s\0' "${files[@]}" "$out/main.cpp" | xargs -0 -n1 -P"$(nproc)" bash -c 'compile_one "$1"' _
# Ordre des objets = ordre des fichiers : l'ordre d'enregistrement des tests ne change pas
link=()
for f in "${files[@]}" "$out/main.cpp"; do link+=("$objs/$(echo "${f#"$src"/}" | tr '/' '_').o"); done
g++ "${link[@]}" -o "$objs/tests"
if [ -n "${BS_GARDE:-}" ]; then cp "$objs/tests" "$BS_GARDE"; fi # garder le programme, pour le relancer sans compiler
"$objs/tests"
