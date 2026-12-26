#!/usr/bin/env bash
set -euo pipefail
python3 -B "$BS_HERE/../arena/foule/verifier.py"
python3 -B - "$BS_REPO/unreal/BestSlayer/Data" "$BS_OUT/BSRimJsonFixture.h" <<'PY'
import json, os, sys


def flat(node, path, out):
    if isinstance(node, dict) or isinstance(node, list):
        for key, value in node.items() if isinstance(node, dict) else enumerate(node):
            if not str(key).startswith("_doc"):
                flat(value, "{}.{}".format(path, key) if path else str(key), out)
    else:
        out.append((path, node))


rows = []
for name in ("contour_personnages.json", "trophees_elite.json"):
    cells = []
    with open(os.path.join(sys.argv[1], name), encoding="utf-8") as f:
        flat(json.load(f), "", cells)
    for path, value in cells:
        text = isinstance(value, str)
        rows.append('{{TEXT("{}"), TEXT("{}"), {}f, {}}}'.format(name, path, 0.0 if text else float(value), 'TEXT("{}")'.format(value) if text else "nullptr"))
open(sys.argv[2], "w", encoding="utf-8").write(
    "// Généré par modules/horde.fixture.sh : ne pas modifier.\n#pragma once\n#include \"CoreMinimal.h\"\nnamespace BSRimJsonFixture\n{\nstruct FRow { const TCHAR* File; const TCHAR* Key; float Number; const TCHAR* Text; };\ninline const FRow Rows[] = {\n"
    + ",\n".join(rows) + "\n};\n}\n")
PY
