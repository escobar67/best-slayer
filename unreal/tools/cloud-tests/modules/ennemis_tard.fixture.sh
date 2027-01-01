#!/usr/bin/env bash
# Module ennemis_tard : écrit $BS_OUT/BSEnemyTunedFixture.h, enemies.json avant et après Data/reglages, clés à points.
set -euo pipefail
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages"
python3 - "$BS_REPO/assets/data/enemies.json" "$BS_OUT/reglages/enemies.json" "$BS_OUT/BSEnemyTunedFixture.h" <<'PY'
import json, sys
def flat(prefix, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"):
                flat(f"{prefix}.{k}" if prefix else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v):
            flat(f"{prefix}.{i}", x, out)
    else:
        out[prefix] = v
with open(sys.argv[3], "w", encoding="utf-8") as f:
    f.write("// Généré par modules/ennemis_tard.fixture.sh : ne pas modifier.\n#pragma once\nnamespace BSEnemyTunedFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\n")
    for name, path in (("Before", sys.argv[1]), ("After", sys.argv[2])):
        out = {}
        flat("", json.load(open(path, encoding="utf-8")), out)
        f.write(f"inline const FEntry {name}[] = {{\n")
        for k, v in out.items():
            f.write(f"\t{{{json.dumps(k, ensure_ascii=False)}, " + (f"0.f, {json.dumps(v, ensure_ascii=False)}" if isinstance(v, str) else f"{float(v)!r}f, nullptr") + "},\n")
        f.write("};\n")
    f.write("}\n")
PY
