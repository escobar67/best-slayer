#!/usr/bin/env bash
# Module foule : contrôle des couleurs, puis $BS_OUT/BSCrowdFixture.h (données à plat et rangs calculés par rang.py).
set -euo pipefail
python3 -B "$BS_HERE/../check_couleurs.py"
python3 "$BS_HERE/tuned_data.py" "$BS_REPO" "$BS_OUT/reglages"
python3 -B - "$BS_REPO" "$BS_OUT" <<'PY'
import json, math, os, sys
repo, out = sys.argv[1:]
data = os.path.join(repo, "unreal/BestSlayer/Data")
sys.path.insert(0, os.path.join(repo, "unreal/tools/arena/foule"))
import rang


def flat(node, path, into):
    if isinstance(node, (dict, list)):
        for key, value in node.items() if isinstance(node, dict) else enumerate(node):
            if not str(key).startswith("_"):
                flat(value, "{}.{}".format(path, key) if path else str(key), into)
    else:
        into.append((path, node))


rows = []
for name, path in (("contour", data + "/contour_personnages.json"), ("plaques", data + "/plaques_armure.json"), ("vfx", data + "/vfx_aaa.json"),
                   ("ennemis", out + "/reglages/enemies.json"), ("feedback", repo + "/assets/data/feedback.json")):
    cells = []
    flat(json.load(open(path, encoding="utf-8")), "", cells)
    for key, value in cells:
        text = isinstance(value, str)
        rows.append("{{TEXT({}), TEXT({}), {}f, {}}}".format(json.dumps(name), json.dumps(key, ensure_ascii=False), repr(0.0 if text or value is None else float(value)),
                                                             "TEXT({})".format(json.dumps(value, ensure_ascii=False)) if text else "nullptr"))
cfg = json.load(open(data + "/contour_personnages.json", encoding="utf-8"))["rangs"]
cases = []
for scene, count in enumerate((6, 18, 40, 60)):
    a = math.radians(37 * scene)
    look = (math.sin(a) * math.cos(.2), -math.sin(.2), -math.cos(a) * math.cos(.2))
    eye = tuple(-v * 5 + h for v, h in zip(look, (0, 2, 0)))
    foes = [rang.Foe(k, (14 * math.sin(k * 2.4) * math.sqrt((k + 1) / count), .8 + .3 * (k % 4), 14 * math.cos(k * 2.4) * math.sqrt((k + 1) / count)),
                     1.1 + .7 * (k % 4), k % 13 == 5, k == 4, k % 6 == 2, k % 9 == 7, 1.45 if k % 5 == 3 else .56, k % 7 == 3) for k in range(count)]
    foes[4] = foes[4]._replace(wide=.9, height=6.0, at=(math.sin(a) * 9, 3.0, -math.cos(a) * 9))
    got, place, total = rang.still(foes, eye, look, cfg), rang.window(foes, eye, look), rang.covered(foes, eye, look, cfg)
    for f in foes:
        # un point autour du bord du boss : la fenêtre s'y ferme
        spot = (place[0] + place[2] * math.cos(f.mask) * 1.2, place[1] + place[3] * math.sin(f.mask) * 1.2) if place else (0.0, 0.0)
        soft = cfg["voile"]["fondu"]
        cases.append("{{{}, {{{}}}, {{{}}}, {{{}}}, {}f, {}, {}, {}, {}, {}, {}f, {}f, {}f, {{{}f, {}f, {}f, {}f}}}}".format(
            scene, ", ".join("%.6f" % v for v in eye), ", ".join("%.6f" % v for v in look), ", ".join("%.6f" % v for v in f.at), repr(f.height),
            *(str(v).lower() for v in (f.elite, f.boss, f.ready, f.fought, f.near)), repr(f.wide), repr(round(got[f.mask], 5)), repr(round(rang.hides(f, foes, eye, look, cfg, total), 5)),
            *(repr(round(v, 6)) for v in (*spot, soft, rang.opening(place, *spot, soft) if place else 0.0))))
with open(out + "/BSCrowdFixture.h", "w", encoding="utf-8") as f:
    f.write("// Généré par modules/foule.fixture.sh : ne pas modifier.\n#pragma once\n#include \"CoreMinimal.h\"\nnamespace BSCrowdFixture\n{\n"
            "struct FRow { const TCHAR* File; const TCHAR* Key; float Number; const TCHAR* Text; };\ninline const FRow Rows[] = {\n" + ",\n".join(rows) + "\n};\n"
            "/** Mètres : x, hauteur, z. */\nstruct FCase { int Scene; double Eye[3]; double Look[3]; double At[3]; float Height; bool bElite; bool bBoss; bool bReady; bool bFought; bool bNear; float Wide; float Rank; float Hidden; float Spot[4]; };\n"
            "inline const FCase Cases[] = {\n" + ",\n".join(cases) + "\n};\n}\n")
PY
