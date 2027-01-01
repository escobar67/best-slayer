#!/usr/bin/env bash
# Module items : écrit $BS_OUT/BSItemsJsonFixture.h, les JSON utiles aplatis comme FBSFlatJson (clés à
# points, listes indexées depuis 0, booléens 1/0, clés « _ » ignorées). Même règle que BSFlatJsonLoader.
# Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
# Les mêmes fichiers, réglages d'Unreal posés, sont sous « reglages/<nom>.json ».
set -euo pipefail
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages"
python3 - "$BS_REPO/assets/data" "$BS_OUT/BSItemsJsonFixture.h" "$BS_OUT/reglages" <<'PY'
import json, os, sys
root, dst, tuned = sys.argv[1:4]
files = ["loot_items.json", "forge.json", "stats.json", "currencies.json", "progression.json"]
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
    f.write("// Généré par modules/items.fixture.sh depuis assets/data : ne pas modifier.\n#pragma once\n")
    f.write("namespace BSItemsJsonFixture {\nstruct FEntry { const char* File; const char* Key; float Number; const char* Text; };\n")
    f.write("inline const FEntry Entries[] = {\n")
    for name in files + ["reglages/" + n for n in files]:
        out = []
        path = os.path.join(tuned, name[9:]) if name.startswith("reglages/") else os.path.join(root, name)
        flat("", json.load(open(path, encoding="utf-8")), out)
        for k, n, t in out:
            f.write(f"\t{{{c(name)}, {c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
    f.write("};\n}\n")
PY
