#!/usr/bin/env bash
# Module interface : reprend les fixtures des menus et de la progression, et y ajoute card_art.json aplati
# ($BS_OUT/BSRunHudFixture.h). Variables fournies par run.sh : BS_HERE, BS_SRC, BS_OUT, BS_REPO.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
bash "$here/menus.fixture.sh"
bash "$here/progression.fixture.sh"
bash "$here/items.fixture.sh" # objets avec les réglages d'Unreal
python3 "$here/../tuned_data.py" "$BS_REPO" "$BS_OUT/reglages"
python3 - "$BS_REPO/assets/ui/cards/card_art.json" "$BS_OUT/BSRunHudFixture.h" "$BS_OUT/reglages/ui/cards/card_art.json" "$BS_REPO/unreal/BestSlayer/Data/cards" <<'PY'
import json, os, sys
src, dst = sys.argv[1], sys.argv[2]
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
    flat("", json.load(open(sys.argv[3], encoding="utf-8")), out)
    f.write("inline const FEntry CardArtUnreal[] = {\n" + "".join(f"\t{{{json.dumps(k, ensure_ascii=False)}, {json.dumps(t, ensure_ascii=False)}}},\n" for k, t in out) + "};\n")
    f.write("inline const char* const CardFiles[] = {\n" + "".join(f"\t{json.dumps(n)},\n" for n in sorted(os.listdir(sys.argv[4]))) + "};\n}\n")
PY
