"""Contrôle sans Unreal la cohérence des modèles (tests cloud, module « modeles ») : models.json ↔ presentation.json ↔
JSON du jeu ↔ GLB du dépôt. Sort en erreur (code 1) au premier écart listé.

- chaque modèle de presentation.json a son entrée dans models.json (même path, même tag) ;
- échelle : value_at_export de models.json = valeur lue aujourd'hui dans les JSON du jeu (heroes/<id>.json >
  stature.scale, bosses.json > <boss>.model.scale), et = scale de repli de presentation.json ;
- source : le GLB (ou la scène Godot exportée) existe dans assets/models/ ;
- GLB du dépôt (boss, ennemis, accessoires) : tous les required_clips sont dans le fichier ;
- héros : chaque clip de hero_clips est dans required_clips (donc vérifié à l'import), le script d'export existe ;
- accessoires : chaque props d'un modèle de presentation.json désigne un modèle de models.json ;
- corps : capsule valide (rayon ≤ demi-hauteur) ; body.shape = forme du .tscn du jeu (type, tailles, centre) ;
- boss : bosses.json > <boss> > model > scene et > props = path des modèles de models.json ;
- GLB du dépôt : native_height_m et pivot_bottom_m mesurés à ±5 % / ±2 cm, parts = nœuds maillés du GLB ;
- sens : l'avant d'un personnage est en +Z glTF (orteil devant la cheville, pattes avant devant les pattes arrière),
  comme le Fantassin, que mesh_yaw_deg (−90) tourne vers +X dans Unreal ;
- modèles « godot_export » : si Godot 4.7.2 est là ($GODOT, sinon ~/.cache/best-slayer/godot-4.7.2/), ils sont
  exportés dans un dossier temporaire puis contrôlés comme les autres (hauteur, clips, sens, pièces).
- étoffes : un héros dont la cape est activée (heroes/<id>.json > cape ou Data/etoffes.json > heroes) a ses os d'étoffe
  dans le modèle préparé, sans qu'un os ni un clip du jeu ait bougé (glb_cloth.py), sans triangle étiré en rideau
  (plus de 3 fois et de 6 cm dans les clips du héros) ni miette flottante (glb_cloth_fit.py, essayé ici sur un cas connu) ;
- corps des héros : chez l'hôte, chez l'invité, au hub et au tutoriel, tous passent par UBSModelPresenter, qui leur pose
  l'étoffe (BSHeroDress) ; aucun autre fichier ne remet le lecteur de clips simple sur un héros ;
Usage : python3 unreal/tools/check_models.py
        python3 unreal/tools/check_models.py --etoffes <id> <fichier.glb>   (étoffe seule, après prepare-models.ps1)
        python3 unreal/tools/check_models.py --sens <fichier.glb>...   (sens seul, après prepare-models.ps1)
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

import glb_cloth
import glb_cloth_fit
import glb_materials
from glb_webp_to_png import read_glb

TOOLS = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(TOOLS, "..", ".."))
DATA = os.path.join(REPO, "assets", "data")


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def res_path(res):
    return os.path.join(REPO, res.replace("res://", "", 1))


def game_scale_now(model):
    ref = model.get("game_scale", {})
    source, key = ref.get("file", ""), ref.get("key", "")
    if source.startswith("heroes/") and key == "stature.scale":
        return float(load(os.path.join(DATA, source)).get("stature", {}).get("scale", 1.0))
    if source.startswith("heroes/") and key.startswith("orbit."):  # éclats de Sévère : orbit.size_first
        return float(load(os.path.join(DATA, source))["orbit"][key.split(".", 1)[1]])
    if source == "bosses.json" and key.endswith(".model.scale"):
        boss = key.split(".")[0]
        return float(load(os.path.join(DATA, "bosses.json"))[boss]["model"]["scale"])
    return None


def clip_names(glb_path):
    gltf, _ = read_glb(glb_path)
    return {a.get("name", "") for a in gltf.get("animations", [])}


def hero_clip_values(clips):
    for key, value in clips.items():
        if key in ("run_speed_ref_ms", "hold_s") or key.endswith("_from") or key.startswith("_"):
            continue
        for clip in value if isinstance(value, list) else [value]:
            if isinstance(clip, str) and clip:
                yield key, clip


def tscn_body(path):
    """Forme du CollisionShape3D posé sur la racine d'une scène .tscn : type, tailles, centre en hauteur (m)."""
    text = open(path, encoding="utf-8").read()
    node = re.search(r'\[node name="[^"]+" type="CollisionShape3D" parent="\."\]\n(.*?)(?:\n\n|\n\[)', text, re.S)
    if node is None:
        raise ValueError("aucun CollisionShape3D posé sur la racine de " + path)
    body = node.group(1)
    shape_id = re.search(r'shape = SubResource\("([^"]+)"\)', body).group(1)
    center = 0.0
    m = re.search(r"position = Vector3\(([^)]*)\)", body) or re.search(r"transform = Transform3D\(([^)]*)\)", body)
    if m:
        values = [float(v) for v in m.group(1).split(",")]
        center = values[1] if len(values) == 3 else values[10]
    sub = re.search(r'\[sub_resource type="(\w+)" id="%s"\]\n(.*?)(?:\n\n|\n\[|$)' % re.escape(shape_id), text, re.S)
    kind = {"BoxShape3D": "box", "CylinderShape3D": "cylinder", "CapsuleShape3D": "capsule"}.get(sub.group(1), sub.group(1))
    props = dict(re.findall(r"^(\w+) = (.+)$", sub.group(2), re.M))
    out = {"type": kind, "center_y": center}
    if "size" in props:
        out["size"] = [float(v) for v in re.search(r"\(([^)]*)\)", props["size"]).group(1).split(",")]
    for key in ("radius", "height"):
        if key in props:
            out[key] = float(props[key])
    return out


def glb_bounds(path):
    """(bas, haut) en m du corps du GLB (même calcul que import_models.py > body_bounds)."""
    sys.modules.setdefault("unreal", type(sys)("unreal"))
    namespace = {"__file__": os.path.join(TOOLS, "import_models.py")}
    source = open(os.path.join(TOOLS, "import_models.py"), encoding="utf-8").read().replace("\nmain()\n", "\n")
    exec(compile(source, "import_models.py", "exec"), namespace)  # noqa: S102 — fichier du dépôt, sans main()
    low, high = namespace["body_bounds"](path)
    return low / 100.0, high / 100.0


def glb_mesh_nodes(path):
    gltf, _ = read_glb(path)
    return {n.get("name") for n in gltf.get("nodes", []) if "mesh" in n}


# Repères avant / arrière (os du squelette) : (arrière, avant). L'avant doit être en +Z glTF.
# Humanoïdes : orteil devant la cheville ; Mère-Crachat, Tireur : pattes avant ; corps sans jambes utiles : Grand
# Recycleur (aimant devant le buste), Astrarique (lune avant / lune arrière), Tank (pagne devant le torse), Soigneur (pans de robe), Volant et Fissureur
# (tête devant la queue). Le Pétard,
# rond et symétrique, n'a pas de repère.
FORWARD_MARKS = [(r"leftfoot$", r"lefttoe(base|_end)?$"), (r"^foot_b_l$", r"^foot_f_l$"), (r"^leg_bl$", r"^leg_fl$"),
                 (r"^chest$", r"^magnet$"), (r"^moon_b$", r"^moon_f$"), (r"^torso$", r"^rag$"),
                 (r"^robe_back$", r"^robe_front$"), (r"^tail(_1)?$", r"^head$")]


def _node_matrix(node):
    """Matrice 4×4 (listes, sans numpy : prepare-models.ps1 n'exige que Pillow) d'un nœud glTF."""
    if "matrix" in node:
        m = node["matrix"]
        return [[m[c * 4 + r] for c in range(4)] for r in range(4)]
    x, y, z, w = node.get("rotation", [0, 0, 0, 1])
    sx, sy, sz = node.get("scale", [1, 1, 1])
    tx, ty, tz = node.get("translation", [0, 0, 0])
    rot = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
           [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
           [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
    return [[rot[0][0] * sx, rot[0][1] * sy, rot[0][2] * sz, tx],
            [rot[1][0] * sx, rot[1][1] * sy, rot[1][2] * sz, ty],
            [rot[2][0] * sx, rot[2][1] * sy, rot[2][2] * sz, tz],
            [0.0, 0.0, 0.0, 1.0]]


def _mul(a, b):
    return [[sum(a[r][k] * b[k][c] for k in range(4)) for c in range(4)] for r in range(4)]


def forward_check(path):
    """(repère arrière, repère avant, écart en z glTF en m) du premier couple d'os trouvé, ou None sans repère."""
    gltf, _ = read_glb(path)
    nodes = gltf.get("nodes", [])
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}

    def world(i):
        matrix = _node_matrix(nodes[i])
        while i in parent:
            i = parent[i]
            matrix = _mul(_node_matrix(nodes[i]), matrix)
        return [matrix[0][3], matrix[1][3], matrix[2][3]]

    names = {re.sub(r"^mixamorig[:_]", "", n.get("name", "")).lower(): i for i, n in enumerate(nodes)}
    for back, front in FORWARD_MARKS:
        b = next((i for k, i in names.items() if re.search(back, k)), None)
        f = next((i for k, i in names.items() if re.search(front, k)), None)
        if b is not None and f is not None:
            return nodes[b]["name"], nodes[f]["name"], float(world(f)[2] - world(b)[2])
    return None


def find_godot():
    for path in (os.environ.get("GODOT", ""),
                 os.path.expanduser("~/.cache/best-slayer/godot-4.7.2/Godot_v4.7.2-stable_linux.x86_64")):
        if path and os.path.exists(path):
            return path
    return None


def godot_export(godot, model, folder):
    """Exporte un modèle « godot_export » comme prepare-models.ps1 (script, arguments), puis la pose de repos."""
    out = os.path.join(folder, os.path.basename(model["path"]) + ".glb")
    script = model.get("godot_script", "unreal/tools/export_fantassin_glb.gd")
    cmd = [godot, "--headless", "--path", REPO, "-s", script, "--"] + list(model.get("godot_args", [])) + [out]
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600, check=False)
    if not os.path.exists(out):
        return None
    subprocess.run([sys.executable, os.path.join(TOOLS, "glb_rest_pose.py"), out, out],
                   stdout=subprocess.DEVNULL, check=True)
    return out


def check_slots(mid, model, glb, errors):
    """Accessoires propres à Unreal : couleur et lueur passent par une texture (sinon gris argile, ou lueur éteinte car
    le maître multiplie par une texture noire), sauf emplacements déclarés dans bare_slots."""
    gltf, _ = read_glb(glb)
    names = [m.get("name", "") for m in gltf.get("materials", [])]
    for pattern in model.get("bare_slots", []):
        if not any(glb_materials.bare_expected({"bare_slots": [pattern]}, n) for n in names):
            errors.append("{} : bare_slots {} ne désigne aucun emplacement du GLB".format(mid, pattern))
    for mat in gltf.get("materials", []):
        name = mat.get("name", "")
        if "baseColorTexture" not in mat.get("pbrMetallicRoughness", {}) and not glb_materials.bare_expected(model, name):
            errors.append("{} / {} : pas de texture de couleur, ni de bare_slots qui le dise voulu".format(mid, name))
        if any(mat.get("emissiveFactor", [])) and "emissiveTexture" not in mat:
            errors.append("{} / {} : lueur sans texture d'émission, éteinte dans Unreal".format(mid, name))


def check_glb(mid, model, glb, errors):
    """Contrôles d'un GLB prêt (dépôt ou export Godot) : pièces, hauteur et pivot, clips, sens."""
    if model.get("source") == "unreal_props":
        check_slots(mid, model, glb, errors)
    if model.get("kind") == "static":
        missing = [p for p in model.get("parts", []) if p not in glb_mesh_nodes(glb)]
        if missing:
            errors.append("{} : parts sans maillage dans le GLB : {}".format(mid, ", ".join(missing)))
        return
    if "native_height_m" in model:
        low, high = glb_bounds(glb)
        bottom = float(model.get("pivot_bottom_m", 0.0))
        top = model["native_height_m"] + bottom
        if abs(low - bottom) > 0.02 or abs(high - top) > max(0.05 * model["native_height_m"], 0.02):
            errors.append("{} : GLB de {:.3f} à {:.3f} m, attendu {:.3f} à {:.3f} m".format(mid, low, high, bottom, top))
    if model.get("required_clips"):
        have = clip_names(glb)
        missing = [c for c in model["required_clips"] if c not in have]
        if missing:
            errors.append("{} : clips absents du GLB : {}".format(mid, ", ".join(missing)))
    if model.get("kind") != "prop":
        forward = forward_check(glb)
        if forward and forward[2] <= 0:
            errors.append("{} : regarde −Z glTF ({} à {:+.3f} m de {}) : il avancerait à reculons dans Unreal".format(
                mid, forward[1], forward[2], forward[0]))


def check_cloth_data(models, errors):
    """Capes activées sans étoffe, ou étape oubliée dans la chaîne : se voit même sans Godot."""
    spec = load(glb_cloth.SPEC)
    for mid in models:
        hero = os.path.join(DATA, "heroes", mid + ".json")
        cape = (load(hero).get("cape") or {}) if os.path.exists(hero) else {}
        if cape.get("enabled") and not (spec["heroes"].get(mid) or {}).get("sheets"):
            errors.append("{} : cape activée dans heroes/{}.json, sans chaînes dans etoffes.json : elle resterait raide".format(mid, mid))
    for mid, entry in spec["heroes"].items():
        # Le jeu n'éteint l'étoffe que pour un corps qui n'en a pas les os ; oublié sur un corps qui a sa cape, elle resterait raide
        glb = glb_materials.repo_glb(models[mid]) if mid in models else ""
        if entry.get("waiting") and os.path.exists(glb):
            bones = {n.get("name") for n in read_glb(glb)[0]["nodes"]}
            if bones & set(glb_cloth.expected_bones(spec, mid)):
                errors.append("etoffes.json > {} : waiting, alors que son GLB a des os d'étoffe".format(mid))
        names = glb_cloth.expected_bones(spec, mid)
        if mid not in models:
            errors.append("etoffes.json > {} : pas de modèle de ce nom".format(mid))
        if len(set(names)) != len(names):
            errors.append("etoffes.json > {} : deux chaînes du même nom".format(mid))
    with open(os.path.join(TOOLS, "prepare-models.ps1"), encoding="utf-8-sig") as f:
        if "glb_cloth.py" not in f.read():
            errors.append("prepare-models.ps1 n'appelle pas glb_cloth.py : les capes n'auraient pas d'os")


def check_cloth_tools(errors):
    """Les deux contrôles de glb_cloth_fit.py voient bien un rideau et une miette, et rien d'autre."""
    still = [1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0]
    away = still[:12] + [0.0, 0.3, 0.0, 1.0]
    points = [(0.0, 0.0, 0.0), (0.04, 0.0, 0.0), (0.0, 0.04, 0.0), (0.04, 0.04, 0.0), (0.5, 0.0, 0.0), (0.51, 0.0, 0.0), (0.5, 0.01, 0.0)]
    faces = [(0, 1, 2), (1, 2, 3), (4, 5, 6)]
    weights = [[(0, 1.0)], [(0, 1.0)], [(0, 1.0)], [(1, 1.0)]] + [[(1, 1.0)]] * 3
    if glb_cloth_fit.stretched(faces, points, points, weights, [[still, away]]) != {1}:
        errors.append("glb_cloth_fit.py : un triangle tendu entre deux os qui s'éloignent n'est plus vu, ou un sain est accusé")
    if glb_cloth_fit.crumbs(faces, points, 0.005, 2, lambda _: True) != {2}:
        errors.append("glb_cloth_fit.py : une miette isolée n'est plus vue, ou une pièce tenue est accusée")


def check_hero_bodies(errors):
    """Le héros local, ses alliés (hôte et invité), le hub et le tutoriel : même corps habillé, donc même étoffe."""
    source = os.path.join(TOOLS, "..", "BestSlayer", "Source", "BestSlayer", "Private")

    def read(*path):
        with open(os.path.join(source, *path), encoding="utf-8") as f:
            return f.read()

    presenter = read("Presentation", "BSModelPresenter.cpp")
    if not re.search(r'ScaleFrom == TEXT\("hero_stature"\)\) \{ BSHeroDress::Dress\(', presenter):
        errors.append("BSModelPresenter.cpp n'habille plus les héros (BSHeroDress::Dress) : les alliés auraient une cape raide")
    show = load(os.path.join(TOOLS, "..", "BestSlayer", "Data", "presentation.json"))["models"]
    for mid in load(glb_cloth.SPEC)["heroes"]:
        if show.get(mid, {}).get("scale_from") != "hero_stature":
            errors.append("presentation.json > {} : scale_from n'est pas hero_stature, son étoffe resterait raide".format(mid))
    for path in (("Net", "BSNetHostWorld.cpp"), ("Net", "BSNetGuestWorld.cpp"), ("UI", "Menus", "BSMenuHubActor.cpp")):
        if "BSMatchHeroes::ClassFor(" not in read(*path):
            errors.append("{} ne crée plus ses héros par BSMatchHeroes : vérifier qu'ils ont leur étoffe".format(path[-1]))
    if len(re.findall(r"Model = MatchHeroModel\(", read("Match", "BSMatchHeroes.cpp"))) != 3:
        errors.append("BSMatchHeroes.cpp : un héros n'a plus son UBSModelPresenter")
    pose = read("Hero", "Control", "BSHeroPoseAnimInstance.cpp")
    steps = [pose.find(call) for call in ("\tMoveBody(Locals);", "\tLiving.Plant(Locals);", "Cloth.Tick(")]
    if min(steps) < 0 or steps != sorted(steps):
        errors.append("BSHeroPoseAnimInstance.cpp : l'ordre penché, pieds, étoffe n'est plus tenu ; elle suivrait un corps qui n'est pas celui affiché")
    for folder, _, files in os.walk(source):
        for name in files:
            if name.endswith(".cpp") and name not in ("BSModelPresenter.cpp", "BSHeroDress.cpp", "BSHeroEntranceComponent.cpp"):
                if re.search(r"SetAnimInstanceClass\(UBS(Clip|HeroPose)AnimInstance", read(folder, name)):
                    errors.append("{} pose lui-même un lecteur de clips : un héros y perdrait son étoffe".format(name))


def check_cloth(mid, glb, errors):
    """Modèle exporté : étoffe posée sur une copie, comme prepare-models.ps1, puis comparée à l'original."""
    spec = load(glb_cloth.SPEC)
    if not glb_cloth.hero_sheets(spec, mid):
        return
    if spec["heroes"][mid].get("waiting"):
        print("info     {} : corps sans cape, étoffe en attente (etoffes.json > waiting)".format(mid))
        return
    dressed = glb + ".etoffe.glb"
    shutil.copyfile(glb, dressed)
    try:
        glb_cloth.main(mid, dressed)
        errors += ["{} : {}".format(mid, line) for line in glb_cloth.problems(spec, mid, dressed, glb)]
    except ValueError as wrong:
        errors.append("{} : {}".format(mid, wrong))
    finally:
        os.remove(dressed)


def check_pieces(mid, model, models, errors):
    """Pièces d'un boss qui se brise : découpées comme prepare-models.ps1, elles doivent tomber dans les boîtes de
    depouilles.json, que le jeu fait rouler (glb_shatter_pieces.py et glb_piece_boxes.py suivent la même règle)."""
    import glb_shatter_pieces
    boss = model["shatter_of"]
    pieces = load(os.path.join(DATA, "bosses.json"))[boss]["model"]["shatter"]["pieces"]
    if model["parts"] != pieces or model["path"] != "bosses/bos_{}_pieces".format(boss):
        errors.append("{} : parts ou path ne suivent plus bosses.json > {} (BSBossRemains cherche bos_<boss>_pieces)".format(mid, boss))
        return
    glb, _ = glb_shatter_pieces.pieces_glb(os.path.join(REPO, "assets", "models", models[boss]["path"] + ".glb"), pieces)
    boxes = load(os.path.join(TOOLS, "..", "BestSlayer", "Data", "depouilles.json"))[boss]
    for node in glb.gltf["nodes"]:
        bounds = glb.gltf["accessors"][glb.gltf["meshes"][node["mesh"]]["primitives"][0]["attributes"]["POSITION"]]
        box = boxes[node["name"]]
        for axis, source in enumerate((0, 2, 1)):  # Unreal x, y, z = glTF x, z, y
            middle = (bounds["min"][source] + bounds["max"][source]) * 50.0
            if abs(middle - (box["center"][axis] - box["joint"][axis])) > 8.0:
                errors.append("{} : {} hors de sa boîte de depouilles.json (relancer glb_piece_boxes.py)".format(mid, node["name"]))
                break


def check_link(mid, model, models, errors):
    """Maillon recopié par BSBossChain : deux anneaux entiers, aussi longs que le pas de la chaîne (sinon des trous se
    voient entre les copies), et rangés là où le jeu les cherche."""
    import glb_shatter_pieces
    if model["path"] != "bosses/bos_{}_maillon".format(model["chain_of"]):
        errors.append("{} : path ne suit plus BSBossChain (bos_<boss>_maillon)".format(mid))
    try:
        glb, _ = glb_shatter_pieces.pieces_glb(*glb_shatter_pieces.cut_of(model, models, load(os.path.join(DATA, "bosses.json"))))
    except ValueError as wrong:
        errors.append("{} : {}".format(mid, wrong))
        return
    bounds = glb.gltf["accessors"][glb.gltf["meshes"][0]["primitives"][0]["attributes"]["POSITION"]]
    if len(glb.gltf["nodes"]) != 1 or bounds["max"][1] - bounds["min"][1] < 0.273:
        errors.append("{} : maillon plus court que le pas de la chaîne (0,273 m)".format(mid))


def main():
    errors = []
    models = {m["id"]: m for m in load(os.path.join(TOOLS, "models.json"))["models"]}
    presentation = load(os.path.join(TOOLS, "..", "BestSlayer", "Data", "presentation.json"))["models"]

    # Héros (toujours à l'écran, à 3,9 m) : maillage plein seul, la réduction automatique d'Unreal les dégradait de près
    # (R23, R28). Ennemis : deux niveaux de plus, mais c'est Data/foule_lointaine.json qui décide quand, jamais avant 10 m.
    far = load(os.path.join(TOOLS, "..", "BestSlayer", "Data", "foule_lointaine.json"))["niveaux_m"]
    if len(far) != 2 or far[0] < 10 or far[1] <= far[0]:
        errors.append("foule_lointaine.json : deux distances croissantes attendues, la première à 10 m au moins (R23)")
    for mid, model in models.items():
        file = (model.get("look") or {}).get("file", "")
        want = 3 if file == "enemies.json" else (1 if file.startswith("heroes/") else 0)
        if not model.get("kind") and want and model.get("lods") != want:
            errors.append("{} : « lods »: {} attendu".format(mid, want))
    # Clips demandés par les animateurs (Data/animation.json > heroes > <id> > clips) : tous importés (R33).
    animation = load(os.path.join(TOOLS, "..", "BestSlayer", "Data", "animation.json"))
    for hid, cfg in (animation.get("heroes") or {}).items():
        if hid.startswith("_") or hid not in models or "required_clips" not in models[hid]:
            continue
        missing = sorted({c for c in (cfg.get("clips") or {}).values() if isinstance(c, str)} - set(models[hid]["required_clips"]))
        if missing:
            errors.append("{} : clips de animation.json absents de required_clips : {}".format(hid, ", ".join(missing)))
    # presentation.json appartient au fil d'intégration : un modèle importé mais pas encore branché est signalé, pas bloqué.
    for mid, model in models.items():
        if mid not in presentation and not model.get("kind") and not model.get("source"):
            print("info     {} : importé mais absent de presentation.json > models (pas encore affiché en jeu)".format(mid))

    for mid, entry in presentation.items():
        if mid.startswith("_"):
            continue
        model = models.get(mid)
        if model is None:
            errors.append("presentation.json > {} : absent de models.json".format(mid))
            continue
        if entry.get("path") != model["path"]:
            errors.append("{} : path {} ≠ models.json {}".format(mid, entry.get("path"), model["path"]))
        tag = model.get("tag") or mid.capitalize()
        if entry.get("tag") != tag:
            errors.append("{} : tag {} ≠ {} (import_models.py nomme SK_<tag>)".format(mid, entry.get("tag"), tag))
        now = game_scale_now(model)
        if now is not None:
            if abs(now - model["game_scale"]["value_at_export"]) > 1e-6:
                errors.append("{} : échelle du jeu {} ≠ value_at_export {}".format(mid, now, model["game_scale"]["value_at_export"]))
            if "scale" in entry and abs(now - float(entry["scale"])) > 1e-6:
                errors.append("{} : scale de repli {} ≠ échelle du jeu {}".format(mid, entry["scale"], now))
        for key, clip in hero_clip_values(entry.get("hero_clips", {})):
            if clip not in model.get("required_clips", []):
                errors.append("{} > hero_clips > {} : {} absent de required_clips".format(mid, key, clip))
        body = entry.get("body")
        if body:
            if body["radius"] > body["height"] / 2 + 1e-6:
                errors.append("{} : capsule invalide, rayon {} > demi-hauteur (ApplyBody en ferait une sphère)".format(mid, body["radius"]))
            shape = body.get("shape")
            if shape:
                try:
                    real = tscn_body(os.path.join(REPO, shape["from"]))
                except (OSError, ValueError, AttributeError) as error:
                    errors.append("{} > body.shape : {}".format(mid, error))
                    continue
                for key, value in real.items():
                    mine = shape.get(key)
                    same = mine == value if isinstance(value, str) else (
                        mine is not None and all(abs(a - b) < 1e-3 for a, b in zip(
                            mine if isinstance(mine, list) else [mine], value if isinstance(value, list) else [value])))
                    if not same:
                        errors.append("{} > body.shape.{} : {} ≠ {} dans {}".format(mid, key, mine, value, shape["from"]))
        props = entry.get("props", {})
        targets = [v for k, v in props.items() if not k.startswith("_")]
        for target in targets:
            if target not in models:
                errors.append("{} > props : {} absent de models.json".format(mid, target))

    godot = find_godot()
    exported = tempfile.mkdtemp(prefix="bs-check-models-") if godot else None
    for mid, model in models.items():
        if model.get("chain_of"):
            check_link(mid, model, models, errors)
            continue
        if model.get("shatter_of"):
            check_pieces(mid, model, models, errors)
            continue
        if model.get("source") == "godot_export":
            if not os.path.exists(res_path(model["godot_scene"])):
                errors.append("{} : scène {} introuvable".format(mid, model["godot_scene"]))
            script = model.get("godot_script", "unreal/tools/export_fantassin_glb.gd")
            if not os.path.exists(os.path.join(REPO, script)):
                errors.append("{} : script d'export {} introuvable".format(mid, script))
                continue
            if not godot:
                print("info    modèles : {} non exporté (Godot absent), GLB non contrôlé".format(mid))
                continue
            glb = godot_export(godot, model, exported)
            if glb is None:
                errors.append("{} : export Godot en échec ({})".format(mid, script))
                continue
        else:
            glb = glb_materials.repo_glb(model)
            if not os.path.exists(glb):
                errors.append("{} : {} introuvable".format(mid, glb))
                continue
        check_glb(mid, model, glb, errors)
        if not model.get("kind"):
            check_cloth(mid, glb, errors)
    check_cloth_data(models, errors)
    check_cloth_tools(errors)
    check_hero_bodies(errors)

    bosses = load(os.path.join(DATA, "bosses.json"))
    by_path = {"res://assets/models/{}.glb".format(m["path"]): mid for mid, m in models.items() if m.get("source") != "godot_export"}
    for mid, entry in presentation.items():
        if mid in bosses and isinstance(bosses[mid], dict) and "model" in bosses[mid]:
            scene = bosses[mid]["model"].get("scene", "")
            if by_path.get(scene) != mid:
                errors.append("{} : bosses.json > model > scene {} ≠ path de models.json".format(mid, scene))
            for role, res in (bosses[mid].get("props") or {}).items():
                if role.startswith("_"):
                    continue
                if (entry.get("props") or {}).get(role) != by_path.get(res):
                    errors.append("{} > props > {} : {} non importé ou mal relié".format(mid, role, res))

    # Repères de la partie propres à Unreal (Data/match_models.json) : chaque chemin désigne un modèle de models.json
    match_models = os.path.join(REPO, "unreal", "BestSlayer", "Data", "match_models.json")
    if os.path.exists(match_models):
        table = load(match_models)
        paths = [(k, v) for k, v in (table.get("events") or {}).items()] + [("breach_chest", table.get("breach_chest", ""))]
        for key, res in paths:
            if res and res not in by_path:
                errors.append("match_models.json > {} : {} absent de models.json".format(key, res))

    for line in errors:
        print("ÉCHEC   modèles : " + line)
    print("{}  modèles : {} entrées models.json, {} écart(s)".format("ok     " if not errors else "ÉCHEC  ", len(models), len(errors)))
    return 1 if errors else 0


def main_sens(paths):
    """Sens seul des GLB préparés (prepare-models.ps1) : code 1 si l'un regarde −Z glTF."""
    bad = 0
    for path in paths:
        forward = forward_check(path)
        if forward is None:
            print("{} : pas de repère avant/arrière".format(path))
        else:
            ok = forward[2] > 0
            bad += 0 if ok else 1
            print("{} : {} à {:+.3f} m de {} → {}".format(path, forward[1], forward[2], forward[0],
                                                          "avant en +Z" if ok else "À RECULONS (−Z)"))
    return 1 if bad else 0


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] == "--sens":
        sys.exit(main_sens(sys.argv[2:]))
    if len(sys.argv) == 4 and sys.argv[1] == "--etoffes":
        wrong = glb_cloth.problems(load(glb_cloth.SPEC), sys.argv[2], sys.argv[3])
        for line in wrong:
            print("ÉCHEC   {} : {}".format(sys.argv[2], line))
        sys.exit(1 if wrong else 0)
    sys.exit(main())
