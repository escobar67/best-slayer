#!/usr/bin/env bash
# Module hub_forge : fixtures des modules menus et items, plus BSForgeFixture.h (cards/card_art.json et pvp_forge.json aplatis, planches d'armes).
set -euo pipefail
bash "$BS_HERE/modules/menus.fixture.sh"
bash "$BS_HERE/modules/items.fixture.sh"
python3 - "$BS_REPO" "$BS_OUT/BSForgeFixture.h" <<'PY'
import glob, json, os, struct, sys
repo, dst = sys.argv[1], sys.argv[2]
def flat(p, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"): flat(f"{p}.{k}" if p else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v): flat(f"{p}.{i}" if p else str(i), x, out)
    elif isinstance(v, (bool, int, float)): out.append((p, float(v), None))
    elif isinstance(v, str): out.append((p, 0.0, v))
def c(s): return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
out = []; flat("", json.load(open(repo + "/assets/ui/cards/card_art.json", encoding="utf-8")), out)
pvp = []; flat("", json.load(open(repo + "/unreal/BestSlayer/Data/pvp_forge.json", encoding="utf-8")), pvp)
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/hub_forge.fixture.sh : ne pas modifier.\n#pragma once\nnamespace BSForgeFixture {\nstruct FEntry { const char* Key; float Number; const char* Text; };\ninline const FEntry CardArt[] = {\n")
    for k, n, t in out: f.write(f"{{{c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
    f.write("};\ninline const FEntry PvpForge[] = {\n")
    for k, n, t in pvp: f.write(f"{{{c(k)}, {n!r}f, {c(t) if t is not None else 'nullptr'}}},\n")
    f.write("};\nstruct FSheet { const char* Path; int W; int H; };\ninline const FSheet Sheets[] = {\n")
    for p in sorted(glob.glob(repo + "/unreal/BestSlayer/Data/forge/*.png")):
        w, h = struct.unpack(">II", open(p, "rb").read(24)[16:24])
        f.write(f"{{{c('../../unreal/BestSlayer/Data/forge/' + os.path.basename(p))}, {w}, {h}}},\n")
    f.write("};\n}\n")
PY
