#!/usr/bin/env bash
# Compile et lance, sans Unreal, les tests de la logique pure avec g++ : combat (BestSlayer.Combat.*), HUD (BestSlayer.Hud.*) et ennemis
# (BestSlayer.Enemies.* : Faucheur, Tireur, Tank, Pétard, orbe du Tireur, règles communes).
# Les tests qui ont besoin du moteur (lecture des JSON par Unreal, composants, acteurs) ne tournent que sur le PC
# (build-and-test.ps1). Les tests des ennemis lisent assets/data/enemies.json via BSEnemyJsonFixture.h, généré ici.
# Usage : bash unreal/tools/cloud-tests/run.sh
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
src="$here/../../BestSlayer/Source/BestSlayer"
out="${TMPDIR:-/tmp}/bs-cloud-tests"
mkdir -p "$out"
data="$here/../../../assets/data/enemies.json"
# Valeurs de enemies.json pour les tests des ennemis, avec la règle du lecteur Unreal : nombres simples, et listes
# de nombres aplaties en « <clé>_<index> » (FBSGameDataLoader > ReadFlatNumberArrays).
python3 - "$data" "$out/BSEnemyJsonFixture.h" <<'PY'
import json, sys
src, dst = sys.argv[1], sys.argv[2]
d = json.load(open(src, encoding="utf-8"))
def num(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)
types, root = {}, {}
for k, v in d.items():
    if num(v) and not k.startswith("_"):
        root[k] = float(v)
for k, v in d.get("ai", {}).items():
    if num(v) and not k.startswith("_"):
        root[k] = float(v)
for t, fiche in d["types"].items():
    for k, v in fiche.items():
        if k.startswith("_"):
            continue
        if num(v):
            types[f"{t}.{k}"] = float(v)
        elif isinstance(v, list):
            for i, x in enumerate(v):
                if num(x):
                    types[f"{t}.{k}_{i}"] = float(x)
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par run.sh depuis assets/data/enemies.json : ne pas modifier.\n#pragma once\n#include <map>\n#include <set>\n#include <string>\n")
    f.write("namespace BSEnemyJsonFixture {\n")
    f.write("inline const std::map<std::string, float>& Types() { static const std::map<std::string, float> M = {\n")
    f.writelines(f'\t{{"{k}", {v!r}f}},\n' for k, v in sorted(types.items()))
    f.write("}; return M; }\n")
    f.write("inline const std::map<std::string, float>& Root() { static const std::map<std::string, float> M = {\n")
    f.writelines(f'\t{{"{k}", {v!r}f}},\n' for k, v in sorted(root.items()))
    f.write("}; return M; }\n")
    f.write("inline const std::set<std::string>& TypeIds() { static const std::set<std::string> S = {")
    f.write(", ".join(f'"{t}"' for t in sorted(d["types"])))
    f.write("}; return S; }\n}\n")
PY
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
g++ -std=c++20 -Wall -Wextra -Wshadow -Werror -Wno-unused-parameter -DBS_CLOUD_TESTS \
	-I"$here/shim" -I"$src/Public" -I"$src/Private/Tests" -I"$out" \
	"$src/Private/Combat/BSCombatMath.cpp" "$src/Private/Combat/BSAttackRunner.cpp" \
	"$src/Private/Combat/BSDashModel.cpp" "$src/Private/Combat/BSFeedbackModels.cpp" \
	"$src/Private/Combat/BSHitGeometry.cpp" "$src/Private/Combat/BSHeroCombat.cpp" \
	"$src/Private/Enemies/BSEnemyRules.cpp" "$src/Private/Enemies/BSEnemyBrains.cpp" \
	"$src/Private/UI/BSHudModels.cpp" "$src/Private/UI/BSOfferModels.cpp" "$src/Private/Presentation/BSClipRules.cpp" \
	"$src/Private/Tests/BSCombatTest.cpp" "$src/Private/Tests/BSEnemyRulesTest.cpp" "$src/Private/Tests/BSEnemyBrainsTest.cpp" \
	"$src/Private/Tests/BSHudTest.cpp" "$src/Private/Tests/BSClipRulesTest.cpp" "$out/main.cpp" -o "$out/tests"
"$out/tests"
