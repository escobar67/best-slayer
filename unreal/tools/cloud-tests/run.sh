#!/usr/bin/env bash
# Compile et lance, sans Unreal, les tests de la logique pure du combat et du HUD (BestSlayer.Combat.*, BestSlayer.Hud.*) avec g++.
# Les tests qui ont besoin du moteur (lecture des JSON, composant) ne tournent que sur le PC (build-and-test.ps1).
# Usage : bash unreal/tools/cloud-tests/run.sh
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
src="$here/../../BestSlayer/Source/BestSlayer"
out="${TMPDIR:-/tmp}/bs-cloud-tests"
mkdir -p "$out"
cat > "$out/main.cpp" <<'CPP'
#include <cstdio>
#include "BSTestMacros.h"
int main()
{
	int Passed = 0;
	for (auto& C : BSCloud::Cases())
	{
		BSCloud::Current() = C.Name;
		const int Before = BSCloud::Failures();
		C.Body();
		if (BSCloud::Failures() == Before) { ++Passed; std::printf("ok      %s\n", C.Name); }
		else { std::printf("ÉCHEC   %s\n", C.Name); }
	}
	std::printf("\n%d / %zu tests verts\n", Passed, BSCloud::Cases().size());
	return BSCloud::Failures() == 0 ? 0 : 1;
}
CPP
g++ -std=c++20 -Wall -Wextra -Wno-unused-parameter -DBS_CLOUD_TESTS \
	-I"$here/shim" -I"$src/Public" -I"$src/Private/Tests" \
	"$src/Private/Combat/BSCombatMath.cpp" "$src/Private/Combat/BSAttackRunner.cpp" \
	"$src/Private/Combat/BSDashModel.cpp" "$src/Private/Combat/BSFeedbackModels.cpp" \
	"$src/Private/Combat/BSHitGeometry.cpp" "$src/Private/Combat/BSHeroCombat.cpp" \
	"$src/Private/UI/BSHudModels.cpp" "$src/Private/UI/BSOfferModels.cpp" \
	"$src/Private/Tests/BSCombatTest.cpp" "$src/Private/Tests/BSHudTest.cpp" "$out/main.cpp" -o "$out/tests"
"$out/tests"
