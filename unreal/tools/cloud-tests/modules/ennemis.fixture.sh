#!/usr/bin/env bash
# Fixture du module ennemis : BSEnemyJsonFixture.h, généré depuis assets/data/enemies.json.
# Variables fournies par run.sh : BS_HERE (ce dossier cloud-tests), BS_SRC (Source/BestSlayer), BS_OUT (dossier de sortie,
# déjà dans le chemin des includes), BS_REPO (racine du dépôt).
set -euo pipefail
# BS_ENEMIES : un autre fichier (aperçus avec les réglages d'Unreal).
data="${BS_ENEMIES:-$BS_REPO/assets/data/enemies.json}"
# Valeurs de enemies.json pour les tests des ennemis, avec la règle du lecteur Unreal : nombres simples, et listes
# de nombres aplaties en « <clé>_<index> » (FBSGameDataLoader > ReadFlatNumberArrays).
python3 - "$data" "$BS_OUT/BSEnemyJsonFixture.h" <<'PY'
import json, sys
src, dst = sys.argv[1], sys.argv[2]
d = json.load(open(src, encoding="utf-8"))
def num(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)
types, root = {}, {}
for k, v in d.items():
    if num(v) and not k.startswith("_"):
        root[k] = float(v)
for k, v in d.get("ai", {}).items():
    if num(v) and not k.startswith("_"):
        root[k] = float(v)
    elif isinstance(v, dict) and not k.startswith("_"):   # réglages groupés : « wall_slam.stun_s »
        root.update({f"{k}.{q}": float(x) for q, x in v.items() if num(x)})
for t, fiche in d["types"].items():
    for k, v in fiche.items():
        if k.startswith("_"):
            continue
        if num(v):
            types[f"{t}.{k}"] = float(v)
        elif isinstance(v, dict) and k in ("resist", "look", "fissure_look", "late_attack", "poise"):   # « petard.resist.feu », « fissure_look.slab_size_0 »
            types.update({f"{t}.{k}.{q}": float(x) for q, x in v.items() if num(x)})
            types.update({f"{t}.{k}.{q}_{i}": float(x) for q, l in v.items() if isinstance(l, list) for i, x in enumerate(l) if num(x)})
        elif isinstance(v, list):
            for i, x in enumerate(v):
                if num(x):
                    types[f"{t}.{k}_{i}"] = float(x)
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par run.sh depuis assets/data/enemies.json : ne pas modifier.\n#pragma once\n#include <map>\n#include <set>\n#include <string>\n")
    f.write("namespace BSEnemyJsonFixture {\n")
    f.write("inline const std::map<std::string, float>& Types() { static const std::map<std::string, float> M = {\n")
    f.writelines(f'\t{{"{k}", {v!r}f}},\n' for k, v in sorted(types.items()))
    f.write("}; return M; }\n")
    f.write("inline const std::map<std::string, float>& Root() { static const std::map<std::string, float> M = {\n")
    f.writelines(f'\t{{"{k}", {v!r}f}},\n' for k, v in sorted(root.items()))
    f.write("}; return M; }\n")
    f.write("inline const std::set<std::string>& TypeIds() { static const std::set<std::string> S = {")
    f.write(", ".join(f'"{t}"' for t in sorted(d["types"])))
    f.write("}; return S; }\n}\n")
PY
