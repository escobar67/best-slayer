"""Contrôle sans Unreal de la matière de près (V5), des maillages denses (V12) et de la finition commune (V16) ; module cloud « modeles ».

- le matériau maître est construit par le vrai setup_materials.py avec un faux moteur : tout branché, HLSL compilé et coût mesuré
  (avec slangpy ; sans lui, la compilation est annoncée comme NON faite) ;
- chaque paramètre posé par matieres.json existe dans le maître ; planches sans couture, masques pleins, densité en px/cm ;
- finition : héros, ennemis, boss ET décors dans les bornes de leur famille (matieres.json > familles) ;
- maillages denses : posés sur le vrai GLB, même corps, un second passage ne change rien.
Usage : python3 unreal/tools/check_matieres.py   (code de sortie 1 au premier écart)
"""
import ast
import json
import os
import shutil
import sys
import tempfile

import numpy as np
from PIL import Image

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(TOOLS, "..", ".."))
sys.path[:0] = [TOOLS, os.path.join(TOOLS, "matieres"), os.path.join(TOOLS, "arena", "fonderie")]
import accorder  # noqa: E402
import faux_moteur  # noqa: E402
import glb_dense_mesh  # noqa: E402
import glb_np  # noqa: E402
import matiere_regles  # noqa: E402
import material_look  # noqa: E402

FAILS = []
BOSSES = ("contremaitre", "grand_recycleur", "mere_crachat", "astrarique")
# Coût d'un maître (instructions SPIR-V de calcul, lectures écrites). Lectures faites par pixel : 4 cartes + 1 masque + 2 planches.
MAX_MATH, MAX_READS = 660, 11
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
    path = os.path.join(ROOT, "assets", "models", *model["path"].split("/")) + ".glb"
    return path if os.path.exists(path) else None


# --- Matériau maître ----------------------------------------------------------------------------------------------------

def check_script(data, space, engine):
    """Suite de setup_materials.py jouée avec le faux moteur : import des images, réglage des instances, repli d'un maître refusé."""
    mel, report = engine.MaterialEditingLibrary, {"masters": [], "errors": []}
    images = space["import_near_textures"](report)
    check(not report["errors"] and len(images) == len(data["modeles"]) + len({s["planche"] for m in data["modeles"].values() for s in m["emplacements"].values()}),
          "script : {} planches et masques importés {}".format(len(images), report["errors"] or ""))
    posed = {}
    for kind in ("texture", "scalar", "vector"):
        setattr(mel, "set_material_instance_{}_parameter_value".format(kind), lambda _mi, name, value: posed.__setitem__(name, value))
    for mid in data["modeles"]:
        posed.clear()
        check(space["set_near"](None, mid, images) and posed["Matiere"].name.endswith("T_Masque_" + mid), "script : {} habillé, {} paramètres".format(mid, len(posed)))
    check(space["set_near"](None, "fantassin", images, "d2fcd5e9_corps") and not space["set_near"](None, "fantassin", images, "EPEE_TRIPO"),
          "script : l'épée du Fantassin garde sa matière, son corps prend la sienne")
    posed.clear()
    check(not space["set_near"](None, "contremaitre", {}) and not space["set_near"](None, "epee_inconnue", images) and not posed,
          "script : image manquante ou modèle sans matière, l'instance garde son rendu")

    def cost(broken):
        return lambda mat: engine.types_simple(num_pixel_shader_instructions=0 if broken(mat) else 500, num_samplers=8, num_pixel_texture_samples=7)
    engine.types_simple = lambda **k: type("Cout", (), k)
    near = lambda mat: any(e.props.get("description") == "Matiere couleur" for e in mat.nodes)
    for label, broken, wants_near, errors in (("maître accepté", lambda m: False, True, 0), ("maître refusé", near, False, 1), ("coût jamais donné", lambda m: True, True, 0)):
        engine.cost, report = cost(broken), {"masters": [], "errors": []}
        got = space["checked_master"](report, "essai", False)
        check(near(got) == wants_near and len(report["errors"]) == errors, "script : {}, matière de près {}".format(label, "gardée" if wants_near else "retirée et signalée"))


def check_master(data):
    made = faux_moteur.masters(lambda space, engine: check_script(data, space, engine))
    lib = faux_moteur.compiler()
    if not lib:
        print("info     HLSL NON compilé (slangpy absent) : pip install slangpy pour le faire")
    made.pop("essai", None)
    for name, mat in made.items():
        loose = [e.props.get("description") for e in mat.nodes if e.cls == "Custom" and any(p.props["input_name"] not in e.links for p in e.props["inputs"])]
        check(not loose, "{} : nœuds HLSL entièrement branchés {}".format(name, loose or ""))
        wrong = [e.cls for e in mat.nodes for src, _ in e.links.values() if src.cls.startswith("PreSkinned") and e.cls != "VertexInterpolator"]
        check(not wrong, "{} : position et normale d'avant l'animation portées par un VertexInterpolator {}".format(name, wrong or ""))
        for prop in ("MP_BASE_COLOR", "MP_ROUGHNESS", "MP_METALLIC", "MP_NORMAL", "MP_EMISSIVE_COLOR", "MP_SPECULAR"):
            if prop not in mat.pins:
                check(False, "{} : {} branché".format(name, prop))
        if lib:
            try:
                cost, reads = faux_moteur.measure(lib, faux_moteur.shader(mat))
                limit = MAX_MATH + (280 if "Dissolution" in name else 0)
                check(cost <= limit and reads <= MAX_READS, "{} : compile, {} calculs (plafond {}), {} lectures écrites".format(name, cost, limit, reads))
            except RuntimeError as error:
                check(False, "{} : HLSL refusé : {}".format(name, error))
    known = {e.props["parameter_name"] for e in made["M_BS_Personnage"].nodes if "parameter_name" in e.props}
    for mid in data["modeles"]:
        p = matiere_regles.parametres(mid, data)
        asked = set(p["scalars"]) | set(p["vectors"]) | {"Planche" + s for s in p["planches"]} | {"Matiere"}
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
    for mid, own in data["modeles"].items():
        path = matiere_regles.masque(mid)
        if not os.path.exists(path):
            check(False, "{} : masque présent".format(mid))
            continue
        px = np.asarray(Image.open(path))
        full = {s: float((px[..., i] > 240).mean()) for i, s in enumerate(matiere_regles.SLOTS)}
        missing = [s for s in full if full[s] > 0.02 and s not in own["emplacements"]]
        empty = [s for s in own["emplacements"] if full[s] < 0.002]
        check(px.shape == (1024, 1024, 4) and sum(full.values()) > 0.7 and not missing and not empty,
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
    return MESURES[mid].get(slot, {}).get("part", 0)


# --- Finition commune ----------------------------------------------------------------------------------------------------

def inside(value, bounds, margin=0.0):
    return bounds[0] - margin - 1e-6 <= value <= bounds[1] + margin + 1e-6


def check_finish(data):
    families = data["familles"]
    ms = models()
    for mid, own in data["modeles"].items():
        if own.get("tenue"):
            gains = [s["accord"]["gain"] for s in own["emplacements"].values()]
            check(all(own["tenue"] - 1e-6 <= g <= 1 / own["tenue"] + 1e-6 for g in gains), "{} : couleur d'origine tenue (gains {})".format(mid, gains))
        for name, slot in own["emplacements"].items():
            family, got = families[slot["famille"]], MESURES[mid][name]
            due = accorder.tune(got, family, own.get("tenue"))
            due["compense"] = accorder.compensate(mid, name, own, got["luminance"], due["gain"])
            check(slot.get("accord") == due, "{} {} : accord à jour".format(mid, name))
            body, other = accorder.wear(mid, name, own)
            before = got["luminance"] * due["gain"]
            worn = before * due["compense"] * body + other
            top = min(family["luminance"][1], 1.45 * before if own.get("tenue") else 1.0)   # apparence tenue : pas plus clair non plus
            check(worn >= 0.97 * before and worn <= top,
                  "{} {} : l'usure et la crasse n'assombrissent pas, et restent dans la famille ({:.3f} → {:.3f})".format(mid, name, before, worn))
            r = accorder.result(got, slot)
            check(inside(r["rugosite"], family["rugosite"]) and inside(r["metal"], family["metal"]) and inside(r["luminance"], family["luminance"], 0.002)
                  and r["saturation"] <= family["saturation_max"] + 0.02 and r["ecart_rugosite"] <= family["ecart_rugosite_max"] + 0.002,
                  "{} {} dans « {} » : rugosité {:.2f} → {:.2f}, métal {:.2f} → {:.2f}, luminance {:.3f} → {:.3f}, saturation {:.2f}".format(
                      mid, name, slot["famille"], got["rugosite"], r["rugosite"], got["metal"], r["metal"], got["luminance"], r["luminance"], r["saturation"]))
        model = ms[mid]
        if game_glb(model) and not model.get("relief"):
            fresh = accorder.measure(mid, game_glb(model))
            gap = max(abs(fresh[s][k] - MESURES[mid][s][k]) for s in fresh for k in fresh[s])
            check(gap < 0.02, "{} : relevés à jour (écart max {:.3f})".format(mid, gap))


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
    with open(os.path.join(TOOLS, "arena", "cour", "build_cour.py"), encoding="utf-8") as f:
        tree = ast.parse(f.read())
    base = {}
    for n in ast.walk(tree):
        if isinstance(n, ast.Call) and getattr(n.func, "id", "") == "surface" and n.args[0].value == "M_Cour_Metal":
            base = {**ast.literal_eval(n.args[2]), **ast.literal_eval(n.args[3])}
    for n in ast.walk(tree):
        if isinstance(n, ast.Call) and getattr(n.func, "id", "") == "make" and getattr(n.args[1], "id", "") == "metal":
            own = dict(base)
            for block in n.args[2:4]:      # les valeurs calculées (selon l'heure) ne sont pas des matières : ignorées
                own.update({k.value: ast.literal_eval(v) for k, v in zip(block.keys, block.values) if not isinstance(v, (ast.IfExp, ast.Name))})
            out[("cour", n.args[0].value)] = (own["Rough"], own["Metal"], linear(own["Tint"]))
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
        check_decor(data)
        check_dense(tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("{} écart(s)".format(len(FAILS)))
    sys.exit(1 if FAILS else 0)


MESURES = {}
if __name__ == "__main__":
    main()
