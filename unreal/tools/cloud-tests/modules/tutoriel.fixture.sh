#!/usr/bin/env bash
# Fixture du module tutoriel : celle des menus (textes, polices, images), puis BSTutorialFixture.h, les JSON propres au
# tutoriel aplatis avec la même règle que BSFlatJsonLoader.
set -euo pipefail
bash "$BS_HERE/modules/menus.fixture.sh"
# Étal et marchand comme en jeu, réglages compris (BSHudWordsTest.cpp)
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages-tutoriel"
python3 - "$BS_REPO" "$BS_OUT/BSTutorialFixture.h" "$BS_OUT/reglages-tutoriel" <<'PY'
import json, os, sys
repo, dst, tuned = sys.argv[1:4]
def flat(p, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"): flat(f"{p}.{k}" if p else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v): flat(f"{p}.{i}" if p else str(i), x, out)
    elif isinstance(v, (bool, int, float)): out.append((p, float(v), None))
    elif isinstance(v, str): out.append((p, 0.0, v))
def c(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
src = {"tutorial.json": "assets/data/tutorial.json", "loot_items.json": os.path.join(tuned, "loot_items.json"), "arena_maps.json": "assets/data/arena_maps.json", "arena_waves.json": "assets/data/arena_waves.json", "card_art.json": os.path.join(tuned, "ui/cards/card_art.json"),
       "etal_objets.json": os.path.join(tuned, "loot_items.json"), "etal_marchand.json": os.path.join(tuned, "events.json")}
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/tutoriel.fixture.sh : ne pas modifier.\n#pragma once\n#include <map>\n#include <string>\n#include <vector>\nnamespace BSTutorialFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\n")
    f.write("inline const std::map<std::string, std::vector<FEntry>>& Files() { static const std::map<std::string, std::vector<FEntry>> M = {\n")
    for n, p in src.items():
        out = []; flat("", json.load(open(os.path.join(repo, p), encoding="utf-8")), out)
        f.write(f"{{{c(n)}, {{\n" + "".join(f"{{{c(k)}, {v!r}f, {c(t) if t is not None else 'nullptr'}}},\n" for k, v, t in out) + "}},\n")
    f.write("}; return M; }\n}\n")
PY
