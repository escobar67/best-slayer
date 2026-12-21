#!/usr/bin/env bash
# Fixture du module heros_commun : BSHeroJsonFixture.h, les JSON des héros aplatis comme FBSFlatJson (BSFlatJson.h) :
# clés à points, listes indexées depuis 0, booléens 1/0, textes gardés, clés « _ » ignorées. Même règle que le lecteur
# moteur BSFlatJsonLoader. Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
set -euo pipefail
python3 - "$BS_REPO/assets/data" "$BS_OUT/BSHeroJsonFixture.h" <<'PY'
import json, os, sys
root, dst = sys.argv[1], sys.argv[2]
files = ["stats.json", "hero_controller.json", "feedback.json", "loot_items.json"]
files += sorted("heroes/" + f for f in os.listdir(os.path.join(root, "heroes")) if f.endswith(".json"))
def flat(prefix, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"):
                flat(f"{prefix}.{k}" if prefix else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v):
            flat(f"{prefix}.{i}" if prefix else str(i), x, out)
    elif isinstance(v, bool):
        out.append((prefix, 1.0 if v else 0.0, None))
    elif isinstance(v, (int, float)):
        out.append((prefix, float(v), None))
    elif isinstance(v, str):
        out.append((prefix, 0.0, v))
def c(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/heros_commun.fixture.sh depuis assets/data : ne pas modifier.\n#pragma once\n#include <map>\n#include <string>\n#include <vector>\n")
    f.write("namespace BSHeroJsonFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\n")
    f.write("inline const std::map<std::string, std::vector<FEntry>>& Files() { static const std::map<std::string, std::vector<FEntry>> M = {\n")
    for name in files:
        out = []
        flat("", json.load(open(os.path.join(root, name), encoding="utf-8")), out)
        f.write(f"\t{{{c(name)}, {{\n")
        for k, n, t in out:
            f.write(f"\t\t{{{c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
        f.write("\t}},\n")
    f.write("}; return M; }\n}\n")
PY
