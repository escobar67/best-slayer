#!/usr/bin/env bash
# Module bestiaire : écrit $BS_OUT/BSBestiaryFixture.h, enemies.json, arena_waves.json et arena_maps.json réglés, clés à points.
set -euo pipefail
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages"
python3 - "$BS_REPO/assets/data" "$BS_OUT/reglages" "$BS_OUT/BSBestiaryFixture.h" <<'PY'
import json, os, sys
def flat(prefix, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"):
                flat(f"{prefix}.{k}" if prefix else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v):
            flat(f"{prefix}.{i}", x, out)
    elif v is not None:
        out[prefix] = v
def row(k, v):
    key = json.dumps(k, ensure_ascii=False)
    return f"\t{{{key}, 0.f, {json.dumps(v, ensure_ascii=False)}}},\n" if isinstance(v, str) else f"\t{{{key}, {float(v)!r}f, nullptr}},\n"
with open(sys.argv[3], "w", encoding="utf-8") as f:
    f.write("// Généré par modules/bestiaire.fixture.sh : ne pas modifier.\n#pragma once\nnamespace BSBestiaryFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\n")
    for name in ("enemies", "arena_waves", "arena_maps"):
        tuned = os.path.join(sys.argv[2], name + ".json")
        for label, path in (("Before", os.path.join(sys.argv[1], name + ".json")), ("After", tuned)):
            if not os.path.exists(path):
                path = os.path.join(sys.argv[1], name + ".json")
            out = {}
            flat("", json.load(open(path, encoding="utf-8")), out)
            f.write(f"inline const FEntry {name}{label}[] = {{\n" + "".join(row(k, v) for k, v in out.items()) + "};\n")
    f.write("}\n")
PY
