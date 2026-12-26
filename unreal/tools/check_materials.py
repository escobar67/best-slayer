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
    return glb_materials.repo_glb(model)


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
        if not model.get("relief"):   # refait pour Unreal (blender/enemy_trio.py) : ses cartes cuites font foi, rien par-dessus
            for mat in glb_materials.read_materials(game_glb(model)):
                got = material_look.surface_scalars({"materials": mats.get(mid, {})}, mat)
                if mat["name"].endswith("_lueur"):
                    check("Emissive" in mat["textures"], "{} : la lueur a son image d'émission".format(mid))
                    continue
                check({"BaseColor", "Normal", "MetallicRoughness"} <= set(mat["textures"]) and got["baked"] and got["RoughnessFactor"] == 1.0
                      and got["Grime"] == 0.0, "{} : couleur, normale, rugosité et métal cuits, posés tels quels".format(mid))
            continue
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
    # Reflet Godot 0,3 → Unreal 0,18 (R24) ; Contremaître : rugosité remappée depuis 0,3 (models.json, R19).
    for bid, file, want in (("contremaitre", "bos_contremaitre_robot", {"RoughnessFactor": 1.0, "Specular": 0.18, "Grime": 0.0,
                                                                        "RoughnessMin": 0.3}),
                            ("grand_recycleur", "bos_grand_recycleur_tripo", {"RoughnessFactor": 1.0, "Specular": 0.18,
                                                                              "RoughnessMin": 0.3})):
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
    check('in _enemies().get("types"' in src,
          "setup_materials : les ennemis propres à Unreal (reglages/enemies.json) reçoivent le liseré des ennemis")
    check('"Brightness": 1.0' in src and "brightness=look.get(\"brightness\"" in src,
          "setup_materials : luminosité portée par la teinte, paramètre Brightness à 1")
    check("warm_glow_for(" in src and "détails chauds (warm_glow) absents" in src,
          "setup_materials : rapport d'erreur si warm_glow sans émission (R25)")


# Liseré proposé au fil d'intégration (presentation.json > readability, R22/R32) : sous 25 % de la lumière du corps pour
# chaque modèle. Le fichier lui appartient : les valeurs en place sont affichées, la proposition est vérifiée (rouge au-dessus).
RIM_PROPOSAL = {
    "enemies": {"rim": 0.08, "power": 4.0, "color": "#B9CCE8", "albedo": 1.0},
    "bosses": {"rim": 0.06, "power": 4.0, "color": "#B9CCE8", "albedo": 1.0},
    "heroes": {"rim": 0.1, "power": 4.0, "color": "#C4D4EA", "albedo": 1.0},
}
RIM_MAX = 0.25
# Éclairement moyen du corps : lune de l'arène (≈ 0,95) sur une sphère, ordre de grandeur repris du contrôle qualité.
BODY_LIGHT = 0.95
RIM_MODELS = (("enemies", "petard"), ("enemies", "tireur"), ("enemies", "tank"), ("enemies", "faucheur"),
              ("enemies", "fissureur"), ("bosses", "contremaitre"), ("bosses", "mere_crachat"),
              ("bosses", "grand_recycleur"), ("heroes", "fantassin"))


def glb_image(path, slot):
    """Texture d'un GLB (slot : « base » ou « rm ») en tableau RGB [0, 1], ou None."""
    import io
    from glb_webp_to_png import read_glb
    gltf, binary = read_glb(path)
    for mat in gltf.get("materials", []):
        pbr = mat.get("pbrMetallicRoughness", {})
        ref = pbr.get("baseColorTexture" if slot == "base" else "metallicRoughnessTexture")
        if ref is None:
            continue
        tex = gltf["textures"][ref["index"]]
        src = tex.get("source", (tex.get("extensions", {}).get("EXT_texture_webp") or {}).get("source"))
        img = gltf["images"][src]
        if "bufferView" in img:
            view = gltf["bufferViews"][img["bufferView"]]
            start = view.get("byteOffset", 0)
            data = binary[start:start + view["byteLength"]]
        else:
            data = open(os.path.join(os.path.dirname(path), img["uri"]), "rb").read()
        return np.asarray(Image.open(io.BytesIO(data)).convert("RGB").resize((256, 256)), dtype=np.float64) / 255.0
    return None


def rim_estimate(block, look, px):
    """Sphère vue de face, texel par texel : corps = albédo × BODY_LIGHT, liseré = rim × moyenne de (1 − N·V)^power
    × couleur teintée par l'albédo du texel (RIM_FROM_ALBEDO). Renvoie liseré / corps (sommes sur les texels)."""
    px = px[px.max(-1) > 0.02]
    m = px.mean(-1, keepdims=True)
    sat = np.clip(m + (px - m) * float(look.get("saturation", 1.0)), 0, 1)
    lin = np.where(sat >= 0.04045, ((sat + 0.055) / 1.055) ** 2.4, sat / 12.92)
    base = lin * np.array(material_look.tint_linear(look.get("tint"), look.get("brightness", 1.0)))
    r = (np.arange(4000) + 0.5) / 4000
    fresnel = float(((1 - np.sqrt(1 - r * r)) ** float(block["power"]) * r).sum() / r.sum())
    rim = np.array(material_look.tint_linear(block["color"]))
    peak = np.maximum(base.max(-1, keepdims=True), 0.0001)
    amount = min(max(float(block.get("albedo", 0.0)), 0.0), 1.0) * np.minimum(peak * 20.0, 1.0)
    add = float(block["rim"]) * fresnel * rim * ((1.0 - amount) + amount * base / peak)
    return add.sum() / (base * BODY_LIGHT).sum()


def model_texture(mid):
    model = models()[mid]
    path = game_glb(model)
    if mid == "fantassin":
        path = os.path.join(ROOT, "assets", "models", "characters", "chr_fantassin_tripo.glb")
    if not os.path.exists(path):
        return None
    return glb_image(path, "base")


def model_look(group, mid):
    if group == "enemies":
        look = dict(data("enemies.json")["look"]["default"])
        look.update({k: v for k, v in (data("enemies.json")["look"].get("types", {}).get(mid) or {}).items() if not k.startswith("_")})
        return look
    if group == "bosses":
        bosses = data("bosses.json")
        return dict((bosses.get(mid) or bosses.get("bosses", {}).get(mid) or {}).get("model", {}))
    return dict(data(os.path.join("heroes", mid + ".json")).get("look", {}))


def check_rim():
    with open(os.path.join(TOOLS, "..", "BestSlayer", "Data", "presentation.json"), encoding="utf-8") as f:
        current = json.load(f)["readability"]
    for group, mid in RIM_MODELS:
        px = model_texture(mid)
        check(px is not None, "{} : texture de couleur lue pour le liseré".format(mid))
        if px is None:
            continue
        px = px.reshape(-1, 3)
        look = model_look(group, mid)
        now = rim_estimate(current[group], look, px)
        want = rim_estimate(RIM_PROPOSAL[group], look, px)
        print("info     {} : liseré en place {:.0%} du corps{}".format(mid, now, "" if now < RIM_MAX else " (au-dessus de 25 %)"))
        check(want < RIM_MAX, "{} : liseré proposé {:.0%} du corps (< 25 %)".format(mid, want))
    base = (0.4, 0.1, 0.02)
    tinted = material_look.rim_tint((0.5, 0.6, 0.8), base, 1.0)
    check(abs(tinted[1] / tinted[0] - 0.6 / 0.5 * 0.25) < 1e-9, "liseré teinté : prend la teinte de la matière")
    src = open(os.path.join(TOOLS, "setup_materials.py"), encoding="utf-8").read()
    check("RimAlbedo" in src and "if block:" in src, "setup_materials : RimAlbedo branché, bloc readability prioritaire")


def check_roughness():
    """R30 : carte cuite gardée telle quelle (facteur 1) ; mat voulu par remappage lerp(roughness_min, 1, r)."""
    for mid, file, floor in (("grand_recycleur", os.path.join("bosses", "bos_grand_recycleur_tripo"), 0.57),
                             ("fissureur", os.path.join("enemies", "enm_fissureur_tripo_rig"), 0.6),
                             ("contremaitre", os.path.join("bosses", "bos_contremaitre_robot"), 0.45)):
        path = os.path.join(ROOT, "assets", "models", file + ".glb")
        rm = glb_image(path, "rm")
        look = models()[mid].get("look") or {}
        got = material_look.surface_scalars({"roughness_min": look.get("roughness_min", 0.0), "materials": {}},
                                            {"name": "m", "textures": {"MetallicRoughness": "rm"}, "scalars": {}})
        g = rm[..., 1] * got["RoughnessFactor"]
        median = float(np.median(got["RoughnessMin"] + (1.0 - got["RoughnessMin"]) * g))
        check(got["RoughnessFactor"] == 1.0 and median >= floor,
              "{} : rugosité médiane {:.2f} (carte {:.2f}, au moins {})".format(mid, median, float(np.median(rm[..., 1])), floor))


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
    with open(os.path.join(TOOLS, "..", "BestSlayer", "Data", "reglages", "enemies.json"), encoding="utf-8") as f:
        own = json.load(f).get("materials", {})
    mats = data("enemies.json").get("materials", {})
    for mid, model in ms.items():
        cfg = (mats.get(mid) or {}).get("warm_glow")
        if not cfg or (model.get("source") == "unreal_props" and mid in own and own[mid].get("warm_glow", 0) is None):
            continue   # éteint dans reglages/enemies.json : le modèle refait a sa propre lueur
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
        check_roughness()
        check_warm(tmp)
        check_smooth(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("{} écart(s)".format(len(FAILS)))
    sys.exit(1 if FAILS else 0)


if __name__ == "__main__":
    main()
