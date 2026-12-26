#!/usr/bin/env bash
# Fixture du module vfx : BSVfxJsonFixture.h, les JSON des effets aplatis comme FBSFlatJson (BSFlatJson.h) :
# clés à points, listes indexées depuis 0, booléens 1/0, textes gardés, clés « _ » ignorées. Même règle que le lecteur
# moteur BSFlatJsonLoader. Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
set -euo pipefail
# feedback_regle.json : feedback.json avec les réglages propres à Unreal (ripostes de boss)
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/vfx_regle"
python3 - "$BS_REPO/assets/data" "$BS_REPO/unreal/BestSlayer/Data/vfx.json" "$BS_OUT/BSVfxJsonFixture.h" "$BS_OUT/vfx_regle/feedback.json" <<'PY'
import json, os, sys
root, vfx, dst = sys.argv[1], sys.argv[2], sys.argv[3]
files = {n: os.path.join(root, n) for n in ["feedback.json", "bosses.json", "enemies.json", "loot_items.json", "arena_waves.json"] + ["heroes/%s.json" % h for h in ("fantassin", "severe", "demain_9", "breche")]}
files["vfx.json"] = vfx
files["feedback_regle.json"] = sys.argv[4]
files["bosses_regle.json"] = os.path.join(os.path.dirname(sys.argv[4]), "bosses.json")
files["loot_items_regle.json"] = os.path.join(os.path.dirname(sys.argv[4]), "loot_items.json")
files["vfx_aaa.json"] = os.path.join(os.path.dirname(vfx), "vfx_aaa.json")
files["depouilles.json"] = os.path.join(os.path.dirname(vfx), "depouilles.json")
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
    f.write("// Généré par modules/vfx.fixture.sh depuis assets/data : ne pas modifier.\n#pragma once\n#include <map>\n#include <string>\n#include <vector>\n")
    f.write("namespace BSVfxJsonFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\n")
    f.write("inline const std::map<std::string, std::vector<FEntry>>& Files() { static const std::map<std::string, std::vector<FEntry>> M = {\n")
    for name, path in files.items():
        out = []
        flat("", json.load(open(path, encoding="utf-8")), out)
        f.write(f"\t{{{c(name)}, {{\n")
        for k, n, t in out:
            f.write(f"\t\t{{{c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
        f.write("\t}},\n")
    f.write("}; return M; }\n}\n")
PY
