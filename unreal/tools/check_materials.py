"""Contrôle sans Unreal des réglages de matières des modèles (module cloud « modeles », fil des modèles 3D).

Vérifie que les outils de matières suivent le jeu Godot (painted_look.gd) :
- material_look.surface_scalars : rugosité, métal, reflet par matériau (Tireur, Pétard, Tank, Contremaître, Recycleur) ;
- la saturation du maître (HLSL GODOT_SATURATION de setup_materials.py, rejouée en numpy) = Image.adjust_bcs de Godot ;
- relief/<id>_warm.png = warm_mask de Godot pour chaque warm_glow, et glb_add_relief.py l'ajoute en émission ;
- glb_smooth_normals.py : positions intactes, plis d'îlots soudés, arêtes vives gardées.
Usage : python3 unreal/tools/check_materials.py   (code de sortie 1 au premier écart)
"""
import json
import os
import shutil
import struct
import sys
import tempfile

import numpy as np
from PIL import Image

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(TOOLS, "..", ".."))
sys.path.insert(0, TOOLS)
import bake_warm_glow  # noqa: E402
import glb_add_relief  # noqa: E402
import glb_materials  # noqa: E402
import glb_smooth_normals  # noqa: E402
import material_look  # noqa: E402

FAILS = []


def check(cond, what):
    print(("ok   " if cond else "ÉCART ") + what)
    if not cond:
        FAILS.append(what)


def data(name):
    with open(os.path.join(ROOT, "assets", "data", name), encoding="utf-8") as f:
        return json.load(f)


def models():
    with open(os.path.join(TOOLS, "models.json"), encoding="utf-8") as f:
        return {m["id"]: m for m in json.load(f)["models"]}


def game_glb(model):
    return os.path.join(ROOT, "assets", "models", *model["path"].split("/")) + ".glb"


def prepared_view(model):
    """Matériau tel que setup_materials le voit après glb_add_relief (carte rugosité/métal ajoutée, facteurs à 1)."""
    mat = dict(glb_materials.read_materials(game_glb(model))[0])
    mat["textures"] = dict(mat["textures"], MetallicRoughness=model["id"] + "_rm")
    mat["scalars"] = dict(mat["scalars"], roughnessfactor=1.0, metallicfactor=1.0)
    return mat


def check_surfaces():
    ms = models()
    mats = data("enemies.json").get("materials", {})
    for mid in ("tireur", "petard", "tank"):
        model = ms[mid]
        game = glb_materials.read_materials(game_glb(model))[0]
        got = material_look.surface_scalars({"materials": mats.get(mid, {})}, prepared_view(model), model["relief"], game["scalars"])
        pbr = mats.get(mid, {})
        want_rough = pbr.get("roughness", max(game["scalars"]["roughnessfactor"], material_look.ROUGHNESS_MIN))
        want_metal = pbr.get("metallic", min(game["scalars"]["metallicfactor"], material_look.METALLIC_MAX))
        want_spec = pbr.get("specular", material_look.SPECULAR)
        base = got["RoughnessFactor"] * model["relief"]["roughness"]
        check(abs(base - want_rough) < 1e-6, "{} : rugosité de base {:.3f} = Godot {:.3f}".format(mid, base, want_rough))
        check(abs(got["MetallicMin"] - want_metal) < 1e-6, "{} : métal {:.2f} = Godot {:.2f}".format(mid, got["MetallicMin"], want_metal))
        check(abs(got["Specular"] - want_spec) < 1e-6, "{} : reflet {:.2f} = Godot {:.2f}".format(mid, got["Specular"], want_spec))
        wear = pbr.get("wear") or {}
        check(abs(got["Grime"] - float(wear.get("grime", 0.0))) < 1e-6
              and abs(got["WearRoughnessMin"] - (float(wear.get("roughness_min", 0.6)) if wear else 1.0)) < 1e-6,
              "{} : usure (salissure {}, rugosité min {})".format(mid, got["Grime"], got["WearRoughnessMin"]))
    bosses = data("bosses.json")
    for bid, file, want in (("contremaitre", "bos_contremaitre_robot", {"RoughnessFactor": 1.0, "Specular": 0.3, "Grime": 0.0}),
                            ("grand_recycleur", "bos_grand_recycleur_tripo", {"RoughnessFactor": 0.85, "Specular": 0.3})):
        cfg = (bosses.get(bid) or bosses["bosses"][bid])["model"]
        mat = glb_materials.read_materials(os.path.join(ROOT, "assets", "models", "bosses", file + ".glb"))[0]
        got = material_look.surface_scalars({"materials": cfg.get("materials", {}), "specular": cfg.get("specular", 0.5)}, mat)
        for key, value in want.items():
            check(abs(got[key] - value) < 1e-6, "{} : {} {} (attendu {})".format(bid, key, got[key], value))


def hlsl_saturation(c, sat):
    """GODOT_SATURATION (setup_materials.py) rejoué : entrée et sortie linéaires."""
    c = np.clip(c, 0, 1)
    s = np.where(c >= 0.0031308, 1.055 * np.power(c, 1 / 2.4) - 0.055, c * 12.92)
    m = s.mean(-1, keepdims=True)
    s = np.clip(m + (s - m) * sat, 0, 1)
    return np.where(s >= 0.04045, np.power((s + 0.055) / 1.055, 2.4), s / 12.92)


def check_saturation():
    src = open(os.path.join(TOOLS, "setup_materials.py"), encoding="utf-8").read()
    check("GODOT_SATURATION" in src and "MaterialExpressionDesaturation" not in src,
          "maître : saturation de Godot (nœud HLSL), plus de Desaturation linéaire")
    img = np.asarray(Image.open(os.path.join(ROOT, "assets", "models", "enemies",
                                             "enm_tireur_tripo_rig_tireur_tripo_base.webp")).convert("RGB").resize((128, 128)))
    srgb = img.reshape(-1, 3) / 255.0
    for sat in (0.38, 0.5, 0.7, 1.0):
        # Godot : Image.adjust_bcs(1, 1, sat) sur les octets sRGB, moyenne des trois canaux, puis décodage sRGB du rendu
        m = srgb.mean(-1, keepdims=True)
        godot = np.clip(np.round((m + (srgb - m) * sat) * 255), 0, 255) / 255.0
        godot_lin = np.where(godot >= 0.04045, np.power((godot + 0.055) / 1.055, 2.4), godot / 12.92)
        lin = np.where(srgb >= 0.04045, np.power((srgb + 0.055) / 1.055, 2.4), srgb / 12.92)
        err = np.abs(hlsl_saturation(lin, sat) - godot_lin).max()
        check(err < 0.01, "saturation {} : écart max {:.4f} avec Godot".format(sat, err))


def check_warm(tmp):
    ms = models()
    mats = data("enemies.json").get("materials", {})
    for mid, model in ms.items():
        cfg = (mats.get(mid) or {}).get("warm_glow")
        if not cfg:
            continue
        path = os.path.join(TOOLS, "relief", mid + "_warm.png")
        check(os.path.exists(path), "{} : relief/{}_warm.png présent".format(mid, mid))
        if not os.path.exists(path):
            continue
        baked = np.asarray(Image.open(path).convert("RGB"), dtype=np.float64) / 255.0
        src = Image.open(bake_warm_glow.base_texture(model)).convert("RGB").resize(baked.shape[1::-1], Image.BILINEAR)
        want = bake_warm_glow.warm_mask(np.asarray(src, dtype=np.float64) / 255.0, cfg)
        check(np.abs(baked - want).max() < 2.5 / 255, "{} : masque à jour (warm_mask de Godot)".format(mid))
        check((baked.max(-1) > 0.02).mean() > 0.002, "{} : détails chauds allumés ({:.1%})".format(mid, (baked.max(-1) > 0.02).mean()))
        if model.get("relief"):
            glb = os.path.join(tmp, mid + ".glb")
            shutil.copy(game_glb(model), glb)
            glb_add_relief.add_relief(mid, glb)
            again = glb_add_relief.add_relief(mid, glb)
            mat = glb_materials.read_materials(glb)[0]
            check(mat["textures"].get("Emissive") == mid + "_warm", "{} : émission = {}_warm".format(mid, mid))
            check(abs(mat["scalars"]["gltfemissivestrength"] - float(cfg.get("energy", 0.8))) < 1e-6,
                  "{} : force d'émission = energy {}".format(mid, cfg.get("energy", 0.8)))
            check(again == [], "{} : relief ajouté une seule fois".format(mid))


def check_smooth(tmp):
    for mid, model in models().items():
        cfg = model.get("smooth_normals")
        if not cfg:
            continue
        glb = os.path.join(tmp, mid + "_lisse.glb")
        shutil.copy(game_glb(model), glb)
        gltf, before, _ = glb_smooth_normals.read_glb(glb)
        changed = glb_smooth_normals.smooth_glb(glb, cfg["angle_deg"])
        _, after, _ = glb_smooth_normals.read_glb(glb)
        attrs = gltf["meshes"][0]["primitives"][0]["attributes"]
        p = glb_smooth_normals._view(gltf, attrs["POSITION"])
        n = glb_smooth_normals._view(gltf, attrs["NORMAL"])
        pos = glb_smooth_normals._read(after, *p)
        check(pos == glb_smooth_normals._read(before, *p), "{} : positions intactes".format(mid))
        old, new = glb_smooth_normals._read(before, *n), glb_smooth_normals._read(after, *n)
        groups = {}
        for i, q in enumerate(pos):
            groups.setdefault(tuple(round(v, 5) for v in q), []).append(i)
        cos_max = np.cos(np.radians(cfg["angle_deg"]))

        def creases(normals):
            soft = hard = 0
            for members in groups.values():
                for a in range(len(members)):
                    for b in range(a + 1, len(members)):
                        d = float(np.dot(normals[members[a]], normals[members[b]]))
                        if d < cos_max:
                            hard += 1
                        elif d < 0.999:
                            soft += 1
            return soft, hard

        soft_old, hard_old = creases(old)
        soft_new, hard_new = creases(new)
        check(changed > 0 and soft_new == 0,
              "{} : plis d'îlots {} → {} ({} normales soudées)".format(mid, soft_old, soft_new, changed))
        check(hard_old * 0.8 <= hard_new <= hard_old,
              "{} : arêtes vives gardées ({} → {} ; une chaîne de copies proches devient un seul paquet)".format(mid, hard_old, hard_new))
        check(len(gltf["accessors"]) == len(glb_smooth_normals.read_glb(glb)[0]["accessors"]), "{} : GLB relisible".format(mid))


def main():
    tmp = tempfile.mkdtemp(prefix="bs-materiaux-")
    try:
        check_surfaces()
        check_saturation()
        check_warm(tmp)
        check_smooth(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("{} écart(s)".format(len(FAILS)))
    sys.exit(1 if FAILS else 0)


if __name__ == "__main__":
    main()
