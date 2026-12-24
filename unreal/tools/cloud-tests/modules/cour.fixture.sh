#!/usr/bin/env bash
# Fixture du module cour : BSCourJsonFixture.h, les JSON de la Cour aplatis comme FBSFlatJson (clés à points, listes
# indexées depuis 0, booléens 1/0, clés « _ » ignorées ; même règle que BSFlatJsonLoader).
# Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
set -euo pipefail
bash "$BS_HERE/modules/vagues_elites.fixture.sh"   # BSWaveTestData.h : tables des vagues
python3 - "$BS_REPO" "$BS_OUT/BSCourJsonFixture.h" <<'PY'
import json, os, sys
repo, dst = sys.argv[1], sys.argv[2]
files = {"Arena": "assets/data/arena_layout.json", "Waves": "assets/data/arena_waves.json", "Maps": "assets/data/arena_maps.json",
         "Grade": "assets/data/arena_grade.json", "Render": "unreal/BestSlayer/Data/arena_render_cour.json"}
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
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/cour.fixture.sh : ne pas modifier.\n#pragma once\n#include \"Hero/Common/BSFlatJson.h\"\n")
    f.write("namespace BSCourJsonFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\n")
    f.write("inline void Fill(FBSFlatJson& J, const FEntry* E, int N) { for (int i = 0; i < N; ++i) { if (E[i].Text) J.AddText(E[i].Key, E[i].Text); else J.AddNumber(E[i].Key, E[i].Number); } }\n")
    for name, path in files.items():
        out = []
        flat("", json.load(open(os.path.join(repo, path), encoding="utf-8")), out)
        f.write(f"inline void Load{name}(FBSFlatJson& J) {{ static const FEntry E[] = {{\n")
        for k, n, t in out:
            f.write(f"\t{{{c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
        f.write(f"\t}}; Fill(J, E, {len(out)}); }}\n")
    f.write("}\n")
PY
