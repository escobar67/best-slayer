#!/usr/bin/env bash
# Module interface : reprend les fixtures des menus et de la progression, et y ajoute card_art.json aplati,
# les réglages Unreal de hud.json et les noms des déclencheurs sonores ($BS_OUT/BSRunHudFixture.h). Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
bash "$here/menus.fixture.sh"
bash "$here/progression.fixture.sh"
bash "$here/items.fixture.sh" # objets avec les réglages d'Unreal
python3 "$here/../tuned_data.py" "$BS_REPO" "$BS_OUT/reglages"
python3 - "$BS_REPO/assets/ui/cards/card_art.json" "$BS_OUT/BSRunHudFixture.h" "$BS_REPO/unreal/BestSlayer/Data" "$BS_OUT/reglages/ui/cards/card_art.json" <<'PY'
import json, os, sys
src, dst, data, tuned = sys.argv[1:5]
def flat(p, v, out):
    if isinstance(v, dict):
        for k, x in v.items():
            if not k.startswith("_"): flat(f"{p}.{k}" if p else k, x, out)
    elif isinstance(v, list):
        for i, x in enumerate(v): flat(f"{p}.{i}", x, out)
    elif isinstance(v, str): out.append((p, v))
out = []
flat("", json.load(open(src, encoding="utf-8")), out)
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Généré par modules/interface.fixture.sh : ne pas modifier.\n#pragma once\nnamespace BSRunHudFixture {\nstruct FEntry { const char* Key; const char* Text; };\ninline const FEntry CardArt[] = {\n")
    f.write("".join(f"\t{{{json.dumps(k)}, {json.dumps(t, ensure_ascii=False)}}},\n" for k, t in out) + "};\n")
    # La même liste avec les images d'Unreal, et les fichiers présents
    out = []
    flat("", json.load(open(tuned, encoding="utf-8")), out)
    f.write("inline const FEntry CardArtUnreal[] = {\n" + "".join(f"\t{{{json.dumps(k, ensure_ascii=False)}, {json.dumps(t, ensure_ascii=False)}}},\n" for k, t in out) + "};\n")
    f.write("inline const char* const CardFiles[] = {\n" + "".join(f"\t{json.dumps(n)},\n" for n in sorted(os.listdir(data + "/cards"))) + "};\n")
    hud = []
    def every(p, v):
        if isinstance(v, dict):
            for k, x in v.items():
                if not k.startswith("_"): every(f"{p}.{k}" if p else k, x)
        elif isinstance(v, list):
            for i, x in enumerate(v): every(f"{p}.{i}", x)
        else: hud.append((p, v))
    every("", json.load(open(data + "/reglages/hud.json", encoding="utf-8")))
    f.write("struct FTuned { const char* Key; float Number; const char* Text; };\ninline const FTuned Hud[] = {\n")
    f.write("".join(f"\t{{{json.dumps(k)}, {0.0 if isinstance(v, str) else float(v)!r}f, {json.dumps(v, ensure_ascii=False) if isinstance(v, str) else 'nullptr'}}},\n" for k, v in hud) + "};\n")
    cues = json.load(open(data + "/audio_cues.json", encoding="utf-8"))["cues"]
    names = [c if isinstance(c, str) else c.get("id", c.get("cue", "")) for c in cues]
    f.write("inline const char* Cues[] = {\n" + "".join(f"\t{json.dumps(n)},\n" for n in names) + "};\n}\n")
PY
