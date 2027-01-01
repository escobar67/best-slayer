#!/usr/bin/env bash
# Le contrôle des textes est éprouvé (oublis plantés), puis lancé sur le dépôt : texte en dur, phrase sans anglais, trous différents, « vous ».
# Ensuite BSLangueFixture.h : assets/i18n/en.po, puis les .po d'Unreal, dans l'ordre où BSLangueLoader les lit.
set -euo pipefail
python3 -B "$BS_HERE/../check_textes.py" --autotest
python3 -B "$BS_HERE/../check_textes.py"
python3 -B - "$BS_REPO" "$BS_OUT/BSLangueFixture.h" <<'PY'
import pathlib, sys
repo, dst = pathlib.Path(sys.argv[1]), sys.argv[2]
def c(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
files = [repo / "assets/i18n/en.po"] + sorted((repo / "unreal/BestSlayer/Data/reglages/i18n/en").glob("*.po"))
lines = [l for p in files for l in p.read_text(encoding="utf-8").split("\n") + ["", ""]]
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/langue.fixture.sh : ne pas modifier.\n#pragma once\nnamespace BSLangueFixture {\ninline const char* PoEn() { return\n")
    f.write("\n".join(c(l + "\n") for l in lines) + "; }\n}\n")
PY
