#!/usr/bin/env bash
# Fixture du module pvp : BSPvpJsonFixture.h, pvp.json, arena_debordement.json, arena_waves.json, enemies.json, hud.json et progression.json aplatis comme les lit
# FBSPvpJsonNumbers côté moteur : clés à points (objets et listes indexées depuis 0), booléens 1/0, textes gardés,
# clés « _ » ignorées, ordre du fichier gardé (Children). Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
set -euo pipefail
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages-pvp"
python3 - "$BS_REPO/assets/data" "$BS_OUT/BSPvpJsonFixture.h" "$BS_OUT/reglages-pvp" <<'PY'
import json, os, sys
root, dst, tuned = sys.argv[1:4]
files = ["pvp.json", "arena_debordement.json", "arena_waves.json", "enemies.json", "hud.json", "progression.json", "pvp_items.json"] + [f"heroes/{h}.json" for h in ("fantassin", "severe", "demain_9", "breche")]
reglages = ["reglages/pvp.json", "reglages/pvp_items.json", "reglages/hud.json"] + [f"reglages/heroes/{h}.json" for h in ("fantassin", "severe", "demain_9", "breche")]  # tels que le jeu Unreal les lit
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
    return json.dumps(s, ensure_ascii=False)
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/pvp.fixture.sh depuis assets/data : ne pas modifier.\n#pragma once\n#include <map>\n#include <string>\n#include <vector>\n")
    f.write("namespace BSPvpJsonFixture {\nstruct FEntry { const char* Key; double Number; const char* Text; };\n")
    f.write("inline const std::map<std::string, std::vector<FEntry>>& Files() { static const std::map<std::string, std::vector<FEntry>> M = {\n")
    for name in files + ["pvp_fin.json", "pvp_forge.json", "vfx_aaa.json"] + reglages:
        out = []
        base = root if name in files else os.path.join(root, "../../unreal/BestSlayer/Data")  # réglages propres à Unreal
        path = os.path.join(tuned, name[len("reglages/"):]) if name in reglages else os.path.join(base, name)
        flat("", json.load(open(path, encoding="utf-8")), out)
        f.write(f"\t{{{c(name)}, {{\n")
        for k, n, t in out:
            f.write(f"\t\t{{{c(k)}, {n!r}, {c(t) if t is not None else 'nullptr'}}},\n")
        f.write("\t}},\n")
    f.write("}; return M; }\n}\n")
PY
# Cour et décor de la Fonderie : fixture partagée avec le module fonderie
bash "$BS_HERE/modules/fonderie.fixture.sh"
# Vagues, ennemis et cartes : fixture partagée avec le module vagues_elites (BSWaveTestData.h)
bash "$BS_HERE/modules/vagues_elites.fixture.sh"
# Textes français, tailles des images et largeurs des polices : fixture partagée avec le module menus
bash "$BS_HERE/modules/menus.fixture.sh"
# Objets, forge et illustrations des cartes : fixture partagée avec le module hub_forge
bash "$BS_HERE/modules/hub_forge.fixture.sh"
# Modèle du Fanal lu tel quel par BSPvpModel
printf '#pragma once\nnamespace BSPvpFanalPath { inline const char* Glb = "%s"; }\n' "$BS_REPO/assets/models/pvp/prp_fanal.glb" > "$BS_OUT/BSPvpFanalPath.h"
# Gestes de fin : le clip demandé (alias compris) est-il dans la liste contrôlée à l'import (models.json > required_clips) ?
python3 - "$BS_REPO" "$BS_OUT/BSPvpGestures.h" <<'PY'
import json, os, sys
root, dst = sys.argv[1], sys.argv[2]
read = lambda *p: json.load(open(os.path.join(root, *p), encoding="utf-8"))
look, built = read("unreal", "BestSlayer", "Data", "presentation.json"), {m["id"]: m for m in read("unreal", "tools", "models.json")["models"]}
rows = []
for hero in ("fantassin", "severe", "demain_9", "breche"):
    model = look["models"][hero]
    own = read("assets", "data", "heroes", hero + ".json").get("poses", {}).get("victory_variant")
    clip = own or look["end_stage"]["victory_clips"].get(hero, "")
    clip = model.get("clip_alias", {}).get(clip, clip)
    rows.append((hero, clip, clip in built[hero].get("required_clips", [])))
with open(dst, "w", encoding="utf-8") as f:
    f.write("#pragma once\nnamespace BSPvpGestures {\nstruct FRow { const char* Hero; const char* Clip; bool bExported; };\ninline const FRow Rows[] = {\n")
    for hero, clip, found in rows:
        f.write("\t{%s, %s, %s},\n" % (json.dumps(hero), json.dumps(clip), "true" if found else "false"))
    f.write("};\n}\n")
PY
