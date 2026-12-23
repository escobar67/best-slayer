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
        want_spec = material_look.unreal_specular(pbr.get("specular", material_look.SPECULAR))
        base = got["RoughnessFactor"] * model["relief"]["roughness"]
        check(abs(base - want_rough) < 1e-6, "{} : rugosité de base {:.3f} = Godot {:.3f}".format(mid, base, want_rough))
        check(abs(got["MetallicMin"] - want_metal) < 1e-6, "{} : métal {:.2f} = Godot {:.2f}".format(mid, got["MetallicMin"], want_metal))
        check(abs(got["Specular"] - want_spec) < 1e-6, "{} : reflet {:.2f} = Godot {:.2f}".format(mid, got["Specular"], want_spec))
        wear = pbr.get("wear") or {}
        check(abs(got["Grime"] - float(wear.get("grime", 0.0))) < 1e-6
              and abs(got["WearRoughnessMin"] - (float(wear.get("roughness_min", 0.6)) if wear else 1.0)) < 1e-6,
              "{} : usure (salissure {}, rugosité min {})".format(mid, got["Grime"], got["WearRoughnessMin"]))
    bosses = data("bosses.json")
    # Reflet Godot 0,3 → Unreal 0,18 (R24) ; Contremaître : plancher de rugosité 0,45 de models.json (R19).
    for bid, file, want in (("contremaitre", "bos_contremaitre_robot", {"RoughnessFactor": 1.0, "Specular": 0.18, "Grime": 0.0,
                                                                        "RoughnessMin": 0.45}),
                            ("grand_recycleur", "bos_grand_recycleur_tripo", {"RoughnessFactor": 0.85, "Specular": 0.18})):
        cfg = (bosses.get(bid) or bosses["bosses"][bid])["model"]
        mat = glb_materials.read_materials(os.path.join(ROOT, "assets", "models", "bosses", file + ".glb"))[0]
        extra = {k: v for k, v in (ms.get(bid, {}).get("look") or {}).items() if k == "roughness_min"}
        got = material_look.surface_scalars({"materials": cfg.get("materials", {}), "specular": cfg.get("specular", 0.5), **extra}, mat)
        for key, value in want.items():
            check(abs(got[key] - value) < 1e-6, "{} : {} {} (attendu {})".format(bid, key, got[key], value))


def check_conversions():
    """R24 : reflet Godot (F0 = 0,16 × s²) → Unreal (F0 = 0,08 × S) ; R27 : luminosité appliquée avant la conversion sRGB."""
    for godot, unreal_s in ((0.5, 0.5), (0.3, 0.18), (0.35, 0.245), (0.0, 0.0), (1.0, 1.0)):
        got = material_look.unreal_specular(godot)
        check(abs(got - unreal_s) < 1e-9 and abs(0.08 * got - 0.16 * godot * godot) < 1e-9 or godot == 1.0,
              "reflet Godot {} → Unreal {:.3f} (attendu {})".format(godot, got, unreal_s))
    got = material_look.tint_linear("#FFFFFF", 1.2)[0]
    check(abs(got - 1.517) < 0.002, "luminosité 1,2 → × {:.3f} en linéaire (Godot : 1,517)".format(got))
    got = material_look.tint_linear("#D2D8E0", 1.0)
    check(abs(got[0] - 0.644) < 0.002 and abs(got[2] - 0.745) < 0.002, "teinte #D2D8E0 → linéaire {}".format(got))
    src = open(os.path.join(TOOLS, "setup_materials.py"), encoding="utf-8").read()
    check('"Brightness": 1.0' in src and "brightness=look.get(\"brightness\"" in src,
          "setup_materials : luminosité portée par la teinte, paramètre Brightness à 1")
    check("warm_glow_for(" in src and "détails chauds (warm_glow) absents" in src,
          "setup_materials : rapport d'erreur si warm_glow sans émission (R25)")


# Liseré proposé au fil d'intégration (presentation.json > readability, R22) : sous 25 % de la lumière du corps et teinte
# du Pétard entre 10° et 40°. Le fichier lui appartient : la valeur en place est affichée, la proposition est vérifiée.
RIM_PROPOSAL = {"enemies": {"rim": 0.08, "power": 4.0, "color": "#B9CCE8", "albedo": 1.0}}


def rim_estimate(block, look, texture):
    """Disque d'une sphère vue de face : corps = albédo × 0,5 (lambert moyen), liseré = rim × moyenne de (1 − N·V)^power
    × couleur (teintée par l'albédo, RIM_FROM_ALBEDO). Renvoie (liseré / corps, teinte moyenne en degrés)."""
    import colorsys
    img = np.asarray(Image.open(texture).convert("RGB").resize((256, 256)), dtype=np.float64) / 255.0
    px = img.reshape(-1, 3)
    px = px[px.max(-1) > 0.02]
    m = px.mean(-1, keepdims=True)
    sat = np.clip(m + (px - m) * float(look.get("saturation", 1.0)), 0, 1)
    lin = np.where(sat >= 0.04045, ((sat + 0.055) / 1.055) ** 2.4, sat / 12.92)
    base = (lin * np.array(material_look.tint_linear(look.get("tint"), look.get("brightness", 1.0)))).mean(0)
    r = (np.arange(4000) + 0.5) / 4000
    fresnel = float(((1 - np.sqrt(1 - r * r)) ** float(block["power"]) * r).sum() / r.sum())
    rim_rgb = material_look.rim_tint(material_look.tint_linear(block["color"]), base, block.get("albedo", 0.0))
    add = float(block["rim"]) * fresnel * np.array(rim_rgb)
    body = base * 0.5
    return add.sum() / body.sum(), colorsys.rgb_to_hsv(*(body + add))[0] * 360.0


def check_rim():
    look = dict(data("enemies.json")["look"]["default"])
    texture = os.path.join(ROOT, "assets", "models", "enemies", "enm_petard_tripo_rig_petard_tripo_base.webp")
    with open(os.path.join(TOOLS, "..", "BestSlayer", "Data", "presentation.json"), encoding="utf-8") as f:
        current = json.load(f)["readability"]["enemies"]
    ratio, hue = rim_estimate(current, look, texture)
    print("info     liseré en place (presentation.json) : {:.0%} du corps, teinte du Pétard {:.0f}°".format(ratio, hue))
    ratio, hue = rim_estimate(RIM_PROPOSAL["enemies"], look, texture)
    check(ratio < 0.25 and 10.0 <= hue <= 40.0, "liseré proposé : {:.0%} du corps, teinte du Pétard {:.0f}°".format(ratio, hue))
    base = (0.4, 0.1, 0.02)
    tinted = material_look.rim_tint((0.5, 0.6, 0.8), base, 1.0)
    check(abs(tinted[1] / tinted[0] - 0.6 / 0.5 * 0.25) < 1e-9, "liseré teinté : prend la teinte de la matière")
    src = open(os.path.join(TOOLS, "setup_materials.py"), encoding="utf-8").read()
    check("RimAlbedo" in src and "if block:" in src, "setup_materials : RimAlbedo branché, bloc readability prioritaire")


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
        # Avec relief (Tank) ou détails chauds seuls (Fissureur, qui a ses cartes : prepare-models.ps1 --warm-only)
        glb = os.path.join(tmp, mid + ".glb")
        shutil.copy(game_glb(model), glb)
        relief = bool(model.get("relief"))
        glb_add_relief.add_relief(mid, glb, relief)
        again = glb_add_relief.add_relief(mid, glb, relief)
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
        check_conversions()
        check_rim()
        check_warm(tmp)
        check_smooth(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("{} écart(s)".format(len(FAILS)))
    sys.exit(1 if FAILS else 0)


if __name__ == "__main__":
    main()
