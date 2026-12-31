"""Vrais clips des héros à étoffe, réduits à ce que la simulation regarde (bassin, dos, jambes), pour les tests
BestSlayer.HeroCloth : le test joue les gestes du jeu, pas un balancement inventé.
Usage : python bake_clips.py <dossier des GLB préparés : <heros>.glb>   (il faut numpy) ; à refaire si un squelette, un
clip ou une chaîne d'etoffes.json change. Un héros dont le GLB manque dans le dossier garde sa table. Écrit Private/Tests/BSHeroClothClips.inl.
"""
import json
import os
import re
import sys

import numpy as np

from cloth_scene import SCENES, SPEC, STATURE, UNREAL, Model, cloth_bones, self_root

OUT = os.path.join(UNREAL, "BestSlayer", "Source", "BestSlayer", "Private", "Tests", "BSHeroClothClips.inl")
RATE = 20
# (nom dans le test, scénario et rang du geste dans cloth_scene.SCENES)
CLIPS = [("repos", "repos", 0), ("course", "course", 1), ("dash", "dash", 1), ("coup", "combo", 3), ("choc", "choc", 2),
         ("revers", "combo", 2), ("montee", "saut", 1)]


def turned(model, pose):
    """Rotations, places et tailles d'Unreal (x, z, y ; cm pour le bassin), comme cloth_scene.simulate."""
    q, t, s = (a.copy() for a in pose)
    q[0], t[0], s[0] = self_root(model, q[0], t[0], s[0])
    out = np.concatenate([-q[:, [0, 2, 1]], q[:, 3:], t[:, [0, 2, 1]], s[:, :1]], 1)
    out[0, 4:] *= 100.0
    return out


def table(kind, name, rows):
    lines = [", ".join(rows[i:i + 40]) for i in range(0, len(rows), 40)]
    return "\tconst {} {}[] = {{\n\t\t{}\n\t}};\n".format(kind, name, ",\n\t\t".join(lines))


def main(folder):
    spec = json.load(open(SPEC, encoding="utf-8"))["heroes"]
    text, listed = "", []
    kept = open(OUT, encoding="utf-8").read() if os.path.exists(OUT) else ""
    for hero in SCENES:
        if not os.path.exists(os.path.join(folder, hero + ".glb")):
            text += re.search(r"\tconst TCHAR\* const Names_{0}\[\].*?(?=\tconst TCHAR\* const Names_|\tconst FHero )".format(hero), kept, re.S).group(0)
            listed.append(re.search(r'\t\t\{{TEXT\("{}"\).*?\}}\}}(?=,?\n)'.format(hero), kept).group(0))
            continue
        model = Model(os.path.join(folder, hero + ".glb"))
        cloth = cloth_bones(hero)
        seen = {b for c in spec[hero]["colliders"] for b in (c["bone"], c["to"])}
        keep = {i for i, n in enumerate(model.names) if n in cloth or n in seen or n in ("mixamorig_LeftFoot", "mixamorig_RightFoot")}
        for i in sorted(keep, reverse=True):
            while model.parents[i] >= 0:
                i = model.parents[i]
                keep.add(i)
        keep = sorted(keep)
        moving = [k for k, i in enumerate(keep) if model.names[i] not in cloth]
        rest = turned(model, model.rest)[keep]
        text += table("TCHAR* const", "Names_" + hero, ['TEXT("{}")'.format(model.names[i]) for i in keep])
        text += table("int32", "Parents_" + hero, [str(keep.index(model.parents[i]) if model.parents[i] >= 0 else -1) for i in keep])
        text += table("double", "Rest_" + hero, ["{:.6g}".format(v) for v in rest.ravel()])
        clips = []
        for name, scene, rank in CLIPS:
            length, clip, loop = SCENES[hero][scene][rank][:3]
            model.clip(clip, 0.0, loop)
            length = model.tracks[clip][1] if loop else min(length, model.tracks[clip][1])
            count = int(np.ceil(length * RATE)) + 1
            values = []
            for f in range(count):
                pose = turned(model, model.clip(clip, min(length * f / (count - 1), length - 1e-4), loop))[keep][moving]
                values += [str(int(round(v * 10000))) for v in pose[0, 4:7] / 100.0] + [str(int(round(v * 10000))) for v in pose[:, :4].ravel()]
            text += table("int32", "Clip_{}_{}".format(hero, name), values)
            clips.append('{{TEXT("{}"), {}, {:.4f}, {}, Clip_{}_{}}}'.format(name, count, length, "true" if loop else "false", hero, name))
        listed.append('\t\t{{TEXT("{0}"), {1}, {2}, {3}, Names_{0}, Parents_{0}, Rest_{0}, {{{4}}}}}'.format(
            hero, STATURE[hero], len(keep), len(moving), ", ".join(clips)))
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("// Généré par tools/cloth-preview/bake_clips.py depuis les modèles préparés : ne pas modifier.\n"
                "// Clip : images à intervalles égaux sur Seconds ; par image, place du bassin (dix-millièmes de mètre, repère du modèle) puis rotation de chaque\n"
                "// os du corps (x, y, z, w, dix-millièmes). Les os du corps viennent en tête, ceux de l'étoffe suivent.\n"
                "namespace BSHeroClothClips\n{\n"
                "\tstruct FClip { const TCHAR* Name; int32 Frames; double Seconds; bool bLoop; const int32* Data; };\n"
                "\tstruct FHero { const TCHAR* Id; double Stature; int32 Bones; int32 Moving; const TCHAR* const* Names; const int32* Parents; const double* Rest; FClip Clips[7]; };\n"
                + text + "\tconst FHero Heroes[] = {\n" + ",\n".join(listed) + "\n\t};\n}\n")
    print(OUT, os.path.getsize(OUT) // 1024, "Ko")


if __name__ == "__main__":
    main(sys.argv[1])
