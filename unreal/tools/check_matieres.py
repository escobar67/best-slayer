"""Contrôle sans Unreal de la matière de près (V5), des maillages denses (V12) et de la finition commune (V16) ; module cloud « modeles ».

- le matériau maître est construit par le vrai setup_materials.py avec un faux moteur : tout branché, HLSL compilé et coût mesuré
  (avec slangpy ; sans lui, la compilation est annoncée comme NON faite) ;
- chaque paramètre posé par matieres.json existe dans le maître ; planches sans couture, masques pleins, densité en px/cm ;
- finition : héros, ennemis, boss ET décors dans les bornes de leur famille (matieres.json > familles), usure, crasse et poudre comprises ;
  les boss sont recalculés ici (g++), les autres jugés sur leur relevé, dont l'empreinte doit être à jour ;
- couleur : chaque emplacement de chaque corps garde sa teinte d'origine, et sa clarté sous la lumière du Radôme (boss) ;
- planches : ni repliées ni étirées par leur ondulation ;
- coup reçu : l'éclat atteint la peau de chaque boss, de face, de côté et de dos, avec le calcul du matériau (RIM_LOOK, g++) ;
- maillages denses : posés sur le vrai GLB, même corps, un second passage ne change rien, pas plus étirés que le modèle du jeu ; niveaux réduits.
Usage : python3 unreal/tools/check_matieres.py   (code de sortie 1 au premier écart)
"""
import ast
import ctypes
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(TOOLS, "..", ".."))
sys.path[:0] = [TOOLS, os.path.join(TOOLS, "matieres"), os.path.join(TOOLS, "arena", "fonderie")]
import accorder  # noqa: E402
import calcul  # noqa: E402
import etirement  # noqa: E402
import faux_moteur  # noqa: E402
import glb_dense_mesh  # noqa: E402
import glb_np  # noqa: E402
import glb_materials  # noqa: E402
import matiere_regles  # noqa: E402
import material_look  # noqa: E402

FAILS = []
BOSSES = ("contremaitre", "grand_recycleur", "mere_crachat", "astrarique")
# Plafonds d'un maître : (instructions SPIR-V de calcul, lectures écrites). La première version coûtait 616 calculs à tout le monde.
# Lectures faites par pixel : 4 cartes, + masque, bruit, pièces et 2 planches (complet) ou masque, bruit et 1 planche (simple).
COMPLET, SIMPLE, LOIN, BASSE = (410, 13), (310, 9), (120, 5), (67, 4)   # basse : 66 + 1 pour les clairs retenus des héros (PALE_KNEE)
FONTE = 278           # (260 avant que le faux moteur sache lire la vue) calculs de la dissolution elle-même et de l'effacement d'un Élite
RANG = 53             # (38 avant le 30/12 : les couleurs par type en demandent 10 à 15 de plus, relevé corrigé)
# rang de lumière dans la foule et rouge franc : ce qui remplace des lumières et des dessins de plus, pour les seuls ennemis
TEINTE_MIN = 0.70     # part d'un emplacement qui garde sa couleur d'origine (écart Lab a, b sous 10)
TEINTE_CRISTAL = 0.97  # un cristal n'a ni rouille ni poudre : sa couleur ne bouge pas
ECART_MAX = 5.0       # écart de la couleur moyenne d'un emplacement (Lab a, b)
CLARTE = (0.45, 1.6)  # clarté moyenne d'un emplacement au Radôme, après sur avant (un métal nu y est plus sombre que la peinture)
CLARTE_CRISTAL, CLARTE_ECART = 0.90, 1.5    # part d'un cristal dont la clarté ne bouge pas de plus de 1,5 fois
ETIRE_MAX = 0.05      # part de peau où une planche est étirée ou tassée plus de 2 fois
NU_MAX = 0.16         # part de matière du dessous mise à nu
ECLAT_MIN = 0.9       # force de l'éclat d'un coup sur le meilleur point de peau tourné vers le héros
DENSITY_MIN = 5.0     # px/cm d'une planche de boss, proche du Fantassin (5,3)


def check(cond, what):
    print(("ok   " if cond else "ÉCART ") + what)
    if not cond:
        FAILS.append(what)


def load(*p):
    with open(os.path.join(ROOT, *p), encoding="utf-8") as f:
        return json.load(f)


def models():
    return {m["id"]: m for m in load("unreal", "tools", "models.json")["models"]}


def game_glb(model):
    path = glb_materials.repo_glb(model)
    return path if os.path.exists(path) else None


# --- Matériau maître ----------------------------------------------------------------------------------------------------

def check_script(data, space, engine):
    """Suite de setup_materials.py jouée avec le faux moteur : import des images, réglage des instances, repli d'un maître refusé."""
    mel, report = engine.MaterialEditingLibrary, {"masters": [], "errors": [], "warnings": []}
    images = space["import_near_textures"](report)
    due = 1 + len(data["modeles"]) + sum(bool(m.get("pieces")) for m in data["modeles"].values()) + len(
        {s["planche"] for m in data["modeles"].values() for s in m["emplacements"].values()})
    check(not report["errors"] and len(images) == due and report["images"] == {"importees": due, "inchangees": 0},
          "script : {} planches, masques, pièces et bruit importés {}".format(len(images), report["errors"] or ""))
    space["import_near_textures"](report)
    check(report["images"] == {"importees": 0, "inchangees": due}, "script : second passage, aucune image inchangée n'est réimportée")
    posed = {}
    for kind in ("texture", "scalar", "vector"):
        setattr(mel, "set_material_instance_{}_parameter_value".format(kind), lambda _mi, name, value: posed.__setitem__(name, value))
    for mid in data["modeles"]:
        posed.clear()
        check(space["set_near"](None, mid, images) and posed["Matiere"].name.endswith("T_Masque_" + mid)
              and posed["Bruit"].name.endswith("T_BS_Bruit") and ("Pieces" in posed) == bool(data["modeles"][mid].get("pieces")), "script : {} habillé, {} paramètres".format(mid, len(posed)))
    check(space["set_near"](None, "fantassin", images, "FANTASSIN_CORPS") and not space["set_near"](None, "fantassin", images, "EPEE_TRIPO"),
          "script : l'épée du Fantassin garde sa matière, son corps prend la sienne")
    posed.clear()
    check(not space["set_near"](None, "contremaitre", {}) and not space["set_near"](None, "epee_inconnue", images) and not posed,
          "script : image manquante ou modèle sans matière, l'instance garde son rendu")

    def cost(broken):
        return lambda mat: engine.types_simple(num_pixel_shader_instructions=0 if broken(mat) else 500, num_samplers=8, num_pixel_texture_samples=7)
    engine.types_simple = lambda **k: type("Cout", (), k)
    near = lambda mat: any(e.props.get("description") == "Matiere couleur" for e in mat.nodes)
    for label, broken, wants_near, errors, warnings in (("maître accepté", lambda m: False, True, 0, 0), ("maître refusé", near, False, 1, 0),
                                                        ("coût jamais donné", lambda m: True, True, 0, 1), ("maître refusé même simple", lambda m: True, False, 1, 0)):
        known = [{"cout": {"instructions": 700}}] if label == "maître refusé même simple" else []
        engine.cost, report = cost(broken), {"masters": known, "errors": [], "warnings": []}
        got = space["checked_master"](report, "essai", False)
        check(near(got) == wants_near and len(report["errors"]) == errors and len(report["warnings"]) == warnings
              and all("compilation non vérifiée" in w for w in report["warnings"]), "script : {}, matière de près {}".format(label, "gardée" if wants_near else "retirée et signalée"))


def check_master(data):
    made = faux_moteur.masters(lambda space, engine: check_script(data, space, engine))
    lib = faux_moteur.compiler()
    if not lib:
        print("info     HLSL NON compilé (slangpy absent) : pip install slangpy pour le faire")
    made.pop("essai", None)
    for name, mat in made.items():
        loose = [e.props.get("description") for e in mat.nodes if e.cls == "Custom" and any(p.props["input_name"] not in e.links for p in e.props["inputs"])]
        check(not loose, "{} : nœuds HLSL entièrement branchés {}".format(name, loose or ""))
        # Un shader de lancer de rayons n'a ni Sample ni ddx : un seul suffit pour que le maître ne compile plus (corps blancs, 30/12)
        raster = [e.props.get("description") for e in mat.nodes if e.cls == "Custom"
                  and re.search(r"\.Sample(Bias|Cmp)?\s*\(|\bdd[xy](_fine|_coarse)?\s*\(|\bfwidth\s*\(|\bclip\s*\(", re.sub(r"//[^\n]*", "", e.props["code"]))]
        check(not raster, "{} : aucun nœud HLSL réservé au pixel shader {}".format(name, raster or ""))
        wrong = [e.cls for e in mat.nodes for src, _ in e.links.values() if src.cls.startswith("PreSkinned") and e.cls != "VertexInterpolator"]
        check(not wrong, "{} : position et normale d'avant l'animation portées par un VertexInterpolator {}".format(name, wrong or ""))
        for prop in ("MP_BASE_COLOR", "MP_ROUGHNESS", "MP_METALLIC", "MP_NORMAL", "MP_EMISSIVE_COLOR", "MP_SPECULAR"):
            if prop not in mat.pins:
                check(False, "{} : {} branché".format(name, prop))
        if lib:
            try:
                plain = name == "sans_matiere"
                for level, far, top in (("Default", False, BASSE if plain else SIMPLE if "Ordinaire" in name else COMPLET), ("Default", True, LOIN), ("Medium", False, SIMPLE), ("Low", False, BASSE)):
                    cost, reads = faux_moteur.measure(lib, faux_moteur.shader(mat, level, far))
                    limit = top[0] + (FONTE if "Dissolution" in name else 0) + (RANG if "Dissolution" in name or "Ordinaire" in name else 0)
                    check(cost <= limit and reads <= top[1], "{} {}{} : compile, {} calculs (plafond {}), {} lectures écrites".format(
                        name, {"Default": "Haute", "Medium": "Moyenne", "Low": "Basse"}[level], ", de loin" if far else "", cost, limit, reads))
            except RuntimeError as error:
                check(False, "{} : HLSL refusé : {}".format(name, error))
    names = {plain: {e.props["parameter_name"] for e in made[m].nodes if "parameter_name" in e.props}
             for plain, m in ((False, "M_BS_Personnage"), (True, "M_BS_Personnage_Ordinaire"))}
    for mid in data["modeles"]:
        known = names[data["modeles"][mid].get("niveau") == "simple"]
        p = matiere_regles.parametres(mid, data)
        asked = set(p["scalars"]) | set(p["vectors"]) | {"Planche" + s for s in p["planches"]} | {"Matiere", "Bruit"} | ({"Pieces"} if p["pieces"] else set())
        check(asked <= known, "{} : {} paramètres connus du maître {}".format(mid, len(asked), sorted(asked - known) or ""))


# --- Images --------------------------------------------------------------------------------------------------------------

def check_images(data):
    used = {s["planche"] for m in data["modeles"].values() for s in m["emplacements"].values()}
    have = {f[:-4] for f in os.listdir(os.path.join(matiere_regles.SOURCES, "planches")) if f.endswith(".jpg")}
    check(used == have, "planches : toutes présentes, aucune inutile {}".format(sorted(used ^ have) or ""))
    credits = open(os.path.join(matiere_regles.SOURCES, "CREDITS.md"), encoding="utf-8").read()
    for name in sorted(used & have):
        px = np.asarray(Image.open(matiere_regles.planche(name)).convert("RGB"), dtype=np.float64)
        # Le bord comparé aux lignes les plus marquées de la planche : au-dessus de 1, un trait se verrait à chaque répétition
        rows, cols = np.abs(np.diff(px, axis=0)).mean((1, 2)), np.abs(np.diff(px, axis=1)).mean((0, 2))
        seam = max(np.abs(px[0] - px[-1]).mean() / np.percentile(rows, 99), np.abs(px[:, 0] - px[:, -1]).mean() / np.percentile(cols, 99))
        tilt = np.abs(px[..., :2].mean((0, 1)) / 255 - 0.5).max()
        ok = px.shape[:2] == (1024, 1024) and seam < 1.1 and tilt < 0.02 and 0.3 < px[..., 2].mean() / 255 < 0.7
        check(ok and name in credits, "{} : raccord {:.2f}, pente moyenne {:.3f}, ton moyen {:.2f}, source créditée".format(name, seam, tilt, px[..., 2].mean() / 255))
    px = np.asarray(Image.open(matiere_regles.BRUIT).convert("L"), dtype=np.float64) / 255
    seam = max(np.abs(px[0] - px[-1]).mean() / np.abs(np.diff(px, axis=0)).mean(), np.abs(px[:, 0] - px[:, -1]).mean() / np.abs(np.diff(px, axis=1)).mean())
    check(seam < 1.5 and abs(px.mean() - 0.5) < 0.05, "bruit : raccord {:.2f}, moyenne {:.2f}".format(seam, px.mean()))
    for mid in BOSSES:
        # La taille de 30 à 200 cm : ce qui distingue un boss depuis la caméra de jeu
        px = np.asarray(Image.open(matiere_regles.pieces(mid))).astype(int) - 128
        inside = np.asarray(Image.open(matiere_regles.masque(mid)).resize(px.shape[1::-1], Image.NEAREST))[..., :3].max(2) > 240
        share = {"relief": (np.abs(px[inside][:, :2]).max(1) > 12).mean(), "nuance": (np.abs(px[inside][:, 2]) > 12).mean(), "coulures": (px[inside][:, 3] < -40).mean(),
                 "nu": (px[inside][:, 3] > 40).mean()}
        check(px.shape == (4096, 4096, 4) and share["relief"] > 0.025 and 0.15 < share["nuance"] < 0.75 and share["nu"] < 0.08,
              "{} : pièces posées, {}".format(mid, ", ".join("{} {:.0%}".format(k, v) for k, v in share.items())))
    with open(os.path.join(TOOLS, "matieres", "masques.json"), encoding="utf-8") as f:
        bake = json.load(f)
    for mid, own in data["modeles"].items():
        path = matiere_regles.masque(mid)
        if not os.path.exists(path):
            check(False, "{} : masque présent".format(mid))
            continue
        px = np.asarray(Image.open(path))
        full = {s: float((px[..., i] > 240).mean()) for i, s in enumerate(matiere_regles.SLOTS)}
        missing = [s for s in full if full[s] > 0.02 and s not in own["emplacements"]]
        empty = [s for s in own["emplacements"] if full[s] < 0.002]
        check(px.shape == (1024, 1024, 4) and sum(full.values()) > bake.get(mid, {}).get("plein_min", 0.7) and not missing and not empty,
              "{} : masque plein à {:.0%} ({})".format(mid, sum(full.values()), ", ".join("{} {:.0%}".format(k, v) for k, v in full.items())))


def texel_density(mid, model):
    """Pixels de carte par cm à la taille du jeu, médiane pondérée par la surface."""
    path = game_glb(model)
    gltf, binary = glb_np.load(path)
    body = glb_np.body(gltf, binary)
    image = glb_np.image(gltf, binary, path, body["materiau"]["pbrMetallicRoughness"]["baseColorTexture"])
    tri, uv = body["p"][body["faces"]], body["uv"][body["faces"]] * np.array(image.size)
    area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1) / 2 * (100 * matiere_regles.echelle(mid)) ** 2
    a, b = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
    ratio = np.sqrt(np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) / 2 / np.maximum(area, 1e-9))
    order = np.argsort(ratio)
    return float(ratio[order][np.searchsorted(np.cumsum(area[order]), area.sum() / 2)])


def check_density(data):
    ms = models()
    for mid in BOSSES:
        before = texel_density(mid, ms[mid])
        slots = data["modeles"][mid]["emplacements"]
        after = {k: 1024 / s["carreau_cm"] for k, s in slots.items()}
        check(min(after.values()) >= DENSITY_MIN,
              "{} : densité {:.2f} px/cm → {}".format(mid, before, ", ".join("{} {:.1f}".format(k, v) for k, v in after.items())))
    lead = [max(data["modeles"][b]["emplacements"].items(), key=lambda kv: accorder_part(b, kv[0]))[1]["planche"] for b in BOSSES]
    first = [data["modeles"][b]["emplacements"]["A"]["planche"] for b in BOSSES]
    check(len(set(first)) == 4 and len(set(lead)) >= 3, "quatre boss, quatre planches propres : {}".format(", ".join(first)))


def accorder_part(mid, slot):
    return MESURES[mid]["avant"].get(slot, {}).get("part", 0)


# --- Finition commune ----------------------------------------------------------------------------------------------------

def inside(value, bounds, margin=0.0):
    return bounds[0] - margin - 1e-6 <= value <= bounds[1] + margin + 1e-6


def check_clarity(mid, own, r):
    """Clarté au Radôme, avant et après : la teinte seule ne voit pas une bille de métal sombre devenue pâle."""
    before, after = calcul.clarte(r["base"], r["metal"], r["rugosite"]), calcul.clarte(r["couleur"], r["met"], r["rug"])
    for i, slot in enumerate(matiere_regles.SLOTS):
        at = r["slot"] == i
        if slot not in own["emplacements"] or not at.any():
            continue
        w = r["poids"][at] / r["poids"][at].sum()
        mean, kept = float((after[at] * w).sum() / (before[at] * w).sum()), float(w[np.abs(np.log(after[at] / before[at])) < np.log(CLARTE_ECART)].sum())
        crystal = own["emplacements"][slot]["famille"] == "cristal"
        check(CLARTE[0] <= mean <= CLARTE[1] and (kept >= CLARTE_CRISTAL or not crystal),
              "{} {} : clarté au Radôme x{:.2f}{}".format(mid, slot, mean, ", tenue sur {:.0%} du cristal".format(kept) if crystal else ""))


def check_folds(data):
    """L'ondulation des planches ne doit ni les replier ni les étirer. Les ennemis ordinaires n'en ont pas (un seul plan)."""
    for mid, own in data["modeles"].items():
        path = game_glb(models()[mid])
        if own.get("niveau") == "simple" or not path:
            continue
        fold, stretch = calcul.torsion(mid, path, data)
        check(fold < 0.0005 and stretch < ETIRE_MAX, "{} : planches repliées {:.1%}, étirées plus de 2 fois {:.1%}".format(mid, fold, stretch))


def flash_of(tmp):
    """Force de l'éclat (0 à 1) en des points de peau : RIM_LOOK de setup_aaa_materials.py, compilé tel quel."""
    with open(os.path.join(TOOLS, "setup_aaa_materials.py"), encoding="utf-8") as f:
        look = next(n.value.value for n in ast.parse(f.read()).body if isinstance(n, ast.Assign) and getattr(n.targets[0], "id", "") == "RIM_LOOK")
    with open(os.path.join(tmp, "eclat.cpp"), "w", encoding="utf-8") as f:
        f.write(calcul.CPP.split("FONCTIONS")[0] + """
static float3& operator-=(float3& a, float3 b) { return a = a - b; }
static float length(float3 a) { return std::sqrt(dot(a, a)); }
static float saturate(float x) { return min(max(x, 0), 1); }
static float3 look(float3 Color, float Facing, float3 P, float3 At, float3 Dir, float Strength, float Core, float Sharpness, float Reach, float Far) {""" + look + """}
#define V(p) float3((p)[0], (p)[1], (p)[2])
extern "C" void eclat(int n, const float* p, const float* at, const float* dir, float reach, float* out)
{ for (int i = 0; i < n; ++i) out[i] = look(float3(1, 1, 1), 1, V(p + 3 * i), V(at), V(dir), 0, 1, 2, reach, 0).x; }
""")
    subprocess.run(["g++", "-O2", "-shared", "-fPIC", "-w", "-o", os.path.join(tmp, "eclat.so"), os.path.join(tmp, "eclat.cpp")], check=True)
    lib = ctypes.CDLL(os.path.join(tmp, "eclat.so"))

    def run(points, at, along, reach):
        p, a, d, out = (np.ascontiguousarray(v, np.float32) for v in (points, at, along, np.zeros(len(points))))
        lib.eclat(len(p), *(v.ctypes.data_as(ctypes.c_void_p) for v in (p, a, d)), ctypes.c_float(reach), out.ctypes.data_as(ctypes.c_void_p))
        return out
    return run


def check_flash(tmp):
    """Le point touché se calcule sur la capsule, plus large que le corps : l'éclat doit quand même se voir sur la peau."""
    flash = flash_of(tmp)
    rim = load("unreal", "BestSlayer", "Data", "reglages", "feedback.json")["rim"]
    for mid in BOSSES:
        body = glb_np.body(*glb_np.load(game_glb(models()[mid])))
        tri = np.stack([body["p"][:, 0], -body["p"][:, 2], body["p"][:, 1]], 1)[body["faces"]] * 100 * matiere_regles.echelle(mid)
        normal = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        normal /= np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-9)
        middle, best = tri.mean(1), {}
        middle[:, 2] -= tri[..., 2].min()
        for name, turn in (("face", 0), ("côté", 90), ("côté droit", -90), ("dos", 180)):
            at, along = matiere_regles.contact(mid, turn)
            seen = normal @ np.array(along) > 0.3
            best[name] = float(flash(middle[seen], np.array(at) * 100, along, matiere_regles.portee(mid, rim)).max())
        check(min(best.values()) >= ECLAT_MIN, "{} : éclat d'un coup sur la peau, {}".format(mid, ", ".join("{} {:.2f}".format(k, v) for k, v in best.items())))


def check_finish(data):
    """La finition jugée sur ce que la matière donne, usure, crasse et poudre comprises ; le métal mis à nu est compté à part."""
    families, ms = data["familles"], models()
    for mid, own in data["modeles"].items():
        first, last = MESURES[mid]["avant"], MESURES[mid]["apres"]
        check(MESURES[mid].get("empreinte") == accorder.stamp(mid, data), "{} : relevé à jour (sinon : accorder.py)".format(mid))
        if mid in BOSSES:
            whole = calcul.corps(mid, game_glb(ms[mid]), data, 512)
            check_clarity(mid, own, whole)
            fresh = accorder.after(whole)
            gap = max(abs(fresh[s][k] - last[s][k]) for s in fresh for k in fresh[s] if k != "ecart")
            check(set(fresh) == set(last) and gap < 0.01, "{} : recalculé, écart au relevé {:.3f}".format(mid, gap))
            last = fresh
        for name, slot in own["emplacements"].items():
            family, a, b = families[slot["famille"]], first[name], last[name]
            goal = min(max(a["luminance"], family["luminance"][0]), family["luminance"][1])
            check(inside(b["rugosite"], family["rugosite"]) and (slot["metal"] < 0 or inside(b["metal"], family["metal"], 0.005)) and inside(b["luminance"], family["luminance"], 0.002)
                  and b["saturation"] <= family["saturation_max"] + 0.02, "{} {} dans « {} » après usure : rugosité {:.2f} → {:.2f}, métal {:.2f} → {:.2f}, luminance {:.3f} → {:.3f}, saturation {:.2f}".format(
                      mid, name, slot["famille"], a["rugosite"], b["rugosite"], a["metal"], b["metal"], a["luminance"], b["luminance"], b["saturation"]))
            check(0.94 * goal <= b["luminance"] <= 1.5 * goal, "{} {} : ni assombri ni blanchi ({:.3f} → {:.3f})".format(mid, name, a["luminance"], b["luminance"]))
            check(b["teinte"] >= (TEINTE_CRISTAL if slot["famille"] == "cristal" else TEINTE_MIN) and b["ecart"] <= ECART_MAX and b["nu"] <= NU_MAX,
                  "{} {} : garde sa couleur sur {:.0%} (écart moyen {:.1f}), {:.0%} à nu".format(mid, name, b["teinte"], b["ecart"], b["nu"]))
            if own.get("tenue"):
                check(own["tenue"] - 1e-6 <= slot["accord"]["gain"] <= 1 / own["tenue"] + 1e-6, "{} {} : couleur d'origine tenue".format(mid, name))
    dust = {m: data["modeles"][m]["poudre"]["force"] for m in data["modeles"]}
    clean = [m + " " + s for m, own in data["modeles"].items() for s, v in own["emplacements"].items() if v["famille"] == "cristal" and (dust[m].get(s, 0) or v["usure"])]
    check(not clean, "cristal : ni poudre ni usure {}".format(clean or ""))


def linear(color):
    """« #RRGGBB » ou triplet sRGB de 0 à 1 → linéaire."""
    return material_look.tint_linear(color) if isinstance(color, str) else tuple(material_look.srgb_to_linear(c) for c in color)


def decor():
    """{(lieu, surface): (rugosité, métal, couleur linéaire ou None)} lu dans les données et le code des décors."""
    import fonderie_look
    out = {("fonderie", k): (sum(v["rough"]) / 2, v["metal"], v["albedo"]) for k, v in fonderie_look.SURFACES.items()}
    for key, v in load("unreal", "BestSlayer", "Data", "hub_materials.json").items():
        if isinstance(v, dict):
            out[("hub", key[7:])] = (sum(v["rugosite"]) / 2, v["metal"], None)
    islands = load("assets", "data", "arena_radome.json")["islands"]
    with open(os.path.join(TOOLS, "arena", "radome", "build_radome.py"), encoding="utf-8") as f:
        tree = ast.parse(f.read())
    flat = next(n.value for n in ast.walk(tree) if isinstance(n, ast.Assign) and getattr(n.targets[0], "id", "") == "flat")

    def val(node):
        if isinstance(node, ast.Call):      # float(islands["metal_metallic"])
            return float(islands[node.args[0].slice.value])
        try:
            return ast.literal_eval(node)
        except ValueError:
            return None
    for k, v in zip(flat.keys, flat.values):
        tint, rough, metal, _wear = (val(e) for e in v.elts)
        out[("radome", k.value)] = (rough, metal, linear(tint) if tint else None)
    out.update(cour())
    return out


def cour():
    """Surfaces de la Cour de l'Astrolabe, de nuit et de jour : les appels `surface` et `make` de build_cour.py évalués, avec la moyenne des photos
    de pierre et de dalles. Métal : l'instance ; pierre et sol : couleur de la photo × teinte ; étoffe : teinte × pli moyen."""
    with open(os.path.join(TOOLS, "arena", "cour", "build_cour.py"), encoding="utf-8") as f:
        tree = ast.parse(f.read())

    def photo(*p):
        return np.asarray(Image.open(os.path.join(ROOT, "assets", "textures", *p)).convert("RGB").resize((256, 256), Image.BOX), dtype=np.float64) / 255

    def lin(px):
        return np.where(px > 0.04045, ((px + 0.055) / 1.055) ** 2.4, px / 12.92).reshape(-1, 3).mean(0)
    arena = load("assets", "data", "arena_layout.json")
    env = {"st": arena["floor_stone"], "slabs": load("assets", "data", "arena_waves.json")["gate_slabs"], "place": "Nuit"}
    st = env["st"]
    high = np.clip((photo("pbr", "sol_dalles_cour", "height.jpg") - st["wear_level"]) / (1 - st["wear_level"]), 0, 1)
    polish = st["wear_polish"] * (high * high * (3 - 2 * high)).mean()
    kinds = {"stone": (photo("arena", "pierre_rough.png").mean(), lin(photo("arena", "pierre_albedo.png"))),
             "floor": (photo("pbr", "sol_dalles_cour", "rough.jpg").mean() - polish, lin(photo("pbr", "sol_dalles_cour", "albedo.jpg"))),
             "cloth": (0.93, np.ones(3))}
    metal = next({**ast.literal_eval(n.args[2]), **ast.literal_eval(n.args[3])} for n in ast.walk(tree)
                 if isinstance(n, ast.Call) and getattr(n.func, "id", "") == "surface" and n.args[0].value == "M_Cour_Metal")
    drap = next(k.value for n in ast.walk(tree) if isinstance(n, ast.Call) and getattr(n.func, "id", "") == "surface" and n.args[0].value == "M_Cour_Etoffe"
                for k in n.keywords if k.arg == "vectors")
    out = {}
    for when, look in (("", arena["lighting_peint"]), (" (jour)", arena["lighting_peint_jour"])):
        lit = not when
        env.update({"lit": lit, "look": look, "pale": look["stone_pale_tint"] if lit else "#9F9482", "mid": look["stone_mid_tint"] if lit else "#7B7364",
                    "edge": 0, "inside": 0, "cloth": 0, "bleach": 0})
        for n in ast.walk(tree):
            if not (isinstance(n, ast.Call) and getattr(n.func, "id", "") == "make" and getattr(n.args[1], "id", "") in ("metal", "stone", "floor", "cloth")):
                continue
            kind, own = n.args[1].id, dict(metal) if n.args[1].id == "metal" else {"Tint": ast.literal_eval(drap)["Tint"]}
            for block in n.args[2:4]:
                own.update(eval(compile(ast.Expression(block), "build_cour.py", "eval"), {"__builtins__": {}}, env))      # noqa: S307 — source du dépôt
            tint = np.array(linear(own["Tint"][:3] if not isinstance(own["Tint"], str) else own["Tint"]))
            if kind == "metal":
                out[("cour", n.args[0].value + when)] = (own["Rough"], own["Metal"], tuple(tint))
            else:
                rough, base = kinds[kind]
                out[("cour", n.args[0].value + when)] = (float(rough), 0.0, tuple(base * tint * own.get("Value", 1.0)))
    return out


def check_decor(data):
    seen, rules = decor(), data["decors"]
    for key, (rough, metal, color) in sorted(seen.items()):
        family = rules.get(key[0], {}).get(key[1])
        if family is None:
            check(False, "décor {} {} : rangé dans une famille (matieres.json > decors)".format(*key))
            continue
        if family == "hors":
            continue
        f = data["familles"][family]
        lum = float(np.dot(color, accorder.LUM)) if color else None
        ok = inside(rough, f["rugosite"]) and inside(metal, f["metal"]) and (lum is None or inside(lum, f["luminance"], 0.02))
        check(ok, "décor {} {} dans « {} » : rugosité {:.2f}, métal {:.2f}{}".format(*key, family, rough, metal, "" if lum is None else ", luminance {:.3f}".format(lum)))
    ghosts = [(p, s) for p in rules if not p.startswith("_") for s in rules[p] if (p, s) not in seen]
    check(not ghosts, "décors : aucune surface disparue {}".format(ghosts or ""))


# --- Maillages denses ----------------------------------------------------------------------------------------------------

def check_dense(tmp):
    with open(os.path.join(TOOLS, "import_models.py"), encoding="utf-8") as f:
        source = f.read()
    budget = ast.literal_eval(source[source.index("BUDGETS = ") + 10:].split("\n", 1)[0])["enemies"]
    check(budget[1] == 2048, "import : cartes des ennemis gardées en 2048")
    with open(os.path.join(TOOLS, "prepare-models.ps1"), encoding="utf-8-sig") as f:
        script = f.read()
    check(0 < script.index('"glb_rest_pose.py"') < script.index('"glb_dense_mesh.py"') < script.index('"glb_add_relief.py"'),
          "prepare-models.ps1 : maillage dense posé après la pose de repos, avant le relief")
    for mid, model in models().items():
        if not model.get("dense"):
            continue
        glb = os.path.join(tmp, mid + "_dense.glb")
        shutil.copy(game_glb(model), glb)
        old = glb_np.body(*glb_np.load(glb))
        glb_dense_mesh.replace_mesh(mid, glb)
        size = os.path.getsize(glb)
        new = glb_np.body(*glb_np.load(glb))
        again = glb_dense_mesh.replace_mesh(mid, glb)
        reach = max(np.abs(old["p"].min(0) - new["p"].min(0)).max(), np.abs(old["p"].max(0) - new["p"].max(0)).max())
        n = len(new["faces"])
        check(14900 <= n <= budget[0] and again == 0 and os.path.getsize(glb) == size,
              "{} : {} → {} triangles, un second passage ne change rien".format(mid, len(old["faces"]), n))
        check(reach < 0.05 and new["faces"].max() < len(new["p"]) and np.isfinite(new["p"]).all() and np.abs(new["poids"].sum(1) - 1).max() < 0.02
              and np.abs(np.linalg.norm(new["n"], axis=1) - 1).max() < 0.02 and new["os"].max() <= old["os"].max(),
              "{} : même corps (bornes à {:.1f} cm près), poids et normales valides".format(mid, reach * 100))


        light, dense = etirement.stretch(game_glb(model)), etirement.stretch(glb)
        worst = [max(v[0] for v in s[0].values()) for s in (light, dense)]
        idle = [s[0].get("idle", (0,))[0] for s in (light, dense)]
        check(worst[1] <= min(max(worst[0], 7.0), 25.0) and idle[1] <= idle[0] + 3.0,
              "{} : pire étirement {:.0f} cm (modèle du jeu {:.0f}), au repos animé {:.0f} cm (jeu {:.0f})".format(mid, worst[1], worst[0], idle[1], idle[0]))
        check(model.get("lod_triangles") == [5000, 1800] and model.get("lods") == 3, "{} : niveaux réduits à 5 000 et 1 800 triangles".format(mid))
    # Relevé des niveaux (import_models.py) : la moitié et le quart du moteur sont signalés, les taux voulus passent
    space = {"LOD_TOLERANCE": 0.35}
    exec(compile(source[source.index("def lod_report("):source.index("def make_lods(")], "import_models.py", "exec"), space)      # noqa: S102 — source du dépôt
    good, bad = (space["lod_report"](v, 18000, [5000, 1800])["verdict"] for v in ([29000, 8300, 3000], [29000, 14500, 7200]))
    check((good, bad) == ("ok", "a_verifier"), "import : rapport des niveaux, taux voulus « {} », moitié et quart « {} »".format(good, bad))
    with open(os.path.join(TOOLS, "matin.ps1"), encoding="utf-8-sig") as f:
        limit = int(re.search(r"\$ScriptLimit\s*=\s*(\d+)", f.read()).group(1))
    check(limit >= 600, "matin.ps1 : {} s laissées à chaque script".format(limit))


def main():
    global MESURES
    data = matiere_regles.charger()
    with open(accorder.MESURES, encoding="utf-8") as f:
        MESURES = json.load(f)
    tmp = tempfile.mkdtemp(prefix="bs-matieres-")
    try:
        check_master(data)
        check_images(data)
        check_density(data)
        check_finish(data)
        check_folds(data)
        check_flash(tmp)
        check_decor(data)
        check_dense(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("{} écart(s)".format(len(FAILS)))
    sys.exit(1 if FAILS else 0)


MESURES = {}
if __name__ == "__main__":
    main()
