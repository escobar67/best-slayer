#!/usr/bin/env python3
"""Garde au dépôt ce qu'il faut des héros pour rejouer leurs coups au cloud : os du corps et clips joués, sans maillage.

    extraire_heros.py <dossier des GLB du jeu et de leurs .clips.json> <heros_poses/> [héros…]
À relancer après un nouvel export (unreal/tools/export_models). Les clips viennent du jeu : mêmes sources et mêmes crédits.
"""
import gzip
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, "../../BestSlayer/Data")
BODY = ["Hips", "Spine", "Spine1", "Spine2", "Neck", "Head", "HeadTop_End"] + [s + b for s in ("Left", "Right") for b in (
    "Shoulder", "Arm", "ForeArm", "Hand", "UpLeg", "Leg", "Foot", "ToeBase", "Toe_End")]


def main():
    src, dest = sys.argv[1:3]
    pres = json.load(open(DATA + "/presentation.json", encoding="utf-8"))["models"]
    anim = json.load(open(DATA + "/animation.json", encoding="utf-8"))
    only = sys.argv[3:]
    out = {"_doc": "Instant d'impact et durée (s) des clips de héros, lus dans les .clips.json de leur export."}
    if only:      # les autres héros gardent leurs relevés
        out = json.load(open(dest + "/impacts.json", encoding="utf-8"))
    for who in only or ("fantassin", "severe", "demain_9", "breche"):
        table = anim["heroes"][who]["clips"] if who == "fantassin" else pres[who]["hero_clips"]
        names = set()
        for key, v in table.items():
            if key.startswith("_") or key in ("death", "hold_from", "hover_from"):
                continue
            names.update([v] if isinstance(v, str) else v if isinstance(v, list) else [])
        info = json.load(open("%s/%s.clips.json" % (src, who), encoding="utf-8"))["clips"]
        names = sorted(n for n in names if n in info)
        out[who] = {n: {"impact": round(info[n]["meta"].get("impact", 0), 4), "length": info[n]["length_s"]} for n in names}
        text = dest + "/" + who + ".txt"
        subprocess.run([sys.executable, HERE + "/glb_poses.py", "%s/%s.glb" % (src, who), text, ",".join(names), ",".join("mixamorig_" + b for b in BODY)], check=True)
        with open(text, encoding="utf-8") as f:
            rows = [" ".join("%.4g" % float(w) if "." in w and w[-1].isdigit() else w for w in line.split(" ")) for line in f.read().split("\n")]
        with open(text + ".gz", "wb") as raw, gzip.GzipFile(fileobj=raw, mode="wb", mtime=0, compresslevel=9) as z:
            z.write("\n".join(rows).encode("utf-8"))
        os.remove(text)
    out["ennemis"] = {}
    json.dump(out, open(dest + "/impacts.json", "w", encoding="utf-8"), ensure_ascii=False, indent="\t")


main()
