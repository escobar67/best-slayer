"""Une horde posée dans les aperçus d'arène : 30 ou 60 vrais ennemis, un boss et le héros, vus par la caméra de jeu, puis la mesure
de l'image (audit V8). Partagé par fonderie/preview.py et cour/preview_hlsl.py. Toujours les mêmes places pour une même vue.

Règles mesurées, seuils dans foule.json :
  noir     part des pixels dont la luminance affichée est sous 0,1 ;
  détaché  un ennemi est détaché s'il est deux fois plus clair (ou, au soleil, deux fois plus sombre) que le décor juste
           derrière lui, si son liseré, le quart le plus clair de son bord, l'est trois fois plus, ou si 40 % de son contour
           s'écarte franchement du décor qui le touche (écart CIELAB, clarté comprise ; 2 à 3 est le plus petit écart visible).
           « deux_fois » compte à part ceux qui tiennent la seule règle de clarté.
"""
import hashlib
import json
import math
import os
import random

import bpy
import numpy as np
from mathutils import Matrix, Vector

from empreinte import BOSSES, HERO_GLB, model, stamp   # noqa: F401 (BOSSES : lu par les aperçus)
import peau
import rang

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
RULES = json.load(open(os.path.join(HERE, "foule.json"), encoding="utf-8"))
TROPHY = json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/trophees_elite.json"), encoding="utf-8"))

# vue : position du héros (x, z de Godot, m), lacet du regard (0 = nord, 90 = est)
VIEWS = {"centre": ((0, 9), 0), "coin_ne": ((5, -5), 45), "coin_se": ((5, 5), 135), "coin_so": ((-5, 5), 225), "coin_no": ((-5, -5), 315),
         "sud": ((0, -9), 180), "ouest": ((9, 0), 270)}
MAIN = ("centre", "sud", "coin_ne", "coin_se", "coin_so", "coin_no")   # vues par défaut
PITCH = -10.0
FOV = 102.0


def spot(view):
    """Place et regard du héros ; « centre_60 » : la vue « centre » avec 60 ennemis ; « centre_60b » : les mêmes, placés par un autre tirage."""
    return VIEWS[view.rsplit("_60", 1)[0]]


def crowd_size(view):
    return 60 if "_60" in view else 30


def camera(hero, yaw, pitch=PITCH):
    """Caméra de jeu : champ 102° en largeur, pivot 1,6 m, recul 3,9 m, épaule 1,1 m."""
    a, p = math.radians(yaw), math.radians(pitch)
    fwd, right = Vector((math.cos(a), -math.sin(a), 0)), Vector((-math.sin(a), -math.cos(a), 0))
    look = fwd * math.cos(p) + Vector((0, 0, math.sin(p)))
    return Vector((-hero[1], -hero[0], 1.6)) + right * 1.1 - look * 3.9, look, right


def _bounds(meshes):
    low, high = 1e9, -1e9
    for me in meshes:
        z = np.empty(len(me.vertices) * 3, "f")
        me.vertices.foreach_get("co", z)
        low, high = min(low, z[2::3].min()), max(high, z[2::3].max())
    return low, high


def _trophy(kind):
    """Armes plantées dans le dos d'un Élite de ce type (trophees_elite.json), au repère de leur ancrage."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(REPO, "unreal/tools/props", os.path.basename(TROPHY["types"][kind].get("mesh", TROPHY["mesh"]))))
    got = [o for o in bpy.data.objects if o not in before]
    out = []
    for o in got:
        if o.type == "MESH":
            o.data.transform(o.matrix_world)
            out.append(o.data)
    for o in got:
        bpy.data.objects.remove(o)
    return out


def _light_images():
    """Une carte par image et 1024 pixels au plus : la foule tient en mémoire, une image de 960 pixels ne voit pas plus fin."""
    known = {im["bs_somme"]: im for im in bpy.data.images if "bs_somme" in im}
    for im in list(bpy.data.images):
        if "bs_somme" in im or not im.packed_file or im.source != "FILE":
            continue
        mark = hashlib.sha1(im.packed_file.data).hexdigest() + im.colorspace_settings.name
        if mark in known:
            im.user_remap(known[mark])
            bpy.data.images.remove(im)
            continue
        im["bs_somme"], known[mark] = mark, im
        if max(im.size) > 1024:
            im.scale(im.size[0] * 1024 // max(im.size), im.size[1] * 1024 // max(im.size))


def _import(path, clip, frame, bone="", rest_m=0.0):
    """Maillages du GLB figés sur une image d'un clip, au repère du modèle ; hauteur ramenée à 1. Rend aussi, pour un Élite, le
    repère porté par l'os `bone` : des mètres du jeu au repos vers ce même modèle ; rest_m : sa hauteur au repos dans le jeu."""
    before, actions = set(bpy.data.objects), set(bpy.data.actions)
    bpy.ops.import_scene.gltf(filepath=path)
    _light_images()
    got = [o for o in bpy.data.objects if o not in before]
    rig = next((o for o in got if o.type == "ARMATURE"), None)
    mine = [a for a in bpy.data.actions if a not in actions]
    action = next((a for a in mine if a.name.startswith(clip)), None)
    if rig and action:
        data = rig.animation_data_create()
        for track in list(data.nla_tracks):
            data.nla_tracks.remove(track)
        data.action = action
        if len(action.slots):
            data.action_slot = action.slots[0]
        a, b = action.frame_range
        bpy.context.scene.frame_set(int(a + (b - a) * frame))
    if rig and not action:
        raise SystemExit("clip {} absent de {} ({})".format(clip, path, [a.name for a in mine]))
    dg = bpy.context.evaluated_depsgraph_get()
    skins = [o for o in got if o.type == "MESH" and not o.name.startswith("Icosphere")]

    def baked():
        out = []
        for o in skins:
            e = o.evaluated_get(dg)
            out.append(bpy.data.meshes.new_from_object(e))
            out[-1].transform(e.matrix_world)
        return out
    out, hold = baked(), None
    low, high = _bounds(out)
    if bone:
        joint = rig.pose.bones.get(bone) or rig.pose.bones[bone.replace("mixamorig:", "mixamorig_")]
        moved = rig.matrix_world @ joint.matrix @ joint.bone.matrix_local.inverted() @ rig.matrix_world.inverted()
        rig.data.pose_position = "REST"
        dg.update()
        rest = baked()
        foot, top = _bounds(rest)
        for me in rest:
            bpy.data.meshes.remove(me)
        hold = Matrix.Scale(1 / (high - low), 4) @ Matrix.Translation((0, 0, -low)) @ moved @ Matrix.Translation((0, 0, foot)) @ Matrix.Scale((top - foot) / rest_m, 4)
    for o in got:
        bpy.data.objects.remove(o)
    for me in out:
        me.transform(Matrix.Scale(1 / (high - low), 4) @ Matrix.Translation((0, 0, -low)))
    return out, hold


def ground(x, y):
    """Hauteur du sol sous un point : dalles, marches et socles bas."""
    hit, at, *_ = bpy.context.scene.ray_cast(bpy.context.evaluated_depsgraph_get(), Vector((x, y, 2.2)), Vector((0, 0, -1)), distance=3.5)
    return at.z if hit else 0.0


def places(view, half, radius=None):
    """30 ou 60 places devant la caméra, sans se toucher, dans l'arène ; la première est celle du boss."""
    hero, yaw = spot(view)
    rng = random.Random("foule " + view)
    a = math.radians(yaw)
    f, r = (math.sin(a), -math.cos(a)), (math.cos(a), math.sin(a))
    inside = lambda x, z, m: math.hypot(x, z) < radius - m if radius else max(abs(x), abs(z)) < half - m
    out = []
    kinds = [k for k, n in RULES["composition"].items() for _ in range(n * crowd_size(view) // 30)]
    rng.shuffle(kinds)
    boss = (hero[0] + f[0] * 14 - r[0] * 6, hero[1] + f[1] * 14 - r[1] * 6)
    kept = [(boss, 3.0), (hero, 2.2)]
    for kind in kinds:
        for _ in range(4000):
            d, s = 3.5 + 20 * rng.random() ** 1.3, rng.uniform(-1.05, 1.05)
            s *= d + 1.5
            at = (hero[0] + f[0] * d + r[0] * s, hero[1] + f[1] * d + r[1] * s)
            if inside(*at, 1.2) and all(math.hypot(at[0] - q[0], at[1] - q[1]) > m + .75 for q, m in kept):
                kept.append((at, .75))
                out.append((kind, at, yaw + 180 + rng.uniform(-35, 35), rng.randrange(2), rng.uniform(.95, 1.07)))
                break
    # Élites : le premier de chaque type demandé, à distance de combat (6 à 14 m), là où le joueur doit les trier
    far = lambda q: math.hypot(q[1][0] - hero[0], q[1][1] - hero[1])
    for kind in RULES["elites"]:
        own = [i for i, q in enumerate(out) if q[0] == kind]
        if own:
            i = min(own, key=lambda i: abs(far(out[i]) - 9))
            out[i] = (kind + "+",) + out[i][1:]
    # un ennemi sur six prépare un coup, parmi les deux tiers les plus proches ; les autres marchent ou attendent
    ready = sorted(range(len(out)), key=lambda i: far(out[i]))[:len(out) * 2 // 3]
    ready = set(random.Random("attaque " + view).sample(ready, len(out) // 6))
    out = [q[:3] + (int(i in ready),) + q[4:] for i, q in enumerate(out)]
    return hero, yaw, boss, out


# --- Matière du jeu : réglage de couleur de setup_materials.py, puis rang de lumière ---------------------------------

def _merged(name):
    def lay(base, over):
        for k, v in over.items():
            base[k] = lay(base.get(k) or {}, v) if isinstance(v, dict) else v
        return base
    base = json.load(open(os.path.join(REPO, "assets/data", name), encoding="utf-8"))
    return lay(base, json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/reglages", name), encoding="utf-8")))


LOOK = _merged("enemies.json")["look"]


def look_of(kind):
    """Saturation, teinte linéaire et rouge franc d'un type, comme setup_materials.py les pose ; neutre pour héros et boss."""
    out = {"saturation": 1.0, "tint": "#FFFFFF", "brightness": 1.0, "rouge_franc": 0.0, "rouge_eteint": 0.0, "repos": 1.0}
    if kind in RULES["height_m"] and not os.environ.get("BS_SANS_LOOK"):
        for own in (LOOK["default"], LOOK["types"].get(kind, {})):
            out.update({k: v for k, v in own.items() if k in out})
    out["rim"] = kind in RULES["height_m"] and not os.environ.get("BS_SANS_LISERE")
    c = [int(out["tint"][k:k + 2], 16) / 255 * out["brightness"] for k in (1, 3, 5)]
    out["linear"] = [v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4 for v in c]
    return out


def _skin(t, p, skin, math_, link):
    """Branche sur une matière la peau du jeu (peau.py), cuite de près et de loin ; entre les deux, le grain s'éteint avec la distance
    comme dans matiere.hlsl > BsPres, à la finesse d'un écran 1080p."""
    def tex(path, linear):
        n = t.nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(path, check_existing=True)
        n.image.colorspace_settings.name = "Non-Color" if linear else "sRGB"
        return n.outputs[0]
    color, finish = (tex(path, k) for k, path in enumerate(skin["loin"]))
    if skin["pres"]:
        eye = t.nodes.new("ShaderNodeCameraData")
        step = math_("MULTIPLY", eye.outputs["View Distance"], 2 * math.tan(math.radians(FOV / 2)) * 100 / 1920)
        fade = t.nodes.new("ShaderNodeMapRange")
        fade.interpolation_type = "SMOOTHSTEP"
        link(step, fade.inputs[0])
        fade.inputs[1].default_value, fade.inputs[2].default_value = .4 * skin["loin_cm"], skin["loin_cm"]

        def blend(far, near):
            n = t.nodes.new("ShaderNodeMix")
            n.data_type = "RGBA"
            link(fade.outputs[0], n.inputs[0])
            link(near, n.inputs[6])
            link(far, n.inputs[7])
            return n.outputs[2]
        color, finish = (blend(far, tex(path, k)) for k, (far, path) in enumerate(zip((color, finish), skin["pres"])))
    split = t.nodes.new("ShaderNodeSeparateColor")
    link(finish, split.inputs[0])
    link(color, p.inputs["Base Color"])
    link(split.outputs[1], p.inputs["Roughness"])
    link(split.outputs[2], p.inputs["Metallic"])
    p.inputs["Specular IOR Level"].default_value = skin["specular"]


def _window_group():
    """Fenêtre sur le boss (setup_materials.py > VEIL), en nœuds ; Crowd.show y pose sa place à l'écran."""
    g = bpy.data.node_groups.get("BS_Fenetre")
    if g:
        return g
    g = bpy.data.node_groups.new("BS_Fenetre", "ShaderNodeTree")
    g.interface.new_socket("Ouvert", in_out="OUTPUT", socket_type="NodeSocketFloat")
    new, link = g.nodes.new, g.links.new

    def m(op, a, b):
        n = new("ShaderNodeMath")
        n.operation = op
        for k, v in enumerate((a, b)):
            link(v, n.inputs[k])
        return n.outputs[0]
    at, place = new("ShaderNodeSeparateXYZ"), {}
    link(new("ShaderNodeCameraData").outputs["View Vector"], at.inputs[0])
    for name in "XYWH":
        place[name] = new("ShaderNodeValue")
        place[name].name = "place " + name
        place[name].outputs[0].default_value = 1e-4 if name in "WH" else 0
    side = [m("DIVIDE", m("SUBTRACT", m("DIVIDE", at.outputs[k], at.outputs[2]), place[a].outputs[0]), place[b].outputs[0]) for k, a, b in ((0, "X", "W"), (1, "Y", "H"))]
    square = [m("MULTIPLY", v, v) for v in side]
    total, root = m("ADD", *[m("MULTIPLY", v, v) for v in square]), new("ShaderNodeMath")
    root.operation, root.inputs[1].default_value = "POWER", .25
    link(total, root.inputs[0])
    soft = new("ShaderNodeMapRange")
    soft.interpolation_type = "SMOOTHSTEP"
    link(root.outputs[0], soft.inputs[0])
    for k, v in enumerate((1.0, 1.0 + SHARED["rangs"]["voile"]["fondu"], 1.0, 0.0), 1):
        soft.inputs[k].default_value = v
    link(soft.outputs[0], new("NodeGroupOutput").inputs[0])
    return g


def _hush(m, share):
    """FBSCrowdRank::TrophyLight : le trophée d'un Élite qui attend, plus sourd ; entier dès qu'il attaque."""
    new, link = m.node_tree.nodes.new, m.node_tree.links.new
    info, split, wait, crowd, dim = new("ShaderNodeObjectInfo"), new("ShaderNodeSeparateColor"), new("ShaderNodeMapRange"), new("ShaderNodeMath"), new("ShaderNodeVectorMath")
    link(info.outputs["Color"], split.inputs[0])
    link(split.outputs[1], wait.inputs[0])
    for k, v in enumerate((.5, 1.0, share - 1, 0.0), 1):
        wait.inputs[k].default_value = v
    crowd.operation, crowd.inputs[2].default_value = "MULTIPLY_ADD", 1.0
    link(wait.outputs[0], crowd.inputs[0])
    link(split.outputs[2], crowd.inputs[1])   # rien dans un duel
    dim.operation = "SCALE"
    base = m.node_tree.nodes["Principled BSDF"].inputs["Base Color"]
    if base.is_linked:
        link(base.links[0].from_socket, dim.inputs[0])
    else:
        dim.inputs[0].default_value = base.default_value[:3]
    link(crowd.outputs[0], dim.inputs["Scale"])
    link(dim.outputs[0], base)


def _boss_rim(boss_id):
    """Liseré propre à un boss (reglages/bosses.json > model > lisere), sinon celui de tous les boss."""
    return dict(READ["bosses"], **_merged("bosses.json").get(boss_id, {}).get("model", {}).get("lisere", {}))


def dress(me, kind, model_id, path):
    """Pose sur les matières d'un figurant les nœuds de couleur du jeu. Le rang vient de la couleur de l'objet : rouge = recul,
    vert = éclat, bleu = clarté de la foule (l'équivalent du nombre par primitive d'Unreal). Le corps reçoit sa peau du jeu ; une lueur
    ou une arme, à part dans le GLB, garde ses cartes et prend la couleur du type."""
    tier = SHARED["rangs"]["image"]
    for m in me.materials:
        if not m or not m.use_nodes or m.get("bs_rang"):
            continue
        m["bs_rang"] = 1
        t = m.node_tree
        look, skin = look_of(kind), peau.baked(model_id, path)
        if m.name.split(".")[0] != skin["nom"] or os.environ.get("BS_SANS_LOOK"):
            skin = None
        else:
            look.update({"saturation": 1.0, "linear": [1, 1, 1], "rouge_franc": 0.0, "rouge_eteint": 0.0})      # déjà dans la peau
        new, link = t.nodes.new, t.links.new

        def math_(op, a, b):
            n = new("ShaderNodeMath")
            n.operation = op
            for k, v in enumerate((a, b)):
                if isinstance(v, (int, float)):
                    n.inputs[k].default_value = v
                else:
                    link(v, n.inputs[k])
            return n.outputs[0]

        def source(socket):
            if socket.is_linked:
                return socket.links[0].from_socket
            n = new("ShaderNodeRGB" if socket.type == "RGBA" else "ShaderNodeValue")
            n.outputs[0].default_value = socket.default_value
            return n.outputs[0]
        info = new("ShaderNodeObjectInfo")
        split = new("ShaderNodeSeparateColor")
        link(info.outputs["Color"], split.inputs[0])
        back, lead, lift = split.outputs
        # setup_materials.py > RANG_KEEP : l'annonce d'un attaquant qui laisse voir le boss reste entière
        pane = new("ShaderNodeGroup")
        pane.node_tree = _window_group()
        gone = math_("MULTIPLY", math_("SUBTRACT", 1.0, info.outputs["Alpha"]), pane.outputs[0])
        whole = math_("DIVIDE", 1.0, math_("SUBTRACT", 1.0, math_("MULTIPLY", gone, lead)))
        calm = math_("MINIMUM", math_("MULTIPLY", back, 3.0), 1.0)
        for p in [n for n in t.nodes if n.type == "BSDF_PRINCIPLED"]:
            if skin:
                _skin(t, p, skin, math_, link)
            code = new("ShaderNodeGroup")
            code.node_tree = _color_group()
            for k, v in (("Saturation", look["saturation"]), ("Rouge", max(look["rouge_franc"], look["rouge_eteint"])), ("Gris", tier["fond_gris"]), ("Fond", tier["fond_gain"]),
                         ("Eclat", SHARED["rangs"]["boss_gain"][model_id] if kind == "boss" else tier["attaque_gain"]), ("Menage", 0 if kind == "boss" else tier["clair_menage"]),
                         ("Fond clair", tier["fond_clair"])):
                code.inputs[k].default_value = v
            code.inputs["Teinte"].default_value = look["linear"] + [1]
            code.inputs["Pur"].default_value = list(peau.DULL if look["rouge_eteint"] else peau.RED) + [1]
            link(math_("SUBTRACT", 1.0, math_("MULTIPLY", calm, 1 - look["repos"])), code.inputs["Repos"])
            link(source(p.inputs["Base Color"]), code.inputs["Couleur"])
            link(back, code.inputs["Recul"])
            link(lead, code.inputs["Avant"])
            link(math_("ADD", 1.0, math_("MULTIPLY", lift, tier["foule_gain"] - 1)), code.inputs["Foule"])
            link(code.outputs[0], p.inputs["Base Color"])
            rough = source(p.inputs["Roughness"])
            link(math_("ADD", rough, math_("MULTIPLY", math_("SUBTRACT", 1.0, rough), math_("ADD", math_("MULTIPLY", back, tier["fond_mat"]), math_("MULTIPLY", lead, 0 if kind == "boss" else tier["attaque_mat"])))), p.inputs["Roughness"])
            if look["rim"]:
                _edge(t, p, code.outputs[0], back, lead, lift, whole, math_, link)
            elif kind == "boss" and not os.environ.get("BS_SANS_LISERE"):
                _edge(t, p, code.outputs[0], None, None, None, whole, math_, link, _boss_rim(model_id))
            glow = source(p.inputs["Emission Strength"])
            alive = math_("SUBTRACT", 1.0, math_("MULTIPLY", calm, 1 - tier["fond_lueur"]))
            if kind != "boss":
                alive = math_("ADD", alive, math_("MULTIPLY", lead, tier["attaque_lueur"] - 1))
            link(math_("MULTIPLY", math_("MULTIPLY", glow, alive), whole), p.inputs["Emission Strength"])
        # l'effacement devant un boss : dans le jeu une trame fine, ici la même part de transparence
        for o in [n for n in t.nodes if n.type == "OUTPUT_MATERIAL" and n.inputs[0].is_linked]:
            clear, both = new("ShaderNodeBsdfTransparent"), new("ShaderNodeMixShader")
            link(math_("SUBTRACT", 1.0, gone), both.inputs[0])
            link(clear.outputs[0], both.inputs[1])
            link(o.inputs[0].links[0].from_socket, both.inputs[2])
            link(both.outputs[0], o.inputs[0])


READ = json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/presentation.json"), encoding="utf-8"))["readability"]


def _edge(t, p, color, back, lead, lift, whole, math_, link, rule=None):
    """Liseré des ennemis (presentation.json > readability, setup_materials.py > Rim) : la teinte de la matière à pleine valeur, sur les
    bords ; les rangs le règlent. rule : celui d'un boss, que les rangs ne touchent pas ; albedo : part de la teinte de la matière."""
    tier, own = SHARED["rangs"]["image"], rule is not None
    rule = rule or READ["enemies"]
    new = t.nodes.new
    side, hue, full, tint, light, both = (new("ShaderNode" + k) for k in ("LayerWeight", "SeparateColor", "CombineColor", "Mix", "Emission", "AddShader"))
    side.inputs["Blend"].default_value = .5
    if p.inputs["Normal"].is_linked:
        link(p.inputs["Normal"].links[0].from_socket, side.inputs["Normal"])
    hue.mode = full.mode = "HSV"
    link(color, hue.inputs[0])
    link(hue.outputs[0], full.inputs[0])
    link(hue.outputs[1], full.inputs[1])
    full.inputs[2].default_value = 1
    tint.data_type, tint.blend_type, tint.inputs[0].default_value = "RGBA", "MULTIPLY", 1
    soft = new("ShaderNodeMix")
    soft.data_type, soft.inputs[0].default_value, soft.inputs[6].default_value = "RGBA", rule.get("albedo", 0.0), (1, 1, 1, 1)
    link(full.outputs[0], soft.inputs[7])
    link(soft.outputs[2], tint.inputs[6])
    tint.inputs[7].default_value = list(rang.linear(rule["color"])) + [1]
    scale = whole if own else math_("ADD", math_("ADD", 1.0, math_("MULTIPLY", back, tier["fond_lisere"] - 1)), math_("MULTIPLY", lead, tier["attaque_lisere"] - 1))
    scale = scale if own else math_("MULTIPLY", math_("MULTIPLY", scale, whole), math_("ADD", 1.0, math_("MULTIPLY", lift, tier["foule_lisere"] - 1)))
    link(tint.outputs[2], light.inputs["Color"])
    link(math_("MULTIPLY", math_("POWER", side.outputs["Facing"], rule["power"]), math_("MULTIPLY", scale, rule["rim"])), light.inputs["Strength"])
    after = [l.to_socket for l in p.outputs[0].links]
    link(p.outputs[0], both.inputs[0])
    link(light.outputs[0], both.inputs[1])
    for socket in after:
        link(both.outputs[0], socket)


def _color_group():
    """GODOT_SATURATION, ROUGE_FRANC et RANG de setup_materials.py, en nœuds."""
    g = bpy.data.node_groups.get("BS_Rang")
    if g:
        return g
    g = bpy.data.node_groups.new("BS_Rang", "ShaderNodeTree")
    for name in ("Couleur", "Teinte", "Pur"):
        g.interface.new_socket(name, in_out="INPUT", socket_type="NodeSocketColor")
    for name in ("Saturation", "Rouge", "Recul", "Avant", "Gris", "Fond", "Eclat", "Foule", "Menage", "Fond clair", "Repos"):
        g.interface.new_socket(name, in_out="INPUT", socket_type="NodeSocketFloat")
    g.interface.new_socket("Sortie", in_out="OUTPUT", socket_type="NodeSocketColor")
    new, link = g.nodes.new, g.links.new
    i, o = new("NodeGroupInput").outputs, new("NodeGroupOutput")

    def m(op, a, b=0.0, clamp=False):
        n = new("ShaderNodeMath")
        n.operation, n.use_clamp = op, clamp
        for k, v in enumerate((a, b)):
            if isinstance(v, (int, float)):
                n.inputs[k].default_value = v
            else:
                link(v, n.inputs[k])
        return n.outputs[0]
    lerp = lambda a, b, t: m("ADD", m("MULTIPLY", a, m("SUBTRACT", 1.0, t)), m("MULTIPLY", b, t))

    def cut(socket):
        n = new("ShaderNodeSeparateColor")
        link(socket, n.inputs[0])
        return list(n.outputs[:3])
    own, tint = cut(i["Couleur"]), cut(i["Teinte"])
    shown = [m("POWER", c, 1 / 2.2) for c in own]
    mean = m("DIVIDE", m("ADD", m("ADD", shown[0], shown[1]), shown[2]), 3.0)
    grey = [m("POWER", m("MAXIMUM", lerp(mean, s, i["Saturation"]), 0.0), 2.2) for s in shown]
    # ROUGE_FRANC : un tissu rouge garde sa couleur ; son vert et son bleu descendent, il ne passe pas par le gris
    side = m("MAXIMUM", own[1], own[2])
    red = m("MULTIPLY", i["Rouge"], m("MULTIPLY", m("SUBTRACT", m("DIVIDE", own[0], m("ADD", side, .002)), 1.35), 1.6, True))
    red = m("MINIMUM", red, 1.0)
    pure = [m("MULTIPLY", own[0], k) for k in cut(i["Pur"])]
    c = [m("MULTIPLY", lerp(a, b, red), t) for a, b, t in zip(grey, pure, tint)]
    lum = m("ADD", m("ADD", m("MULTIPLY", c[0], .2126), m("MULTIPLY", c[1], .7152)), m("MULTIPLY", c[2], .0722))
    dull = m("MULTIPLY", i["Recul"], i["Gris"])
    # une matière déjà claire monte moins, et recule davantage : ni crème devant, ni phare au fond
    up = m("MULTIPLY", lerp(1.0, i["Eclat"], i["Avant"]), i["Foule"])
    up = m("ADD", 1.0, m("DIVIDE", m("SUBTRACT", up, 1.0), m("ADD", 1.0, m("MULTIPLY", lum, i["Menage"]))))
    down = m("DIVIDE", lerp(1.0, i["Fond"], i["Recul"]), m("ADD", 1.0, m("MULTIPLY", m("MULTIPLY", lum, i["Recul"]), i["Fond clair"])))
    gain = m("MULTIPLY", m("MULTIPLY", up, down), i["Repos"])
    out = new("ShaderNodeCombineColor")
    for k, v in enumerate(c):
        link(m("MULTIPLY", lerp(v, lum, dull), gain), out.inputs[k])
    link(out.outputs[0], o.inputs[0])
    return g


class Crowd:
    """Figurants de la scène courante. `cast` : collection des seuls personnages, pour les lumières du canal 1."""

    def __init__(self, half, radius=None, boss="contremaitre"):
        self.half, self.radius, self.cache, self.live = half, radius, {}, []
        self.cast = bpy.data.collections.get("Figurants") or bpy.data.collections.new("Figurants")
        self.dark = bpy.data.collections.get("Figurants sombres") or bpy.data.collections.new("Figurants sombres")
        self.boss, self.boss_id, self.grooves, self.who = RULES["boss"][boss], boss, {}, {}

    def _put(self, z, key, path, clip, frame, height, at, face, index, elite=""):
        kind = key.rstrip("01+")
        if key not in self.cache:
            self.cache[key] = _import(path, clip, frame, TROPHY["types"][kind]["bone"] if elite else "", RULES["height_m"].get(kind, 0))
        x, y = -at[1], -at[0]
        T = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(90 - face), 4, "Z") @ Matrix.Scale(height, 4)
        meshes, hold = self.cache[key]
        self.who[index] = kind + ("+" if elite else "")
        for me in meshes:
            dress(me, kind, {"hero": "fantassin", "boss": self.boss_id}.get(kind, kind), path)
        worn = [(me, T) for me in meshes]
        if elite:
            spot = TROPHY["types"][kind]
            pin = T @ hold @ Matrix.Translation(spot["at_m"]) @ Matrix.Rotation(-math.radians(spot["lean_deg"]), 4, "X") @ Matrix.Scale(spot["size"], 4)
            worn += [(me, pin) for me in self._armory(kind, elite)]
        for me, at_world in worn:
            o = bpy.data.objects.new("Fig_" + key, me)
            o.matrix_world, o.pass_index = at_world, index
            tier = self.tier.get(index, 0.0)
            # héros et boss ont une autre matière : la clarté de la foule ne les touche pas
            o.color = (max(tier, 0), max(-tier, 0), self.lift if index > 2 else 0, 1 - self.veil.get(index, 0.0))
            bpy.context.scene.collection.objects.link(o)
            self.cast.objects.link(o)
            if kind in SHARED["sombres"]["types"]:
                self.dark.objects.link(o)
            self.live.append(o)

    def _armory(self, kind, color):
        """Trophées dont les gouttières luisent de la couleur de l'affixe."""
        if (kind, color) not in self.grooves:
            self.grooves[kind, color] = _trophy(kind)
            hush = SHARED["rangs"].get("trophee", {}).get(kind)
            for m in {m for me in self.grooves[kind, color] for m in me.materials if hush}:
                _hush(m, hush)
            for me in self.grooves[kind, color]:
                for m in me.materials:
                    if "lueur" in m.name:
                        n = m.node_tree.nodes["Principled BSDF"]
                        for l in list(n.inputs["Emission Color"].links):
                            m.node_tree.links.remove(l)
                        c = [int(color[k:k + 2], 16) / 255 for k in (1, 3, 5)]
                        n.inputs["Emission Color"].default_value = [v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4 for v in c] + [1]
                        n.inputs["Emission Strength"].default_value = TROPHY["glow"]
        return self.grooves[kind, color]

    def show(self, view, foes=True):
        for o in self.live:
            bpy.data.objects.remove(o)
        self.live, self.who = [], {}
        bpy.context.view_layer.update()
        hero, yaw, boss, others = places(view, self.half, self.radius)
        models = os.path.join(REPO, "assets", "models")
        if not os.path.exists(HERO_GLB):
            raise SystemExit("Fantassin du jeu absent : godot --headless --path . -s unreal/tools/export_fantassin_glb.gd -- " + HERO_GLB)
        plan = [("hero", HERO_GLB, "ual__Sword_Idle", 0, 1.86, hero, yaw, 1)]
        if foes:
            b = self.boss
            plan.append(("boss", os.path.join(models, "bosses", b["glb"]), b["clip"], .3, b["height_m"], boss, yaw + 165, 2))
            for i, (name, at, face, k, size) in enumerate(others):
                kind, elite = name.rstrip("+"), RULES["elites"][name[:-1]] if name.endswith("+") else ""
                clip, frame = (("move", .3), ("attack_windup", .7))[k]
                plan.append((name + str(k), model(kind), clip, frame, RULES["height_m"][kind] * size * (elite_scale(kind) if elite else 1), at, face, 3 + i, elite))
        eye, look, _ = camera(hero, yaw)
        cfg, sight = SHARED["rangs"], ((-eye.y, eye.z, -eye.x), (-look.y, look.z, -look.x))
        near = lambda at: math.hypot(at[0] - hero[0], at[1] - hero[1]) < cfg["voile"]["pres_m"]
        stand = [rang.Foe(index, (at[0], (RULES["fly_m"].get(kind, 0) + height * .5), at[1]), height, elite, index == 2, key.endswith("1"), False, cfg["voile"]["largeur"].get(kind, .56), near(at))
                 for key, path, clip, frame, height, at, face, index, *rest in plan if index > 1
                 for kind, elite in [(key.rstrip("01+"), "+" in key)]]
        stand = [f._replace(wide=cfg["voile"]["largeur"].get(self.boss_id, .56)) if f.boss else f for f in stand]
        self.stand = stand
        self.ranks = rang.still(stand, *sight, cfg)
        # une image fixe : tous ceux qui cachent le boss ont eu le temps de s'effacer ; un attaquant, moins, et son annonce reste entière
        veil, total = cfg["voile"], rang.covered(stand, *sight, cfg)
        self.veil = {} if os.environ.get("BS_SANS_RANGS") else {f.mask: rang.strength(f, veil) for f in stand if rang.hides(f, stand, *sight, cfg, total) >= veil["part"]}
        self.veiled, self.pierced = {f.mask for f in stand if f.mask in self.veil and not (f.ready or f.near)}, {f.mask for f in stand if f.mask in self.veil and (f.ready or f.near)}
        self.place = rang.window(stand, *sight) if self.veil else None
        for name, v in zip("XYWH", self.place or (0, 0, 1e-4, 1e-4)):
            _window_group().nodes["place " + name].outputs[0].default_value = v
        self.lift = 0 if os.environ.get("BS_SANS_RANGS") else rang.force(len(self.ranks), SHARED["rangs"])
        # FBSCrowdRank::VeiledRank : celui qui s'efface en attendant devient sombre, pas un tas de fils clairs
        self.tier = {} if os.environ.get("BS_SANS_RANGS") else {**self.ranks, **{i: 1.0 for i in self.veiled}}
        # le sol d'abord : pas de figurant debout sur un autre
        for z, p in [(ground(-p[5][1], -p[5][0]) + RULES["fly_m"].get(p[0].rstrip("01+"), 0), p) for p in plan]:
            self._put(z, *p)
        return hero, yaw

    def seen(self, shoot):
        """Numéros de figurant par pixel, ceux qui s'effacent en attendant retirés, et part du boss que l'on voit : sans personne devant
        lui pour référence, avant l'effacement, puis avec. Un attaquant devant le boss reste compté comme un corps plein : sa lecture ne
        doit rien à sa transparence. shoot() : rend les numéros de la scène telle quelle."""
        def count(kept):
            for o in self.live:
                o.hide_render = not kept(o.pass_index)
            return np.rint(shoot()).astype(int)
        clear = [(o, tuple(o.color)) for o in self.live]
        for o, own in clear:
            o.color = own[:3] + (1.0,)   # sinon Blender compte le corps derrière
        whole, solid = count(lambda i: i < 3) == 2, count(lambda i: True)
        # ce que chaque point du corps de devant laisse passer : tout l'effacement sur le boss, rien à côté
        self.cover, self.clear = solid, np.zeros(solid.shape)
        at = np.isin(solid, list(self.veil))
        if at.any():
            w, h = (bpy.context.scene.render.resolution_x, bpy.context.scene.render.resolution_y)
            row, col = np.divmod(np.nonzero(at.ravel())[0], w)
            reach = math.tan(math.radians(FOV / 2)) * 2 / w
            open_ = np.vectorize(rang.opening, excluded=(0, 3))(self.place, (col + .5 - w / 2) * reach, (h / 2 - row - .5) * reach, SHARED["rangs"]["voile"]["fondu"])
            self.clear[at] = open_ * np.array([self.veil[i] for i in solid[at]])
        self.ghost = np.isin(solid, list(self.veiled)) & (self.clear > .5 * SHARED["rangs"]["voile"]["force"])
        index, part = solid, (solid == 2).astype(float)
        if self.veiled:
            behind = count(lambda i: i not in self.veiled)
            index = np.where(self.ghost, behind, solid)
            part = np.maximum(part, self.clear * (behind == 2))
        if self.pierced:
            part = np.maximum(part, self.clear * (count(lambda i: i not in self.pierced) == 2))
        if self.veiled and self.pierced:   # à travers un corps de chaque sorte
            part = np.maximum(part, self.clear * SHARED["rangs"]["voile"]["force_attaque"] * (count(lambda i: i not in self.veil) == 2))
        for o in self.live:
            o.hide_render = False
        for o, own in clear:
            o.color = own
        full = max(int(whole.sum()), 1)
        return index, {"avant": round(int((solid == 2).sum()) / full, 3), "vu": round(float(part.sum()) / full, 3),
                       "effaces": [self.who[i] for i in sorted(self.veiled)], "perces": [self.who[i] for i in sorted(self.pierced)]}


def elite_scale(kind):
    """Taille d'un Élite de ce type (enemies.json > elite), celle du jeu."""
    if os.environ.get("BS_ELITES_GEANTS"):
        return 1.6
    own = _merged("enemies.json")
    return own["types"].get(kind, {}).get("elite_mods", {}).get("body_scale", own["elite"]["scale"])


# BS_CONTOUR : un autre fichier de réglages, pour essayer sans toucher à celui du jeu
SHARED = json.load(open(os.environ.get("BS_CONTOUR") or os.path.join(REPO, "unreal/BestSlayer/Data/contour_personnages.json"), encoding="utf-8"))


def rim(map_id):
    """Réglage de la lumière des personnages d'une arène (Data/contour_personnages.json) ; vide si elle n'en a pas."""
    return {} if os.environ.get("BS_SANS_CONTOUR") else SHARED["arenes"].get(map_id, {})


def follow_lights(crowd, fwd, spec, linear):
    """Lumières de contour qui suivent la caméra (FBSCharacterRim) : personnages seuls, sans ombre. La dernière ne touche que les
    corps sombres. SetSpecularScale : une part de chaque contour n'a pas de reflet."""
    for o in [o for o in bpy.data.objects if o.name.startswith("Contour")]:
        bpy.data.objects.remove(o)
    if not spec:
        return
    flat = Vector((fwd[0], fwd[1], 0)).normalized()
    lamps = [(-1, side * spec["side_deg"], spec["pitch_deg"], spec["lux"] * k, spec["color"]) for side, k in ((1, 1), (-1, spec["second"]))]
    gloss = SHARED["reflet"]
    lamps = [(crowd.cast, *l[:3], l[3] * k, l[4], shine) for l in lamps for k, shine in ((gloss, True), (1 - gloss, False))]
    lamps.append((crowd.cast, 1, spec["front_side_deg"], spec["front_pitch_deg"], spec["front_lux"], spec["front_color"], True))
    gloss = SHARED["sombres"]["reflet"]
    lamps += [(crowd.dark, 1, spec["front_side_deg"], spec["front_pitch_deg"], spec.get("sombres_lux", 0) * k, spec["front_color"], shine) for k, shine in ((gloss, True), (1 - gloss, False))]
    for cast, way, side, pitch, lux, color, shine in lamps:
        if lux <= 0 or not cast.all_objects:   # une collection vide éclairerait tout
            continue
        li = bpy.data.lights.new("Contour", "SUN")
        li.energy, li.color, li.angle, li.use_shadow = lux, linear(color), .02, False
        o = bpy.data.objects.new("Contour", li)
        a, e = -math.radians(side), math.radians(pitch)   # lacet d'Unreal : sens des aiguilles d'une montre
        d = Vector((flat.x * math.cos(a) - flat.y * math.sin(a), flat.x * math.sin(a) + flat.y * math.cos(a), 0)) * (way * math.cos(e)) - Vector((0, 0, math.sin(e)))
        o.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        o.light_linking.receiver_collection, o.visible_glossy = cast, shine
        bpy.context.scene.collection.objects.link(o)


def fixed_lights(cast, star, fill_lux, key_lux, linear):
    """Contre-lumière et appoint fixes des personnages (BSArenaStage::SpawnCharacterFill). star : sens de la lumière de l'astre."""
    common = json.load(open(os.path.join(REPO, "unreal/BestSlayer/Data/presentation.json"), encoding="utf-8"))["character_fill"]
    flat, e = Vector((star[0], star[1], 0)).normalized(), math.radians(common["pitch_deg"])
    for way, lux in ((-1, fill_lux if fill_lux >= 0 else common["lux"]), (1, key_lux)):
        li = bpy.data.lights.new("Personnages", "SUN")
        li.energy, li.color, li.angle, li.use_shadow = max(lux, 0), linear(common["color"]), .01, False
        o = bpy.data.objects.new("Personnages", li)
        o.rotation_euler = (flat * way * math.cos(e) + Vector((0, 0, math.sin(e)))).to_track_quat("-Z", "Y").to_euler()
        o.light_linking.receiver_collection = cast
        bpy.context.scene.collection.objects.link(o)


def _lab(picture):
    linear = np.where(picture <= .04045, picture / 12.92, ((picture + .055) / 1.055) ** 2.4)
    xyz = linear @ np.array([[.4124, .2126, .0193], [.3576, .7152, .1192], [.1805, .0722, .9505]]) / (.9505, 1, 1.089)
    f = np.where(xyz > .008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)


def first_look(lab, index, ranks):
    """Où l'œil va d'abord : l'image réduite à 80 pixels de large et floutée, le point d'un ennemi qui s'écarte le plus de ce qui
    l'entoure (écart CIELAB). Rend le numéro du corps, et la force du plus fort de chaque rang : attaquants et boss, puis qui attend."""
    from scipy.ndimage import gaussian_filter
    step = lab.shape[1] // 80
    h, w = lab.shape[0] // step, lab.shape[1] // step
    small = lab[:h * step, :w * step].reshape(h, step, w, step, 3).mean((1, 3))
    blur = lambda s: np.stack([gaussian_filter(small[..., c], s) for c in range(3)], -1)
    pull = np.linalg.norm(blur(1.2) - blur(8), axis=-1)
    best = {}
    for i in ranks:
        part = gaussian_filter((index[:h * step, :w * step] == i).reshape(h, step, w, step).mean((1, 3)), 1.2)
        if part.max() >= .2:
            best[i] = float((pull * (part >= min(.5, part.max() * .8))).max())
    lead = lambda i: ranks[i] <= -.99
    top = lambda test: max([v for i, v in best.items() if test(i)], default=0.0)
    return max(best, key=best.get), round(top(lead), 1), round(top(lambda i: not lead(i)), 1)


def measure(picture, index, albedo=None, who=None, ranks=None, boss=None, ghost=None, sky=None):
    """picture : H × W × 3 affichée (0 à 1) ; index : numéro de figurant par pixel ; albedo : couleur propre de la matière (linéaire),
    pour savoir si l'éclairage la couvre d'un reflet pâle ; who : type de chaque figurant ; ranks : son rang de lumière ;
    ghost : pixels couverts par un corps qui s'efface, dont les bords sont comptés à part ;
    sky : pixels de ciel ; « ciel », la part de la lumière du fond, autour d'un corps, qui vient d'eux."""
    from scipy.ndimage import binary_dilation, binary_erosion, find_objects, gaussian_filter
    w = np.array([.2126, .7152, .0722])
    shown = picture @ w
    light = np.where(picture <= .04045, picture / 12.92, ((picture + .055) / 1.055) ** 2.4) @ w
    index = np.rint(index).astype(int)
    lab = _lab(picture)
    out = {"noir": float((shown < RULES["dark_below"]).mean()), "moyenne": float(shown.mean()), "brule": float((shown > .97).mean()), "ennemis": []}
    boxes = find_objects(np.maximum(index, 0), max_label=max(int(index.max()), 0))
    px = picture.shape[1] / 960
    for k, box in enumerate(boxes, 1):
        if k < 2 or box is None:
            continue
        grow = int(6 * px) + 2
        y, x = (slice(max(b.start - grow, 0), b.stop + grow) for b in box)
        me, L = index[y, x] == k, light[y, x]
        if me.sum() < RULES["small_pixels"] * px * px:
            continue   # trop loin ou trop caché pour compter
        behind = binary_dilation(me, iterations=max(int(5 * px), 2)) & (index[y, x] == 0)
        if behind.sum() < 12:
            continue
        rim = me & ~binary_erosion(me, iterations=max(int(2 * px), 1))
        back, body, edge = L[behind].mean() + 1e-4, L[me].mean() + 1e-4, np.sort(L[rim])[-max(rim.sum() // 4, 1):].mean() + 1e-4
        ratio, line = body / back, edge / back
        # chaque pixel du contour contre la couleur du décor à cet endroit ; un bord caché par un autre personnage ne compte pas
        mask = (index[y, x] == 0).astype(float)
        weight = gaussian_filter(mask, 4 * px)
        local = np.stack([gaussian_filter(lab[y, x][..., c] * mask, 4 * px) for c in range(3)], -1) / np.maximum(weight, 1e-6)[..., None]
        band = me & ~binary_erosion(me, iterations=max(round(4 * px), 1)) & (weight > .12)
        cut = float((np.linalg.norm(lab[y, x] - local, axis=-1)[band] >= RULES["color_gap"]).mean()) if band.any() else 0.0
        bright = ratio >= RULES["body_ratio"] or ratio <= 1 / RULES["body_ratio"]
        ok = bright or line >= RULES["edge_ratio"] or cut >= RULES["color_share"]
        out["ennemis"].append({"id": k, "corps": round(float(ratio), 2), "lisere": round(float(line), 2), "contour": round(cut, 2), "clair": bool(bright), "fond": round(float(back), 3), "ciel": round(float((L * sky[y, x])[behind].sum() / max(L[behind].sum(), 1e-6)), 2) if sky is not None else 0.0, "ok": bool(ok),
                               "aire": int(me.sum() / px / px), "centre": [round((x.start + x.stop) / 2 / picture.shape[1], 3), round((y.start + y.stop) / 2 / picture.shape[0], 3)]})
        if albedo is not None:
            own = np.clip(albedo[y, x][me], 0, 1)
            own = _lab(np.where(own <= .0031308, own * 12.92, 1.055 * np.maximum(own, 1e-6) ** (1 / 2.4) - .055))[:, 0]
            now = lab[y, x][me][:, 0]
            # part du corps couverte d'un reflet pâle, bien plus clair que sa matière : du chrome, plus une couleur
            out["ennemis"][-1]["reflet"] = round(float(((now > RULES["glare_light"]) & (now > own + RULES["glare_over"])).mean()), 3)
        if who:
            out["ennemis"][-1]["type"] = who[k]   # « + » : Élite
        if ranks:
            out["ennemis"][-1].update(rang=round(ranks.get(k, 0.0), 2), lumiere=round(float(body), 4))
    if ranks:
        lit = lambda test: [e["lumiere"] for e in out["ennemis"] if test(e)]
        ready, wait = lit(lambda e: e["rang"] < 0), lit(lambda e: e["rang"] > 0)
        if ready and wait:
            out["attaque"] = round(float(np.median(ready) / np.median(wait)), 2)   # clarté de ceux qui préparent un coup, contre ceux qui attendent
        # le boss et chaque Élite contre chaque ennemi ordinaire qui attend : part des paires où le premier est plus clair
        wins = lambda own: round(float(np.mean([a > b for a in own for b in wait])), 3) if own and wait else None
        out["paires"] = {"boss": wins(lit(lambda e: e["id"] == 2)), "elites": wins(lit(lambda e: e["type"].endswith("+"))),
                         "tous": wins(lit(lambda e: e["id"] == 2 or e["type"].endswith("+")))}
        first, lead, rest = first_look(lab, index, ranks)
        out["regard"] = {"type": who[first], "rang": round(ranks[first], 2), "devant": lead, "attend": rest}
    if boss:
        out["boss"] = boss
    known = [e["id"] for e in out["ennemis"]]
    if ghost is not None and ghost.any():
        out["touches_voile"] = touching(lab, np.where(ghost, index, 0), known, px)
        index = np.where(ghost, 0, index)
    out["touches"] = touching(lab, index, known, px)
    out["petits_vus"], out["deux_fois"] = len(out["ennemis"]), sum(e["clair"] for e in out["ennemis"])
    seen = [e for e in out["ennemis"] if e["aire"] >= RULES["min_pixels"]]
    out["vus"], out["detaches"] = len(seen), sum(e["ok"] for e in seen)
    out["corps_median"] = float(np.median([e["corps"] for e in seen])) if seen else 0
    out["reflet"] = float(np.mean([e.get("reflet", 0) for e in seen])) if seen else 0.0
    out["tenu"] = out["noir"] <= RULES["dark_share"] and out["detaches"] >= RULES["detached_share"]["soixante" if ranks and len(ranks) > 45 else "trente"] * out["vus"]
    return out


def touching(lab, index, ids, px):
    """Bords communs de deux ennemis à l'écran : écart CIELAB entre les couleurs moyennes de part et d'autre, tous les 6 px environ
    le long du bord. Rend, par paire qui se touche assez longtemps : [a, b, longueur (pixels à 960), écart médian, part du bord sous touch_gap]."""
    from scipy.ndimage import gaussian_filter
    rows_ = {}
    known = np.isin(index, ids)
    soft = {}

    def side(k):
        if k not in soft:
            ys, xs = np.nonzero(index == k)
            y0, y1, x0, x1 = max(ys.min() - 12, 0), ys.max() + 13, max(xs.min() - 12, 0), xs.max() + 13
            mask = (index[y0:y1, x0:x1] == k).astype(float)
            w = np.maximum(gaussian_filter(mask, 2.5 * px), 1e-6)
            soft[k] = (y0, x0, np.stack([gaussian_filter(lab[y0:y1, x0:x1, c] * mask, 2.5 * px) for c in range(3)], -1) / w[..., None])
        return soft[k]
    for dy, dx in ((0, 1), (1, 0)):
        a, b = index[:index.shape[0] - dy, :index.shape[1] - dx], index[dy:, dx:]
        ys, xs = np.nonzero((a != b) & known[:a.shape[0], :a.shape[1]] & known[dy:, dx:])
        for y, x in zip(ys, xs):
            i, j = int(index[y, x]), int(index[y + dy, x + dx])
            (yi, xi, li), (yj, xj, lj) = side(i), side(j)
            gap = np.linalg.norm(li[y - yi, x - xi] - lj[y + dy - yj, x + dx - xj])
            rows_.setdefault((min(i, j), max(i, j)), []).append(float(gap))
    return [[a, b, round(len(g) / px, 1), round(float(np.median(g)), 1), round(float(np.mean(np.array(g) < RULES["touch_gap"])), 3)]
            for (a, b), g in sorted(rows_.items()) if len(g) >= RULES["touch_pixels"] * px]


def merged(m, veiled=False):
    """Part des bords entre ennemis qui se fondent l'un dans l'autre ; veiled : avec ceux qu'on voit à travers un corps effacé."""
    edges = m["touches"] + (m.get("touches_voile", []) if veiled else [])
    total = sum(t[2] for t in edges)
    return sum(t[2] * t[4] for t in edges) / total if total else 0.0


def backdrop(path, crowd, picture, position, index, eye, fwd, hero, yaw):
    """Fond d'une mêlée pour aaa-preview (BS_FOND) : image d'avant la courbe de tons, profondeur, sol libre, puis le héros et chaque
    ennemi. Repère d'Unreal en cm, y du côté droit. picture : H × W × 3 affichée ; position : H × W × 3 en mètres, repère de Blender."""
    h, w = picture.shape[:2]
    y = np.clip(picture, 0, .995).astype("f8") ** 2.2          # l'inverse exact de la courbe de vfx-preview/sheet.py
    a, b, c = 2.51 - 2.43 * y, .03 - .59 * y, -.14 * y
    scene = (-b + np.sqrt(b * b - 4 * a * c)) / (2 * a)
    depth = ((position - np.array(eye)) @ np.array(fwd)) * 100
    seen = np.abs(position).sum(-1) > 1e-6
    ground = seen & (np.rint(index) == 0) & (np.abs(position[..., 2]) < .25)
    flip = lambda v: (v[0] * 100, -v[1] * 100, v[2] * 100)
    turn = math.radians(yaw)
    foes = [(o.matrix_world.translation, o.pass_index) for o in crowd.live if o.pass_index > 1]
    spots = list({i: flip(at) for at, i in reversed(foes)}.items())
    with open(path, "wb") as f:
        np.array([w, h, len(spots)], "i4").tofile(f)
        np.array([*flip(eye), fwd[0], -fwd[1], fwd[2], -hero[1] * 100, hero[0] * 100, 0, math.cos(turn), math.sin(turn), 0], "f4").tofile(f)
        np.array([[*at, float(crowd.who[i].endswith("+"))] for i, at in spots], "f4").reshape(-1, 4).tofile(f)
        np.dstack([scene, np.where(seen, depth, 1e6), ground]).astype("f4").tofile(f)


def tell(name, m):
    text = "{} : noirs {:.1%}, détachés {}/{}, deux fois plus clairs {}/{}, reflets {:.1%}, bords fondus {:.1%} (avec le voile {:.1%})".format(
        name, m["noir"], m["detaches"], m["vus"], m["deux_fois"], m["petits_vus"], m["reflet"], merged(m), merged(m, True))
    if m.get("paires"):
        ready = [e for e in m["ennemis"] if e["rang"] <= -.99 and e["id"] != 2]
        text += ", attaquants x{} (reflets {:.1%}, deux fois {}/{}), paires boss {} Élites {} tous {}, regard {type} {rang} ({devant} contre {attend})".format(
            m.get("attaque", 0), float(np.mean([e.get("reflet", 0) for e in ready])) if ready else 0, sum(e["clair"] for e in ready), len(ready), *m["paires"].values(), **m["regard"])
    return text + (", boss vu {vu:.0%} (sans effacement {avant:.0%}) effacés {effaces} percés {perces}".format(**m["boss"]) if "boss" in m else "")


def record(path, name, m):
    """Ajoute la mesure au relevé JSON du dossier, avec l'empreinte des réglages qui l'ont donnée (empreinte.py)."""
    m["reglages"] = stamp(name.split("_")[0])
    book = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
    book[name] = m
    with open(path, "w", encoding="utf-8") as f:
        json.dump(book, f, ensure_ascii=False, indent=1)
