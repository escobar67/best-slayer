#!/usr/bin/env bash
set -euo pipefail
python3 -B "$BS_HERE/../arena/foule/verifier.py"
python3 -B - "$BS_REPO/unreal/BestSlayer/Data/contour_personnages.json" "$BS_OUT/BSRimJsonFixture.h" <<'PY'
import json, sys
rows = []
for place, look in json.load(open(sys.argv[1], encoding="utf-8"))["arenes"].items():
    for key, value in look.items():
        path = "arenes.{}.{}".format(place, key)
        rows.append('{{TEXT("{}"), {}f, {}}}'.format(path, 0.0 if isinstance(value, str) else float(value), 'TEXT("{}")'.format(value) if isinstance(value, str) else "nullptr"))
open(sys.argv[2], "w", encoding="utf-8").write(
    "// Généré par modules/horde.fixture.sh : ne pas modifier.\n#pragma once\n#include \"CoreMinimal.h\"\nnamespace BSRimJsonFixture\n{\nstruct FRow { const TCHAR* Key; float Number; const TCHAR* Text; };\ninline const FRow Rows[] = {\n"
    + ",\n".join(rows) + "\n};\n}\n")
PY
