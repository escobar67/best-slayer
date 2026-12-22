#!/usr/bin/env bash
# Fixture du module astrarique : BSAstrariqueJsonFixture.h, généré depuis assets/data/bosses.json > astrarique.
# Nombres aplatis en clés pointées et listes en « <clé>_<i> » (règle de FBSGameDataLoader) ; anneaux des Orbites à part
# (règle de FBSAstrariqueData).
# Variables fournies par run.sh : BS_OUT (dossier de sortie, dans le chemin des includes), BS_REPO (racine du dépôt).
set -euo pipefail
python3 - "$BS_REPO/assets/data/bosses.json" "$BS_OUT/BSAstrariqueJsonFixture.h" <<'PY'
import json, sys
src, dst = sys.argv[1], sys.argv[2]
d = json.load(open(src, encoding="utf-8"))
boss = d["astrarique"]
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
        elif isinstance(v, list):
            out.update({f"{prefix}{k}_{i}": float(x) for i, x in enumerate(v) if num(x)})
root, attacks = {}, {}
deep(boss, "", root, "attacks")
for a, cfg in boss["attacks"].items():
    if not a.startswith("_"):
        deep(cfg, a + ".", attacks)
def table(name, m):
    rows = "".join(f'\t{{"{k}", {v!r}f}},\n' for k, v in sorted(m.items()))
    return (f"inline const std::map<std::string, float>& {name}() {{ static const std::map<std::string, float> M = {{\n"
            f"{rows}}}; return M; }}\n")
def ring(r):
    return f"\tR.Add({{{float(r['radius'])!r}f, {int(r['count'])}, {int(r['gaps'])}, {float(r['speed_deg'])!r}f}});\n"
orbits = boss["attacks"]["orbits"]
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/astrarique.fixture.sh depuis assets/data/bosses.json : ne pas modifier.\n#pragma once\n")
    f.write('#include <map>\n#include <string>\n#include "Bosses/Astrarique/BSAstrariqueLogic.h"\nnamespace BSAstrariqueJsonFixture {\n')
    f.write(table("Root", root) + table("Attacks", attacks))
    f.write(f"constexpr float MinTelegraph = {float(d['min_telegraph'])!r}f;\n")
    f.write("inline TArray<FBSAstrariqueRing> Rings(int32 Phase)\n{\n\tTArray<FBSAstrariqueRing> R;\n")
    f.writelines(ring(r) for r in orbits["rings"])
    f.write("\tif (Phase >= 2)\n\t{\n\t" + ring(orbits["ring_phase2"]) + "\t}\n\treturn R;\n}\n}\n")
PY
