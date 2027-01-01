#!/usr/bin/env bash
# Module arene_mue : écrit $BS_OUT/BSArenaShiftFixture.h, Data/arena_mue.json aplati comme FBSFlatJson.
set -euo pipefail
python3 - "$BS_REPO/unreal/BestSlayer/Data/arena_mue.json" "$BS_OUT/BSArenaShiftFixture.h" <<'PY'
import json, os, sys
src, dst = sys.argv[1], sys.argv[2]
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
out = []
flat("", json.load(open(src, encoding="utf-8")), out)
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/arene_mue.fixture.sh depuis Data/arena_mue.json : ne pas modifier.\n#pragma once\n")
    f.write("namespace BSArenaShiftFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\ninline const FEntry Entries[] = {\n")
    for k, n, t in out:
        f.write(f"\t{{{c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
    f.write("};\n}\n")
PY
