#!/usr/bin/env bash
# Module core : écrit $BS_OUT/BSCoreJsonFixture.h, le texte brut des JSON lus par le profil.
# Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
set -euo pipefail
python3 - "$BS_REPO/assets/data" "$BS_OUT/BSCoreJsonFixture.h" <<'PY'
import os, sys
root, dst = sys.argv[1], sys.argv[2]
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/core.fixture.sh depuis assets/data : ne pas modifier.\n#pragma once\n")
    f.write("namespace BSCoreJsonFixture {\nstruct FFile { const char* Name; const char* Text; };\ninline const FFile Files[] = {\n")
    for name in ["meta.json", "progression.json", "arena_waves.json"]:
        text = open(os.path.join(root, name), encoding="utf-8").read()
        f.write(f'\t{{"{name}", R"BSJSON({text})BSJSON"}},\n')
    f.write("};\n}\n")
PY
