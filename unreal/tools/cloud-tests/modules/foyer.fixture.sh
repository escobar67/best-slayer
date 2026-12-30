#!/usr/bin/env bash
# Module foyer : BSCoreJsonFixture.h (core) et BSFoyerFixture.h, données réglées aplaties + Data/foyer.json tel quel.
set -euo pipefail
bash "$BS_HERE/modules/core.fixture.sh"
rm -rf "$BS_OUT/reglages-foyer"
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages-foyer"
python3 - "$BS_REPO" "$BS_OUT/reglages-foyer" "$BS_OUT/BSFoyerFixture.h" <<'PY'
import json, os, sys
repo, root, dst = sys.argv[1:]
files = ["stats.json", "loot_items.json", "progression.json", "mutators.json", "currencies.json", "arena_waves.json", "arena_maps.json", "enemies.json"]
def flat(prefix, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"): flat(f"{prefix}.{k}" if prefix else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v): flat(f"{prefix}.{i}" if prefix else str(i), x, out)
    elif isinstance(v, bool): out.append((prefix, 1.0 if v else 0.0, None))
    elif isinstance(v, (int, float)): out.append((prefix, float(v), None))
    elif isinstance(v, str): out.append((prefix, 0.0, v))
def c(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/foyer.fixture.sh : ne pas modifier.\n#pragma once\nnamespace BSFoyerFixture {\nstruct FEntry { const char* File; const char* Key; float Number; const char* Text; };\ninline const FEntry Entries[] = {\n")
    for name in files:
        out = []; flat("", json.load(open(os.path.join(root, name), encoding="utf-8")), out)
        f.writelines(f"\t{{{c(name)}, {c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n" for k, n, t in out)
    f.write("};\ninline const char* Hearth() { return\n")
    f.writelines(c(l) + "\n" for l in open(os.path.join(repo, "unreal/BestSlayer/Data/foyer.json"), encoding="utf-8"))
    f.write("; }\n}\n")
PY
