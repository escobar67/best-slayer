#!/usr/bin/env bash
# Fixture du module crapaud : BSCrapaudJsonFixture.h, généré depuis assets/data/bosses.json > mere_crachat.
# Même règle que le lecteur Unreal (FBSGameDataLoader > ParseBoss) : nombres de la racine du boss hors « attacks » et
# nombres de chaque attaque, objets imbriqués aplatis à tous les niveaux en clés pointées (« beam.wall_ray_height »).
# Variables fournies par run.sh : BS_OUT (dossier de sortie, dans le chemin des includes), BS_REPO (racine du dépôt).
set -euo pipefail
python3 - "$BS_REPO/assets/data/bosses.json" "$BS_OUT/BSCrapaudJsonFixture.h" <<'PY'
import json, sys
src, dst = sys.argv[1], sys.argv[2]
d = json.load(open(src, encoding="utf-8"))
boss = d["mere_crachat"]
def num(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)
def deep(obj, prefix, out, skip=None):
    for k, v in obj.items():
        if k.startswith("_") or k == skip:
            continue
        if num(v):
            out[prefix + k] = float(v)
        elif isinstance(v, dict):
            deep(v, prefix + k + ".", out)
root, attacks = {}, {}
deep(boss, "", root, "attacks")
for a, cfg in boss["attacks"].items():
    if not a.startswith("_"):
        deep(cfg, a + ".", attacks)
common = {"min_telegraph": float(d["min_telegraph"])}
strings = {f"{a}.{k}": v for a, cfg in boss["attacks"].items() if not a.startswith("_")
           for k, v in cfg.items() if isinstance(v, str) and not k.startswith("_") and not v.startswith("#")}
def table(name, m):
    rows = "".join(f'\t{{"{k}", {v!r}f}},\n' for k, v in sorted(m.items()))
    return (f"inline const std::map<std::string, float>& {name}() {{ static const std::map<std::string, float> M = {{\n"
            f"{rows}}}; return M; }}\n")
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/crapaud.fixture.sh depuis assets/data/bosses.json : ne pas modifier.\n#pragma once\n")
    f.write("#include <map>\n#include <string>\nnamespace BSCrapaudJsonFixture {\n")
    f.write(table("Root", root) + table("Attacks", attacks) + table("Common", common))
    f.write("inline const std::map<std::string, std::string>& Strings() { static const std::map<std::string, std::string> M = {\n")
    f.writelines(f'\t{{"{k}", "{v}"}},\n' for k, v in sorted(strings.items()))
    f.write("}; return M; }\n}\n")
PY
