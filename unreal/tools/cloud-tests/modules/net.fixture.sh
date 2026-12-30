#!/usr/bin/env bash
# Fixture du module net : BSNetJsonFixture.h, les JSON lus par le réseau aplatis comme FBSFlatJson (même règle que
# heros_commun.fixture.sh). Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
set -euo pipefail
python3 - "$BS_REPO/assets/data" "$BS_OUT/BSNetJsonFixture.h" "$BS_REPO/unreal/BestSlayer/Data" <<'PY'
import json, os, sys
root, dst = sys.argv[1], sys.argv[2]
files = ["net.json", "arena_maps.json", "arena_waves.json", "hud.json", "coop.json", "mutators.json"]
own = {"coop.json": sys.argv[3], "mutators.json": os.path.join(sys.argv[3], "reglages")}  # réglages propres à Unreal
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
    f.write("// Généré par modules/net.fixture.sh depuis assets/data : ne pas modifier.\n#pragma once\n#include <map>\n#include <string>\n#include <vector>\n")
    f.write("namespace BSNetJsonFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\n")
    f.write("inline const std::map<std::string, std::vector<FEntry>>& Files() { static const std::map<std::string, std::vector<FEntry>> M = {\n")
    for name in files:
        out = []
        flat("", json.load(open(os.path.join(own.get(name, root), name), encoding="utf-8")), out)
        f.write(f"\t{{{c(name)}, {{\n")
        for k, n, t in out:
            f.write(f"\t\t{{{c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
        f.write("\t}},\n")
    f.write("}; return M; }\n}\n")
PY
