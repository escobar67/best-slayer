"""Import des modèles de Best Slayer dans le projet Unreal, avec contrôles (Python de l'éditeur Unreal).

Lancer (éditeur fermé) :
  UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -run=pythonscript -script="<abs>/unreal/tools/import_models.py" -unattended -stdout
Lit unreal/tools/models.json, importe chaque GLB de BestSlayer/SourceArt/ (préparés par prepare-models.ps1)
dans /Game/BestSlayer/Models/<dossier>/<nom>/, puis contrôle chaque modèle et écrit un rapport :
BestSlayer/Saved/import-modeles.json.

Contrôles (verdict « ok » / « a_verifier » par point, le jugement final reste à l'œil sur les captures) :
- echelle : hauteur du maillage (cm) = native_height_m × 100 à ±5 % (glTF en mètres → Unreal en cm) ;
- pivot : bas du maillage à z = 0 ± 2 cm (pieds sur le sol, rotation autour des pieds) ;
- clips : tous les required_clips présents (nom d'asset = nom du clip, préfixe éventuel retiré) ;
- textures : cartes de normales et de rugosité/métal en linéaire (sRGB coupé), couleur en sRGB ;
- materiaux : nombre de matériaux du maillage.
Accessoires : kind « prop » (SkeletalMesh d'un os, sans clip, pivot_bottom_m si le pivot est au centre) ;
kind « static » (pièces en StaticMesh placées par le jeu : présence, triangles, textures seulement).
L'échelle du jeu (models.json > game_scale) n'est PAS appliquée à l'asset : le code l'applique au composant.
"""
import json
import os
import re
import shutil
import sys

import unreal

TOOLS = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(TOOLS, "..", "BestSlayer"))
SOURCE_ART = os.path.join(PROJECT, "SourceArt")
REPORT = os.path.join(PROJECT, "Saved", "import-modeles.json")
HEIGHT_TOLERANCE = 0.05
PIVOT_TOLERANCE_CM = 2.0
# Normes de l'art-bible § 8, par dossier de assets/models/ : (triangles max, côté de texture max en px). Ennemis : au-dessus de
# la norme du jeu Godot (10 000, 1024), pour Unreal seul (V12 : maillages denses, cartes gardées en 2048). Le plein ne sert
# qu'à moins de 12 m (Data/foule_lointaine.json), les niveaux réduits au-delà.
BUDGETS = {"characters": (25000, 2048), "enemies": (24000, 2048), "bosses": (50000, 2048)}


def budget(model):
    own = model.get("budget")      # models.json > budget : corps qui dépasse la norme en connaissance de cause
    if own:
        return own["triangles"], own["texture_px"]
    return BUDGETS.get(model["path"].split("/")[0], (None, 2048))
LINEAR_HINTS = ("normal", "_rm", "_orm", "roughness", "metallic", "occlusion")


def is_linear(name):
    """Carte de données (normales, rugosité/métal, occlusion) d'après son nom."""
    name = name.lower()
    return any(h in name for h in LINEAR_HINTS) or name.endswith("_n")


def model_root(path):
    folder, name = os.path.split(path)
    return "/Game/BestSlayer/Models/{}/{}".format(folder, name)


def describe(asset):
    info = {"path": asset.get_path_name(), "class": asset.get_class().get_name(), "name": asset.get_name()}
    try:
        if isinstance(asset, unreal.SkeletalMesh):
            bounds = asset.get_bounds()
            ext, org = bounds.box_extent, bounds.origin
            info["size_cm"] = [round(ext.x * 2, 1), round(ext.y * 2, 1), round(ext.z * 2, 1)]
            info["min_z_cm"] = round(org.z - ext.z, 1)
            skeleton = asset.get_editor_property("skeleton")
            info["skeleton"] = skeleton.get_path_name() if skeleton else None
            info["materials"] = [str(m.get_editor_property("material_slot_name")) for m in asset.get_editor_property("materials")]
            physics = asset.get_editor_property("physics_asset")
            info["physics_asset"] = physics.get_path_name() if physics else None
        elif isinstance(asset, unreal.StaticMesh):
            bounds = asset.get_bounds()
            ext, org = bounds.box_extent, bounds.origin
            info["size_cm"] = [round(ext.x * 2, 1), round(ext.y * 2, 1), round(ext.z * 2, 1)]
            info["min_z_cm"] = round(org.z - ext.z, 1)
            info["center_z_cm"] = round(org.z, 1)
        elif isinstance(asset, unreal.AnimSequence):
            info["length_s"] = round(asset.get_play_length(), 3)
        elif isinstance(asset, unreal.Texture2D):
            info["size"] = [asset.blueprint_get_size_x(), asset.blueprint_get_size_y()]
            info["srgb"] = bool(asset.get_editor_property("srgb"))
            info["compression"] = str(asset.get_editor_property("compression_settings"))
    except Exception as error:  # le rapport doit sortir même si une propriété a changé de nom en 5.9
        info["describe_error"] = str(error)
    return info


def gltf_pipelines(model=None):
    """Pipelines glTF du moteur, réglés en mémoire (l'asset du moteur n'est pas enregistré) : les morceaux d'un même
    squelette et les maillages accrochés aux os (épée, lames du Fantassin) forment UN SkeletalMesh, comme dans
    Godot. AssetImportTask garde DO_NOT_COMBINE en 5.9 : le Fantassin sortait en 2 SkeletalMesh + 1 StaticMesh."""
    assets = unreal.load_asset("/Interchange/Pipelines/DefaultGLTFAssetsPipeline")
    assets.get_editor_property("mesh_pipeline").set_editor_property(
        "combine_skeletal_meshes_behavior", unreal.InterchangeCombineSkeletalMeshesBehavior.BY_SKELETON)
    assets.get_editor_property("common_meshes_properties").set_editor_property(
        "convert_statics_in_bone_hierarchy_to_skeletals", True)
    # Accessoires en pièces (kind « static » : éclats de Sévère, remparts de Brèche) : une pièce = un StaticMesh, que
    # le jeu place séparément. Fixé ici plutôt que laissé au réglage par défaut du moteur.
    try:
        assets.get_editor_property("mesh_pipeline").set_editor_property("combine_static_meshes", False)
        # Pièces fixes : pivot = origine du NŒUD (roster_animator.gd place l'origine du rempart), donc la
        # transformation de scène n'est pas cuite dans le maillage. Les personnages gardent le réglage du moteur.
        assets.get_editor_property("common_meshes_properties").set_editor_property(
            "bake_meshes", not (model and model.get("kind") == "static"))
    except Exception as error:  # noqa: BLE001 — propriété renommée : le contrôle « pieces » le verra
        unreal.log_warning("Best Slayer : combine_static_meshes / bake_meshes non réglés ({})".format(error))
    # Normales du GLB gardées (celles que le jeu Godot affiche) : les maillages Tripo portent les normales lissées du
    # modèle d'origine, bien plus fines que la géométrie réduite ; recalculées, Tireur et Tank paraissent taillés à
    # facettes (contrôle AAA R21). Tangentes recalculées (MikkTSpace) : les GLB n'en portent pas.
    try:
        common = assets.get_editor_property("common_meshes_properties")
        common.set_editor_property("recompute_normals", False)
        common.set_editor_property("recompute_tangents", True)
        common.set_editor_property("use_mikk_t_space", True)
    except Exception as error:  # noqa: BLE001 — propriété renommée : le journal le dit, l'import continue
        unreal.log_warning("Best Slayer : réglage des normales non posé ({})".format(error))
    pipelines = []
    for path in ("/Interchange/Pipelines/DefaultGLTFAssetsPipeline.DefaultGLTFAssetsPipeline",
                 "/Interchange/Pipelines/DefaultGLTFPipeline.DefaultGLTFPipeline"):
        soft = unreal.SoftObjectPath()
        soft.import_text(path)
        pipelines.append(soft)
    return pipelines


def clear_destination(destination):
    """Réimport propre : les assets d'un import précédent (autre découpage, noms renommés) ne doivent pas rester,
    sinon ils seraient doublés au lieu d'être remplacés. delete_directory charge chaque asset avant de le supprimer
    et peut échouer (animation dont le squelette a été renommé) : on efface alors les .uasset sur le disque, ce qui
    est sans risque ici puisque tout le dossier se régénère depuis SourceArt/."""
    if not unreal.EditorAssetLibrary.does_directory_exist(destination):
        return
    try:
        if unreal.EditorAssetLibrary.delete_directory(destination):
            return
        unreal.log_warning("Best Slayer : {} n'a pas été vidé par l'éditeur, effacement disque".format(destination))
    except Exception as error:  # noqa: BLE001 — repli disque documenté ci-dessus
        unreal.log_warning("Best Slayer : suppression par l'éditeur impossible ({}), effacement disque".format(error))
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()),
                          destination[len("/Game/"):].replace("/", os.sep))
    shutil.rmtree(folder, ignore_errors=True)
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([destination], True)


def import_glb(source, destination, model=None):
    clear_destination(destination)
    params = unreal.ImportAssetParameters()
    params.set_editor_property("is_automated", True)
    params.set_editor_property("replace_existing", True)
    params.set_editor_property("override_pipelines", gltf_pipelines(model))
    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    manager.import_asset(destination, unreal.InterchangeManager.create_source_data(source), params)
    unreal.EditorAssetLibrary.save_directory(destination, only_if_is_dirty=False, recursive=True)


def fix_texture(info, max_px):
    """Cartes de données (normales, rugosité/métal) en linéaire : en sRGB elles faussent l'éclairage. Côté plafonné à
    la norme (BUDGETS) sans toucher la source."""
    name = info["name"].lower()
    if info["class"] != "Texture2D":
        return None
    texture = unreal.load_asset(info["path"])
    changed = []
    if max(info.get("size", [0])) > max_px and texture.get_editor_property("max_texture_size") != max_px:
        texture.set_editor_property("max_texture_size", max_px)
        changed.append("max_texture_size={}".format(max_px))
    info["max_px"] = max_px
    if not is_linear(name):
        if changed:
            unreal.EditorAssetLibrary.save_loaded_asset(texture)
        return changed or None
    if texture.get_editor_property("srgb"):
        texture.set_editor_property("srgb", False)
        changed.append("srgb=False")
    if "normal" in name or name.endswith("_n"):
        if texture.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_NORMALMAP:
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            changed.append("TC_NORMALMAP")
    elif texture.get_editor_property("compression_settings") == unreal.TextureCompressionSettings.TC_DEFAULT:
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        changed.append("TC_MASKS")
    if changed:
        unreal.EditorAssetLibrary.save_loaded_asset(texture)
        info["srgb"] = bool(texture.get_editor_property("srgb"))
        info["compression"] = str(texture.get_editor_property("compression_settings"))
    return changed or None


def clip_name(asset_name, mesh_name, file_name=""):
    """Unreal préfixe le clip par le nom du maillage, ou (Interchange glTF 5.9) par le nom du fichier collé sans
    séparateur (« enm_tank_tripo_rigidle ») : on retire ces préfixes avant de comparer."""
    prefixes = [mesh_name + "_Anim_", mesh_name + "_", "Anim_"]
    if file_name:
        prefixes += [file_name + "_Anim_", file_name + "_", file_name]
    for prefix in prefixes:
        if asset_name.startswith(prefix):
            return asset_name[len(prefix):]
    return asset_name


def _node_matrix(node):
    """Matrice 4×4 (lignes) d'un nœud glTF : translation × rotation × échelle."""
    if "matrix" in node:
        m = node["matrix"]
        return [[m[c * 4 + r] for c in range(4)] for r in range(4)]
    x, y, z, w = node.get("rotation", [0, 0, 0, 1])
    sx, sy, sz = node.get("scale", [1, 1, 1])
    tx, ty, tz = node.get("translation", [0, 0, 0])
    return [[(1 - 2 * (y * y + z * z)) * sx, 2 * (x * y - z * w) * sy, 2 * (x * z + y * w) * sz, tx],
            [2 * (x * y + z * w) * sx, (1 - 2 * (x * x + z * z)) * sy, 2 * (y * z - x * w) * sz, ty],
            [2 * (x * z - y * w) * sx, 2 * (y * z + x * w) * sy, (1 - 2 * (x * x + y * y)) * sz, tz],
            [0, 0, 0, 1]]


def body_bounds(source):
    """Boîte des maillages SKINNÉS du GLB importé (depuis glb_rest_pose.py, épée et lames le sont aussi), en pose de repos (égale à la pose de
    référence Unreal depuis glb_rest_pose.py), en cm, axe vertical glTF Y = Z d'Unreal. Les maillages simplement
    accrochés à un os (épée, lames) sont exclus : en pose de référence l'épée pend sous les pieds et fausse la boîte
    du SkeletalMesh. Lecture du GLB autonome (le Python d'Unreal n'a pas Pillow). Retourne (bas_cm, haut_cm) ou None."""
    import struct
    data = open(source, "rb").read()
    json_len = struct.unpack_from("<I", data, 12)[0]
    gltf = json.loads(data[20:20 + json_len])
    binary = data[20 + json_len + 8:]
    nodes = gltf["nodes"]
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}

    def world(i):
        m = _node_matrix(nodes[i])
        while i in parent:
            i = parent[i]
            p = _node_matrix(nodes[i])
            m = [[sum(p[r][k] * m[k][c] for k in range(4)) for c in range(4)] for r in range(4)]
        return m

    ys = []
    for i, n in enumerate(nodes):
        if "mesh" not in n or "skin" not in n:
            continue
        row = world(i)[1]
        for prim in gltf["meshes"][n["mesh"]]["primitives"]:
            acc = gltf["accessors"][prim["attributes"]["POSITION"]]
            view = gltf["bufferViews"][acc["bufferView"]]
            start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
            stride = view.get("byteStride", 12)
            for k in range(acc["count"]):
                x, y, z = struct.unpack_from("<3f", binary, start + k * stride)
                ys.append(row[0] * x + row[1] * y + row[2] * z + row[3])
    return (round(min(ys) * 100, 1), round(max(ys) * 100, 1)) if ys else None


def glb_part_names(source):
    """Nom du maillage glTF → nom du nœud qui le porte (pièces d'un accessoire). Vide si le GLB est illisible."""
    try:
        if TOOLS not in sys.path:
            sys.path.insert(0, TOOLS)
        from glb_webp_to_png import read_glb
        gltf, _ = read_glb(source)
    except Exception:  # noqa: BLE001 — les noms d'Interchange restent, le contrôle « pieces » le signale
        return {}
    meshes = gltf.get("meshes", [])
    out = {}
    for n in gltf.get("nodes", []):
        if "mesh" in n and n["mesh"] < len(meshes) and n.get("name"):
            mesh_name = meshes[n["mesh"]].get("name", "")
            # Unreal remplace les caractères interdits des noms d'asset (« geometry_0.004 » → « geometry_0_004 »)
            out[mesh_name] = out[re.sub(r"[^0-9A-Za-z_]", "_", mesh_name)] = n["name"]
    return out


def glb_triangles(source):
    """Triangles de tous les maillages du GLB (budget de l'art-bible § 8)."""
    import struct
    data = open(source, "rb").read()
    gltf = json.loads(data[20:20 + struct.unpack_from("<I", data, 12)[0]])
    total = 0
    for node in gltf["nodes"]:
        for prim in gltf["meshes"][node["mesh"]]["primitives"] if "mesh" in node else []:
            count = gltf["accessors"][prim["indices"]]["count"] if "indices" in prim else \
                gltf["accessors"][prim["attributes"]["POSITION"]]["count"]
            total += count // 3
    return total


def bottom_m(model):
    """Bas du maillage attendu (m) : 0 pour un modèle posé au sol, négatif pour un accessoire centré."""
    return float(model.get("pivot_bottom_m", 0.0))


def check_static(model, entry):
    """Accessoire fixe (kind « static » : croissant de Sévère, remparts de Brèche) : un ou plusieurs StaticMesh, que
    le jeu place et anime lui-même pièce par pièce (aucun os, aucun clip). Contrôle : présence, aucun SkeletalMesh,
    triangles, textures, pivot. Pas de pivot au sol : chaque pièce garde l'origine de son nœud glTF (bake_meshes coupé),
    le point que le jeu Godot place et fait tourner."""
    checks = {}
    statics = [a for a in entry["assets"] if a["class"] == "StaticMesh"]
    skeletal = [a["name"] for a in entry["assets"] if a["class"] == "SkeletalMesh"]
    entry["static_meshes"] = [m["name"] for m in statics]
    checks["maillage"] = {"verdict": "ok" if statics and not skeletal else "a_verifier", "static_meshes": len(statics),
                          "skeletal_meshes": skeletal, "attendus": model.get("parts")}
    if model.get("parts"):
        names = {m["name"] for m in statics}
        missing = [p for p in model["parts"] if "SM_" + p not in names]
        checks["pieces"] = {"verdict": "ok" if not missing else "a_verifier", "importees": sorted(names),
                            "manquantes": missing, "methode": "SM_<nœud> pour chaque models.json > parts"}
    max_tris, max_px = budget(model)
    try:
        tris = glb_triangles(entry["source"])
    except Exception as error:
        tris, entry["triangles_erreur"] = None, str(error)
    checks["triangles"] = {"verdict": "ok" if tris is not None and (max_tris is None or tris <= max_tris) else "a_verifier",
                           "nombre": tris, "budget": max_tris}
    textures = [a for a in entry["assets"] if a["class"] == "Texture2D"]
    wrong = [t["name"] for t in textures if is_linear(t["name"]) and t.get("srgb")]
    images = glb_image_count(entry["source"])
    checks["textures"] = {"verdict": "ok" if (textures or images == 0) and not wrong else "a_verifier",
                          "nombre": len(textures), "images_glb": images, "srgb_a_tort": wrong, "cote_max_px": max_px}
    # Pivot de chaque pièce = origine de son nœud : centre vertical Unreal (cm) = centre local du maillage glTF (y)
    centers = glb_local_centers_y(entry["source"])
    off = {}
    for mesh in statics:
        node = mesh["name"][len("SM_"):]
        if node in centers and "center_z_cm" in mesh and abs(mesh["center_z_cm"] - centers[node] * 100) > PIVOT_TOLERANCE_CM:
            off[node] = {"unreal_cm": mesh["center_z_cm"], "glb_cm": round(centers[node] * 100, 1)}
    checks["pivot"] = {"verdict": "ok" if not off else "a_verifier", "ecarts": off,
                       "methode": "centre vertical de chaque SM_ contre le centre local de son maillage glTF"}
    return checks


def glb_image_count(source):
    try:
        if TOOLS not in sys.path:
            sys.path.insert(0, TOOLS)
        from glb_webp_to_png import read_glb
        return len(read_glb(source)[0].get("images", []))
    except Exception:  # noqa: BLE001
        return None


def glb_local_centers_y(source):
    """Nœud → centre vertical (m, glTF y) de son maillage dans le repère du nœud (bornes des POSITION)."""
    try:
        if TOOLS not in sys.path:
            sys.path.insert(0, TOOLS)
        from glb_webp_to_png import read_glb
        gltf = read_glb(source)[0]
    except Exception:  # noqa: BLE001
        return {}
    out = {}
    for n in gltf.get("nodes", []):
        if "mesh" not in n or not n.get("name"):
            continue
        accessors = [gltf["accessors"][p["attributes"]["POSITION"]] for p in gltf["meshes"][n["mesh"]]["primitives"]]
        low = min(a["min"][1] for a in accessors)
        high = max(a["max"][1] for a in accessors)
        out[n["name"]] = (low + high) / 2
    return out


def check(model, entry):
    if model.get("kind") == "static":
        return check_static(model, entry)
    checks = {}
    meshes = [a for a in entry["assets"] if a["class"] == "SkeletalMesh"]
    entry["skeletal_meshes"] = [m["name"] for m in meshes]
    if not meshes:
        checks["maillage"] = {"verdict": "a_verifier", "detail": "aucun SkeletalMesh importé"}
        return checks
    mesh = max(meshes, key=lambda m: m.get("size_cm", [0, 0, 0])[2])
    box_height = mesh.get("size_cm", [0, 0, 0])[2]
    box_min = mesh.get("min_z_cm", 999)
    box_top = round(box_min + box_height, 1)
    # Verdict sur l'asset Unreal (boîte du SkeletalMesh en pose de référence) : un import à la mauvaise échelle ou
    # au mauvais pivot échoue ici. Le corps seul du GLB (armes exclues) est noté à côté pour comparaison.
    try:
        body = body_bounds(entry["source"])
    except Exception as error:
        body, entry["corps_erreur"] = None, str(error)
    expected = model["native_height_m"] * 100 + bottom_m(model) * 100
    checks["echelle"] = {
        "verdict": "ok" if abs(box_top - expected) <= expected * HEIGHT_TOLERANCE else "a_verifier",
        "haut_unreal_cm": box_top, "attendu_cm": round(expected, 1),
        "en_jeu_cm": round(box_top * model["game_scale"]["value_at_export"], 1),
        "methode": "haut de la boîte du SkeletalMesh Unreal (pied au sol)",
        "corps_glb_cm": {"bas": body[0], "haut": body[1]} if body else None,
    }
    # Pivot : pieds au sol (personnages) ; un accessoire de boss peut avoir son pivot au centre (pivot_bottom_m < 0,
    # le jeu Godot le place par son centre : poids de l'Astrarique).
    bottom = bottom_m(model) * 100
    checks["pivot"] = {"verdict": "ok" if abs(box_min - bottom) <= PIVOT_TOLERANCE_CM else "a_verifier",
                       "bas_unreal_cm": box_min, "attendu_cm": round(bottom, 1),
                       "methode": "bas de la boîte du SkeletalMesh Unreal"}
    statics = [a["name"] for a in entry["assets"] if a["class"] == "StaticMesh"]
    checks["un_seul_maillage"] = {"verdict": "ok" if len(meshes) == 1 and not statics else "a_verifier",
                                  "skeletal_meshes": len(meshes), "static_meshes": statics,
                                  "detail": "armes et lames doivent être dans le SkeletalMesh (glb_rest_pose.py)"}
    max_tris, max_px = budget(model)
    try:
        tris = glb_triangles(entry["source"])
    except Exception as error:
        tris, entry["triangles_erreur"] = None, str(error)
    checks["triangles"] = {"verdict": "ok" if tris is not None and (max_tris is None or tris <= max_tris) else "a_verifier",
                           "nombre": tris, "budget": max_tris}
    clips = {clip_name(a["name"], mesh["name"], os.path.basename(model["path"])): a for a in entry["assets"] if a["class"] == "AnimSequence"}
    entry["animations"] = {k: v.get("length_s") for k, v in sorted(clips.items())}
    missing = [c for c in model.get("required_clips", []) if not any(k == c or k.endswith("_" + c) for k in clips)]
    checks["clips"] = {"verdict": "ok" if not missing else "a_verifier", "importes": len(clips), "manquants": missing}
    textures = [a for a in entry["assets"] if a["class"] == "Texture2D"]
    wrong = [t["name"] for t in textures if is_linear(t["name"]) and t.get("srgb")]
    checks["textures"] = {"verdict": "ok" if textures and not wrong else "a_verifier", "nombre": len(textures),
                          "srgb_a_tort": wrong, "cote_max_px": max_px}
    checks["materiaux"] = {"verdict": "ok" if mesh.get("materials") else "a_verifier", "slots": mesh.get("materials")}
    checks["physique"] = {"verdict": "ok" if mesh.get("physics_asset") else "a_verifier", "asset": mesh.get("physics_asset")}
    return checks


def _looks_generated(name):
    """Nom donné par Tripo / Interchange (UUID, « Epee » pour un maillage fusionné…) plutôt qu'un nom lisible."""
    # Un UUID (8-4-4-4-12 hexa, séparé par « _ » ou « - ») n'importe où dans le nom, y compris « tripo_<uuid> ».
    return re.search(r"[0-9a-fA-F]{8}[_-][0-9a-fA-F]{4}[_-][0-9a-fA-F]{4}[_-][0-9a-fA-F]{4}[_-][0-9a-fA-F]{12}", name) is not None


def tidy_names(model, destination):
    """Noms stables et lisibles pour le code de jeu (sinon Interchange nomme le maillage fusionné d'après son
    premier morceau, « Epee », et les clips « <fichier><clip> ») :
      SK_<id> (maillage), SKEL_<id> (squelette), PA_<id> (physique), Animations/<clip> (nom du clip du jeu),
      SM_<pièce> (accessoire fixe, kind « static »),
      emplacements de matériau « corps » quand Tripo les a nommés par un UUID. Renvoie les renommages faits."""
    file_name = os.path.basename(model["path"])
    tag = model.get("tag") or model["id"].capitalize()  # = presentation.json > models > tag
    renames = {}
    assets = [unreal.load_asset(str(p)) for p in unreal.EditorAssetLibrary.list_assets(destination, recursive=True, include_folder=False)]
    mesh_name = next((a.get_name() for a in assets if isinstance(a, unreal.SkeletalMesh)), "")
    part_names = glb_part_names(os.path.join(SOURCE_ART, model["path"] + ".glb")) if model.get("kind") == "static" else {}
    for asset in assets:
        if asset is None:
            continue
        old = asset.get_path_name().split(".")[0]
        if isinstance(asset, unreal.SkeletalMesh):
            new = "{}/SK_{}".format(destination, tag)
        elif isinstance(asset, unreal.Skeleton):
            new = "{}/SKEL_{}".format(destination, tag)
        elif isinstance(asset, unreal.PhysicsAsset):
            new = "{}/PA_{}".format(destination, tag)
        elif isinstance(asset, unreal.AnimSequence):
            new = "{}/Animations/{}".format(destination, clip_name(asset.get_name(), mesh_name, file_name))
        elif isinstance(asset, unreal.StaticMesh) and model.get("kind") == "static":
            # Pièces d'un accessoire : SM_<nœud du GLB> (RempartL, Fragment…), le nom que le jeu Godot leur donne.
            # Interchange nomme le StaticMesh d'après le maillage glTF (geometry_0_004…) : on remonte au nœud.
            bare = re.sub(r"^(SM_)+", "", asset.get_name())
            parts = model.get("parts") or []
            if bare == file_name and len(parts) == 1:
                bare = parts[0]  # pièce unique : Interchange 5.9 la nomme d'après le fichier
            new = "{}/SM_{}".format(destination, part_names.get(bare, bare))
        else:
            continue
        if old != new and unreal.EditorAssetLibrary.rename_asset(old, new):
            renames[old.rsplit("/", 1)[-1]] = new.rsplit("/", 1)[-1]
    for asset in assets:
        if isinstance(asset, unreal.SkeletalMesh):
            slots = asset.get_editor_property("materials")
            generated = [i for i, s in enumerate(slots) if _looks_generated(str(s.get_editor_property("material_slot_name")))]
            # Les éléments d'un tableau de structs sont des copies : modifier la copie puis la remettre à son index.
            for n, i in enumerate(generated):
                slot = slots[i]
                slot.set_editor_property("material_slot_name", "corps" if len(generated) == 1 else "corps_{}".format(n + 1))
                slots[i] = slot
            if generated:
                asset.set_editor_property("materials", slots)
                unreal.EditorAssetLibrary.save_loaded_asset(asset)
                renames["emplacements"] = len(generated)
    # Enregistre aussi les assets qui référencent les renommés (animations → squelette), sinon le disque garde
    # les anciens chemins et le passage suivant ne peut plus recharger les animations.
    unreal.EditorAssetLibrary.save_directory(destination, only_if_is_dirty=False, recursive=True)
    return renames


LOD_COUNT = 3  # LOD0 + 2 réductions automatiques d'Unreal (héros et boss lointains)


LOD_TOLERANCE = 0.35


def lod_settings(targets, full):
    """Réglage de réduction (asset partagé entre modèles de même taux) : un niveau par cible de triangles, LOD0 intact. Sans lui, le
    moteur garde la moitié puis le quart : 10 000 et 5 000 triangles pour un ennemi dense, trop pour soixante corps."""
    shares = [1.0] + [round(min(t / float(full), 1.0), 3) for t in targets]
    name = "DA_LOD_" + "_".join(str(int(s * 1000)) for s in shares[1:])
    path = "/Game/BestSlayer/Models/" + name
    asset = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not asset:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.SkeletalMeshLODSettings)
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, "/Game/BestSlayer/Models", unreal.SkeletalMeshLODSettings, factory)
    groups = []
    for share in shares:
        reduction = unreal.SkeletalMeshOptimizationSettings()
        reduction.set_editor_property("termination_criterion", unreal.SkeletalMeshTerminationCriterion.SMTC_NUM_OF_TRIANGLES)
        reduction.set_editor_property("num_of_triangles_percentage", share)
        group = unreal.SkeletalMeshLODGroupSettings()
        group.set_editor_property("reduction_settings", reduction)
        groups.append(group)
    asset.set_editor_property("lod_groups", groups)
    unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
    return asset


def lod_report(vertices, full, targets):
    """{triangles estimés par niveau, verdict} : sommets de chaque niveau rapportés au maillage plein. Pur, contrôlé sans Unreal."""
    got = [int(round(full * v / float(max(vertices[0], 1)))) for v in vertices]
    fair = len(got) == len(targets) + 1 and all(t * (1 - LOD_TOLERANCE) <= g <= t * (1 + LOD_TOLERANCE) for g, t in zip(got[1:], targets))
    return {"triangles_estimes": got, "vises": [full] + list(targets), "verdict": "ok" if fair else "a_verifier"}


def make_lods(destination, count=LOD_COUNT, targets=None, full=None):
    """LOD automatiques du SkeletalMesh (réduction du moteur). count = models.json > lods (1 = maillage plein seul : héros,
    que la réduction par défaut d'Unreal affichait réduits dès 3 à 5 m, contrôle AAA R23 ; ennemis : 3 niveaux, choisis en jeu
    par la distance, Data/foule_lointaine.json). targets = models.json > lod_triangles : triangles voulus par niveau réduit.
    Renvoie (nombre de LOD ou l'erreur si l'API a changé, relevé des triangles ou None) : le rapport le dit au lieu de bloquer l'import."""
    try:
        subsystem = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        for path in unreal.EditorAssetLibrary.list_assets(destination, recursive=False, include_folder=False):
            mesh = unreal.load_asset(str(path))
            if isinstance(mesh, unreal.SkeletalMesh):
                wanted = bool(targets and full)
                if wanted:
                    mesh.set_editor_property("lod_settings", lod_settings(targets, full))
                    subsystem.regenerate_lod(mesh, 1, False, False)   # les anciens niveaux partent, sinon ils gardent leur taux
                subsystem.regenerate_lod(mesh, count, wanted, False)
                unreal.EditorAssetLibrary.save_loaded_asset(mesh)
                done = subsystem.get_lod_count(mesh)
                return done, lod_report([subsystem.get_num_verts(mesh, i) for i in range(done)], full, targets) if wanted else None
    except Exception as error:  # noqa: BLE001 — noté dans le rapport
        return "erreur : {}".format(error), {"verdict": "a_verifier", "erreur": str(error)} if targets else None
    return 0, None


def make_nanite(destination):
    """Nanite sur les accessoires fixes très détaillés (models.json > nanite) : leur coût suit la taille à l'écran, sans LOD
    à régler. Renvoie le nombre de maillages passés, ou l'erreur : l'import continue sans."""
    done = 0
    try:
        subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        for path in unreal.EditorAssetLibrary.list_assets(destination, recursive=True, include_folder=False):
            mesh = unreal.load_asset(str(path))
            if isinstance(mesh, unreal.StaticMesh):
                if subsystem:
                    settings = subsystem.get_nanite_settings(mesh)
                    settings.set_editor_property("enabled", True)
                    subsystem.set_nanite_settings(mesh, settings, True)
                else:  # sans fenêtre d'éditeur (commandlet, 5.9), ce sous-système n'existe pas
                    settings = mesh.get_editor_property("nanite_settings")
                    settings.set_editor_property("enabled", True)
                    mesh.set_editor_property("nanite_settings", settings)
                unreal.EditorAssetLibrary.save_loaded_asset(mesh)
                done += 1
    except Exception as error:  # noqa: BLE001 — noté dans le rapport
        return "erreur : {}".format(error)
    return done


def main():
    config = json.load(open(os.path.join(TOOLS, "models.json"), encoding="utf-8"))
    report = {"engine": unreal.SystemLibrary.get_engine_version(), "models": [], "errors": []}

    for model in config["models"]:
        source = os.path.join(SOURCE_ART, model["path"] + ".glb")
        destination = model_root(model["path"])
        entry = {"id": model["id"], "source": source, "destination": destination, "assets": []}
        if not os.path.exists(source):
            entry["error"] = "GLB introuvable (lancer prepare-models.ps1)"
            report["errors"].append("{} : {}".format(model["id"], entry["error"]))
            report["models"].append(entry)
            continue
        # Un modèle en échec n'arrête pas les suivants : l'erreur est nommée dans le rapport (contrôle AAA R29).
        try:
            import_one(model, source, destination, entry, report["errors"])
        except Exception as error:  # noqa: BLE001 — nommé dans le rapport, l'import continue
            entry["error"] = "import en échec : {}".format(error)
            entry["verdict"] = "erreur"
            report["errors"].append("{} : {}".format(model["id"], entry["error"]))
            unreal.log_error("Best Slayer : {} non importé ({})".format(model["id"], error))
        report["models"].append(entry)

    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with open(REPORT, "w", encoding="utf-8") as f:
        json.dump(report, f, ensure_ascii=False, indent=2)
    unreal.log("Best Slayer : rapport d'import écrit dans " + REPORT)
    if report["errors"]:
        unreal.log_error("Best Slayer : import en échec pour " + ", ".join(e.split(" :")[0] for e in report["errors"]))


def import_one(model, source, destination, entry, errors):
    """Importe un modèle, LOD, contrôles ; remplit entry (rapport). errors : ce qui a manqué sans arrêter l'import."""
    import_glb(source, destination, model)
    entry["renommages"] = tidy_names(model, destination)
    targets = model.get("lod_triangles")
    entry["lods"], sizes = make_lods(destination, int(model.get("lods", LOD_COUNT)), targets, glb_triangles(source) if targets else None)
    if model.get("nanite"):
        entry["nanite"] = make_nanite(destination)
        if isinstance(entry["nanite"], str):
            errors.append("{} : Nanite, {}".format(model["id"], entry["nanite"]))
    for path in unreal.EditorAssetLibrary.list_assets(destination, recursive=True, include_folder=False):
        asset = unreal.load_asset(str(path))
        if asset:
            entry["assets"].append(describe(asset))
    fixed = {}
    for info in entry["assets"]:
        change = fix_texture(info, budget(model)[1])
        if change:
            fixed[info["name"]] = change
    entry["textures_corrigees"] = fixed
    entry["checks"] = check(model, entry)
    if sizes:
        entry["checks"]["lod"] = sizes
    entry["verdict"] = "ok" if all(c["verdict"] == "ok" for c in entry["checks"].values()) else "a_verifier"
    unreal.log("Best Slayer : {} importé ({} assets, {})".format(model["id"], len(entry["assets"]), entry["verdict"]))


main()
