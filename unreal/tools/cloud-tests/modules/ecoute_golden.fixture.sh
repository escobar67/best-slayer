#!/usr/bin/env bash
# Module ecoute_golden : données des modules heros_commun (héros, feedback.json, hero_controller.json) et audio
# (audio.json), plus BSEcouteJsonFixture.h : tutorial.json aplati avec la même règle que BSFlatJsonLoader.
set -euo pipefail
bash "$BS_HERE/modules/heros_commun.fixture.sh"
bash "$BS_HERE/modules/audio.fixture.sh"
python3 - "$BS_REPO/assets/data/tutorial.json" "$BS_OUT/BSEcouteJsonFixture.h" <<'PY'
import json, sys
src, dst = sys.argv[1], sys.argv[2]
def flat(p, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"): flat(f"{p}.{k}" if p else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v): flat(f"{p}.{i}" if p else str(i), x, out)
    elif isinstance(v, (bool, int, float)): out.append((p, float(v), None))
    elif isinstance(v, str): out.append((p, 0.0, v))
def c(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
out = []
flat("", json.load(open(src, encoding="utf-8")), out)
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/ecoute_golden.fixture.sh : ne pas modifier.\n#pragma once\n#include <vector>\nnamespace BSEcouteJsonFixture {\n")
    f.write("struct FEntry { const char* Key; float Number; const char* Text; };\n")
    f.write("inline const std::vector<FEntry>& Tutorial() { static const std::vector<FEntry> V = {\n")
    f.write("".join(f"{{{c(k)}, {v!r}f, {c(t) if t is not None else 'nullptr'}}},\n" for k, v, t in out))
    f.write("}; return V; }\n}\n")
PY
