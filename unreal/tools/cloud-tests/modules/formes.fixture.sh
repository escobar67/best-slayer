#!/usr/bin/env bash
# Données des effets (module vfx), plus BSFormesFixture.h : Data/formes_armes.json aplati, comme le fait BSFlatJsonLoader.
set -euo pipefail
bash "$BS_HERE/modules/vfx.fixture.sh"
python3 - "$BS_REPO/unreal/BestSlayer/Data/formes_armes.json" "$BS_OUT/BSFormesFixture.h" <<'PY'
import json, sys
def flat(prefix, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"):
                flat(f"{prefix}.{k}" if prefix else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v):
            flat(f"{prefix}.{i}" if prefix else str(i), x, out)
    elif isinstance(v, (bool, int, float)):
        out.append((prefix, float(v), None))
    elif isinstance(v, str):
        out.append((prefix, 0.0, v))
out = []
flat("", json.load(open(sys.argv[1], encoding="utf-8")), out)
c = lambda s: '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'
with open(sys.argv[2], "w", encoding="utf-8") as f:
    f.write("// Généré par modules/formes.fixture.sh : ne pas modifier.\n#pragma once\nnamespace BSFormesFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\ninline constexpr FEntry Entries[] = {\n")
    for k, n, t in out:
        f.write(f"\t{{{c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
    f.write("};\n}\n")
PY
bash "$BS_HERE/modules/items.fixture.sh"
bash "$BS_HERE/modules/heros_reponse.fixture.sh"
