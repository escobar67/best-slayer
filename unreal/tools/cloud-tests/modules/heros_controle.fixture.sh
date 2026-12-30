#!/usr/bin/env bash
# Fixture du module heros_controle : les JSON des héros aplatis (heros_commun.fixture.sh),
# et BSClothFixture.h : Data/etoffes.json (Unreal seulement) aplati de la même façon.
set -euo pipefail
bash "$BS_HERE/modules/heros_commun.fixture.sh"
python3 - "$BS_REPO/unreal/BestSlayer/Data/etoffes.json" "$BS_OUT/BSClothFixture.h" <<'PY'
import json, sys
out = []
def flat(prefix, v):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"):
                flat(f"{prefix}.{k}" if prefix else k, x)
    elif isinstance(v, list):
        for i, x in enumerate(v):
            flat(f"{prefix}.{i}", x)
    elif isinstance(v, str):
        out.append(f"\tOut.AddText({json.dumps(prefix)}, {json.dumps(v)});\n")
    else:
        out.append(f"\tOut.AddNumber({json.dumps(prefix)}, {float(v)!r}f);\n")
flat("", json.load(open(sys.argv[1], encoding="utf-8")))
with open(sys.argv[2], "w", encoding="utf-8") as f:
    f.write("// Généré par modules/heros_controle.fixture.sh : ne pas modifier.\n#pragma once\n#include \"Hero/Common/BSFlatJson.h\"\n")
    f.write("namespace BSClothFixture {\ninline void Fill(FBSFlatJson& Out) {\n" + "".join(out) + "}\n}\n")
PY
