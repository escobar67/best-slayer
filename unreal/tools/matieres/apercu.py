"""Aperçu de la matière de près, sans Unreal : le vrai GLB, le vrai calcul (matiere.hlsl, traduit mot à mot en OSL), les vrais
réglages (Data/matieres.json, looks du jeu), éclairés comme la Fonderie ou le Radôme au couchant (valeurs d'arena_render*.json).

  python apercu.py <sortie.jpg> <modèle> [--vue jeu|contact|visage] [--lieu fonderie|radome] [--taille 960x540] [--ech 48]
         [--pose clip:part] [--exports dossier] [--viser x,y,z] [--point x,hauteur] [--recul m] [--seul avant|apres]
         [--annonce 1] [--coup 1] [--fonte 0.5] [--cadre 0.28,0.72,0,1]
Besoins : pip install bpy numpy pillow scipy. `--exports` : dossier des GLB sortis de Godot ou préparés (héros, Soigneur, Volant, ennemis).
L'image montre l'avant à gauche, l'après à droite. Approché : Lumen (rebonds), TSR, brouillard et décor (un sol de pierre et un mur).
"""
import argparse
import json
import math
import os
import re
import sys
import tempfile
import types
import warnings

import bpy
import numpy as np
from mathutils import Vector
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path[:0] = [HERE, TOOLS, os.path.join(TOOLS, "arena", "fonderie"), os.path.join(TOOLS, "arena", "foule")]
ARGV, sys.argv = sys.argv, sys.argv[:1]
import glb_np  # noqa: E402
import foule  # noqa: E402
import material_look  # noqa: E402
import matiere_noeuds  # noqa: E402
import matiere_regles  # noqa: E402
import preview as fonderie  # noqa: E402 — courbe du film, ciel et valeurs de la Fonderie
import regards  # noqa: E402

warnings.filterwarnings("ignore", category=DeprecationWarning)

REPO = fonderie.REPO


def data(*p):
    with open(os.path.join(REPO, *p), encoding="utf-8") as f:
        return json.load(f)


# --- HLSL → OSL ----------------------------------------------------------------------------------------------------------

def osl_functions():
    """matiere.hlsl en OSL : trois mots changent, pas une formule."""
    text = open(os.path.join(HERE, "matiere.hlsl"), encoding="utf-8").read()
    text = re.sub(r"\bfloat3\b", "vector", text)
    text = re.sub(r"\blerp\b", "mix", text)
    text = re.sub(r"\bout (float|vector)\b", r"output \1", text)
    return text


def vec(v):
    return "vector({:.6f}, {:.6f}, {:.6f})".format(*v)


SHADER = """
FUNCTIONS
shader matiere_bruit(vector Repos = 0, output vector UV = 0)
{
	REGLAGES
	vector q = BsBruitUV(Repos, MACRO[0]);
	UV = vector(q[0], 1.0 - q[1], 0);   // Unreal lit v vers le bas, Blender vers le haut
}
shader matiere_plans(vector Zone0 = 0, vector Repos = 0, vector ReposN = 0, float Bruit = 0.5, output vector UV1 = 0, output vector UV2 = 0)
{
	REGLAGES
	vector P1; vector P2; float w1;
	vector plan = BsChoix(BsUn(Zone0), APLAN, BPLAN, CPLAN);
	BsPlans(Repos, normalize(ReposN), Bruit, plan[0], P1, P2, w1);
	if (SIMPLE > 0.5) { P1 = BsPlan(Repos, normalize(ReposN), Bruit, plan[0]); }
	UV1 = vector(P1[0], 1.0 - P1[1], 0);
	UV2 = vector(P2[0], 1.0 - P2[1], 0);
}
// Bruit 3D de l'usure peinte et de la dissolution (nœud Noise d'Unreal, FBodyNoise de setup_materials.py)
float hacher(vector p) { vector q = p * 0.3183099 + 0.1; q = (q - floor(q)) * 17.0; float h = q[0] * q[1] * q[2] * (q[0] + q[1] + q[2]); return h - floor(h); }
float bruit3(vector p)
{
	vector i = floor(p); vector f = p - i; vector u = f * f * (3.0 - 2.0 * f);
	float low = mix(mix(hacher(i), hacher(i + vector(1, 0, 0)), u[0]), mix(hacher(i + vector(0, 1, 0)), hacher(i + vector(1, 1, 0)), u[0]), u[1]);
	float high = mix(mix(hacher(i + vector(0, 0, 1)), hacher(i + vector(1, 0, 1)), u[0]), mix(hacher(i + vector(0, 1, 1)), hacher(i + vector(1, 1, 1)), u[0]), u[1]);
	return mix(low, high, u[2]);
}
// LIMB_LIGHT de setup_play_materials.py : l'annonce monte le long du membre qui frappe
float membre(vector Q, vector A, vector B, float R)
{
	vector along = B - A; vector rel = Q - A;
	float t = clamp(dot(rel, along) / max(dot(along, along), 0.001), 0, 1);
	return R > 0.0 ? 1.0 - smoothstep(0.8, 1.35, length(rel - along * t) / R) : 0.0;
}
shader matiere(color Base = 0, float Rug0 = 0.5, float Met0 = 0, vector NCarte = 0, vector Zone0 = 0, float Courbe0 = 0.5, color Lueur = 0,
	vector Repos = 0, vector ReposN = 0, float Bruit = 0.5, vector NPiece = 0, vector Piece0 = 0,
	vector A1 = 0, vector A2 = 0, vector B1 = 0, vector B2 = 0, vector C1 = 0, vector C2 = 0,
	output color Couleur = 0, output float Rugosite = 0.5, output float Metal = 0, output vector Normale = 0, output color Emission = 0, output float Opacite = 1)
{
	REGLAGES
	vector Q = Repos;
	vector Nr = normalize(ReposN);
	vector c0 = (vector)Base;
	// Ordre du maître : saturation de Godot (déjà faite sur l'image), teinte, usure des matières peintes
	float grain = bruit3(Q * GRIME_SCALE);
	c0 = c0 * TEINTE * mix(1.0 - GRIME, 1.0, grain);
	float r0 = clamp(mix(RUG_MIN, 1.0, clamp(Rug0 * RUG_K * mix(GRIME_RUG, 1.0, grain), 0, 1)), 0, 1);
	float m0 = max(Met0 * MET_K, MET_MIN);
	vector Zone = Zone0 * ACTIF;
	vector Qx = Dx(Q); vector Qy = Dy(Q);
	float pas = max(length(Qx), length(Qy)) * PX;
	float force0 = BsForce(Zone);
	Zone = BsUn(Zone);
	float pres = force0 > 0.0 ? BsPres(pas, MACRO[2]) : 0.0;
	float pieces = PIECES * ACTIF;
	float vu = max(pres, pieces);
	float macro = 0.5; float dessus = 0.0;
	if (force0 > 0.0 && vu > 0.0) { macro = Bruit; dessus = BsDessus(Nr, Bruit); } else { vu = 0.0; }
	vector plan = BsChoix(Zone, APLAN, BPLAN, CPLAN);
	vector P1; vector P2; float w1;
	BsPlans(Q, Nr, macro, plan[0], P1, P2, w1);
	if (SIMPLE > 0.5) { P1 = BsPlan(Q, Nr, macro, plan[0]); w1 = 1.0; }
	vector t1 = vector(0.5, 0.5, 0.5); vector t2 = t1;
	float force = force0 * pres;
	if (force > 0.0) { t1 = BsChoix(Zone, A1, B1, C1); t2 = BsChoix(Zone, A2, B2, C2); }
	vector g = (BsPente(t1, P1[2]) * w1 + BsPente(t2, P2[2]) * (1.0 - w1)) * (plan[1] * force);
	float ton = mix(0.5, mix(t2[2], t1[2], w1), force);
	float moyen = Piece0[0] * pieces; float etat = Piece0[1] * pieces;
	float nu; float crasse; float filet; float poudre;
	BsUsure(force0, Courbe0, ton, macro, etat, dessus, BsChoix(Zone, AUSE, BUSE, CUSE), COULE[1], dot(Zone, POUDREF), vu, nu, crasse, filet, poudre);
	vector accord = BsChoix(Zone, AACCORD, BACCORD, CACCORD);
	vector nupbr = BsChoix(Zone, ANUPBR, BNUPBR, CNUPBR);
	Couleur = (color)BsCouleur(c0, force0, ton, macro, moyen, vu, nu, crasse, filet, poudre, accord, plan[2], MACRO[1], BsDessous(BsChoix(Zone, ANU, BNU, CNU), POUDRET, COULE[0], etat), CRASSE, COULET, POUDRET);
	BsRugMetal(r0, m0, force0, ton, nu, crasse, filet, poudre, BsChoix(Zone, ARUG, BRUG, CRUG), nupbr[2], nupbr, COULE[2], Rugosite, Metal);
	// Gradient de surface : la pente, connue dans la pose de repos, suit la surface posée
	vector Px = Dx(P); vector Py = Dy(P);
	vector R1 = cross(Py, N); vector R2 = cross(N, Px);
	float det = dot(Px, R1);
	vector pente = 0;
	if (abs(det) > 1e-20) pente = (dot(g, Qx) * R1 + dot(g, Qy) * R2) / det;
	// Q en cm, P en mètres : la pente (cm par cm) redevient sans unité. Un filet comble le relief : film lisse
	pente = pente * 0.01 * (1.0 - 0.6 * filet);
	if (pieces > 0.0) pente = pente - (NPiece / max(dot(NPiece, N), 0.05) - N);
	Normale = normalize(NCarte / max(dot(NCarte, N), 0.05) - pente);
	float face = 1.0 - clamp(dot(Normale, I), 0, 1);   // Cycles : I va vers l'œil
	float bord = 1.0 - clamp(dot(N, I), 0, 1);
	Emission = Lueur + (color)(RIMC * (RIM * pow(face, 4.0)));
	// Surcouches du jeu, additives : annonce (M_TelegraphOverlay) et coup reçu (M_AaaHitRim)
	float trait = pow(bord, 3.2);
	float lit = max(membre(Q, MA1, MB1, MR1), membre(Q, MA2, MB2, MR2));
	Emission += (color)(ANNONCEC * (ANNONCE * 4.0 * max(trait * 0.10, trait * 0.10 + lit * (0.012 + 0.95 * trait * smoothstep(0.15, 0.6, trait)))));
	float touche = PORTEE > 1.0 ? 1.0 - smoothstep(0.3 * PORTEE, PORTEE, 100.0 * length(P - COUPA - COUPD * dot(P - COUPA, COUPD))) : 1.0;
	Emission += (color)(COUPC * COUP * (pow(bord, 6.0) * COUPB * mix(COUPL, 1.0, touche) + COUPK * touche));
	Couleur = (color)max((vector)Couleur, vector(0, 0, 0));
	if (FONTE > 0.0)
	{
		vector p = P * FONTEB;
		float n = clamp((0.65 * bruit3(p) + 0.35 * bruit3(p * 2.3 + 7.1) - 0.22) / 0.56, 0, 1);
		float v = mix(n, 1.0 - clamp(P[2] / FONTEH, 0, 1), FONTEP);
		float cut = mix(-(FONTEL + FONTEC), 1.0, FONTE);
		float edge = 1.0 - smoothstep(cut, cut + FONTEL, v);
		float brule = 1.0 - smoothstep(cut + FONTEL, cut + FONTEL + FONTEC, v);
		Opacite = v >= cut ? 1.0 : 0.0;
		Couleur = mix(Couleur, FONTENOIR, clamp(brule * 0.7, 0, 1));
		Emission = Emission * (1.0 - brule) + mix(FONTEBORD, FONTECHAUD, edge * edge) * (FONTEE * edge);
	}
}
"""


class Param:
    def __init__(self, kind, name, out, value):
        self.name, self.isoutput, self.value = name, out, value
        self.isclosure = self.varlenarray = self.isstruct = False
        self.metadata = []
        sem = types.SimpleNamespace(COLOR="c", POINT="p", VECTOR="v", NORMAL="n")
        base = types.SimpleNamespace(INT="i", FLOAT="f", STRING="s")
        agg = types.SimpleNamespace(SCALAR="s")

        class T:
            arraylen = 0
        t = T()
        t.vecsemantics = types.SimpleNamespace(**vars(sem))
        t.basetype, t.aggregate = base, agg
        self.type, self.kind = t, kind


def script_node(tree, source, name, shader="matiere"):
    """Nœud de script Cycles ; les prises sont déclarées ici (le module oslquery manque à la roue bpy)."""
    folder = tempfile.mkdtemp(prefix="bs-osl-")
    path = os.path.join(folder, name + ".osl")
    with open(path, "w", encoding="utf-8") as f:
        f.write(source)
    import _cycles
    if not _cycles.osl_compile(path, path[:-3] + "oso"):
        raise RuntimeError("OSL refusé : " + path)
    node = tree.nodes.new("ShaderNodeScript")
    head = source[source.index("shader " + shader + "("):]
    head = head[head.index("(") + 1:head.index(")\n{")]
    kinds = {"color": "NodeSocketColor", "float": "NodeSocketFloat", "vector": "NodeSocketVector"}
    for out, kind, pin in re.findall(r"(output )?(color|float|vector) (\w+) =", head):
        (node.outputs if out else node.inputs).new(type=kinds[kind], name=pin, identifier=pin)
    node.mode = "EXTERNAL"
    node.filepath = path[:-3] + "oso"
    return node


ETAT = {"annonce": 0.0, "coup": 0.0, "fonte": 0.0, "critique": False, "zone": True, "touche": None}


def tuned(name):
    """Valeurs propres à Unreal, posées par-dessus celles du jeu."""
    return data("unreal", "BestSlayer", "Data", "reglages", name)


def etats(model_id, path, high):
    """Constantes des surcouches du jeu : annonce sur le membre qui frappe, coup reçu, dissolution."""
    zero = (0, 0, 0)
    v = {"ANNONCE": 0.0, "ANNONCEC": zero, "MA1": zero, "MB1": zero, "MR1": 0.0, "MA2": zero, "MB2": zero, "MR2": 0.0, "COUP": 0.0, "COUPC": zero, "COUPA": zero, "COUPD": zero, "COUPB": 2.0, "COUPK": 0.0, "COUPL": 1.0, "PORTEE": 0.0, "FONTE": 0.0,
         "FONTEB": 1.0, "FONTEH": 2.0, "FONTEP": .5, "FONTEL": .025, "FONTEC": .16, "FONTENOIR": zero, "FONTEBORD": zero, "FONTECHAUD": zero, "FONTEE": 0.0}
    feedback, boss = data("assets", "data", "feedback.json"), data("assets", "data", "bosses.json").get(model_id, {})
    lin = material_look.tint_linear
    if model_id == "fantassin":
        return v
    if ETAT["coup"]:
        # Après l'éclat de 33 ms : la couleur du héros (ici le Fantassin), éclaircie de `hit_tint`, comme FBSAaaFlash::Hit
        hero, pale = lin(feedback["impact"]["hero_colors"]["fantassin"]), lin(feedback["rim"]["hit_color"])
        rim = {**feedback["rim"], **tuned("feedback.json").get("rim", {})}
        kind = "crit" if ETAT["critique"] else "hit"
        at, along = matiere_regles.contact(model_id)
        if ETAT["touche"]:
            at = ETAT["touche"]
        v.update({"COUPB": rim[kind + "_strength"], "COUPK": rim[kind + "_emission"], "COUPL": rim.get("hit_far", 1.0), "COUPA": at, "COUPD": along,
                  "PORTEE": matiere_regles.portee(model_id, rim) if ETAT["zone"] else 0.0})
        v.update({"COUP": ETAT["coup"], "COUPC": tuple(h + (c - h) * feedback["rim"]["hit_tint"] for h, c in zip(hero, pale))})
    if ETAT["fonte"]:
        d = {**feedback["enemy_dissolve"], **data("unreal", "BestSlayer", "Data", "presentation.json")["dissolve"]}
        # Un boss s'évapore à sa couleur (BSBossRemains.cpp), un ennemi mêle la sienne au liseré (BSDissolve.cpp)
        vanish = {**boss.get("model", {}).get("shatter", {}).get("vanish", {}),
                  **tuned("bosses.json").get(model_id, {}).get("model", {}).get("shatter", {}).get("vanish", {})}
        own, coal = d["body_colors"].get(model_id), d.get("ember_colors", {}).get(model_id)
        edge = np.array(lin(vanish.get("edge_color") or coal or d["edge_color"]))
        if own and not coal and not vanish:
            edge = edge + (np.array(lin(own)) - edge) * d["body_mix"]
        hot = np.array(lin(d["hot_color"]))
        hot = hot + (edge - hot) * (vanish.get("hot_tint", 0.0) if vanish else d.get("hot_tint", 0.0))
        v.update({"FONTE": ETAT["fonte"], "FONTEB": d["noise_scale"] * 2.0 / high, "FONTEH": high, "FONTEP": d["height_bias"], "FONTEL": d["edge_width"], "FONTEC": d["char_width"],
                  "FONTENOIR": lin(d["char_color"]), "FONTEBORD": tuple(edge), "FONTECHAUD": tuple(hot), "FONTEE": vanish.get("edge_energy", d["edge_energy"]) * d["edge_gain"]})
    limbs = data("unreal", "BestSlayer", "Data", "animation.json")["strike_glow"].get(model_id, {}).get("default", [])
    if ETAT["annonce"] and limbs:
        color = boss.get("model", {}).get("telegraph") or feedback["telegraph"]["colors"].get(model_id, "#E0331F")
        v.update({"ANNONCE": ETAT["annonce"], "ANNONCEC": lin(color)})
        gltf, binary = glb_np.load(path)
        mesh = glb_np.body(gltf, binary)
        names = [gltf["nodes"][j].get("name", "").split(":")[-1] for j in gltf["skins"][0]["joints"]]
        lead = mesh["os"][np.arange(len(mesh["p"])), mesh["poids"].argmax(1)]
        k = 100 * matiere_regles.echelle(model_id)
        for i, limb in enumerate(limbs[:2], 1):
            # Le membre, au repos : l'axe long des points tenus par ses os (les écarts exacts du jeu sont dans les axes d'Unreal)
            own = mesh["p"][np.isin(lead, [n for n, b in enumerate(names) if b in (limb["from"], limb.get("to"))])] * k
            own = np.stack([own[:, 0], -own[:, 2], own[:, 1]], 1)
            mid, axis = own.mean(0), np.linalg.svd(own - own.mean(0), full_matrices=False)[2][0]
            lo, hi = np.percentile((own - mid) @ axis, (15, 85))
            v.update({"MA%d" % i: mid + axis * lo, "MB%d" % i: mid + axis * hi, "MR%d" % i: limb["r"] * k})
    return v


def shader_source(near, look, on, keep="matiere", state=None):
    p = near or {"scalars": {}, "vectors": {}, "planches": {}}
    v = p["vectors"]
    parts = re.split(r"(?=^shader )", SHADER, flags=re.M)      # un fichier OSL ne porte qu'un shader
    extra = SHADER[SHADER.index("// Bruit 3D"):SHADER.index("shader matiere(color")] if keep == "matiere" else ""
    s = parts[0].replace("FUNCTIONS", osl_functions()) + extra + next(t for t in parts if t.startswith("shader " + keep + "("))
    if keep != "matiere":
        s = s.split("// Bruit 3D")[0]
    values = {"ACTIF": "1.0" if on and v else "0.0", "TEINTE": vec(look["teinte"]), "GRIME_SCALE": "{:.6f}".format(look["WearScale"] * 1.6),
              "GRIME_RUG": str(look["WearRoughnessMin"]), "GRIME": str(look["Grime"]), "RUG_MIN": str(look["RoughnessMin"]),
              "RUG_K": str(look["RoughnessFactor"] * look["RoughnessScale"]), "MET_K": str(look["MetallicFactor"] * look["MetallicScale"]),
              "MET_MIN": str(look["MetallicMin"]), "RIMC": vec(look["rim_color"]), "RIM": str(look["rim"]),
              "PX": "{:.4f}".format(bpy.context.scene.render.resolution_x / 2560.0),   # taille d'un pixel à l'écran du jeu, en 1440p
              "SIMPLE": "1.0" if p.get("niveau") == "simple" else "0.0", "PIECES": str(p["scalars"].get("PiecesForce", 0.0))}
    for name, default in matiere_noeuds.VECTEURS:
        key = {"CrasseTeinte": "CRASSE", "CouleTeinte": "COULET", "CouleReglage": "COULE", "PoudreTeinte": "POUDRET", "PoudreForce": "POUDREF",
               "MacroReglage": "MACRO"}.get(name, name.upper())
        values[key] = vec(v.get(name, default))
    for key, value in (state or {}).items():
        values[key] = vec(value) if np.ndim(value) else "{:.6f}".format(value)
    return s.replace("REGLAGES", "\n\t".join("{} {} = {};".format("vector" if v.startswith("vector") else "float", k, v) for k, v in values.items()))


# --- Modèles -------------------------------------------------------------------------------------------------------------

def model_glb(model_id, exports):
    entry = next(m for m in data("unreal", "tools", "models.json")["models"] if m["id"] == model_id)
    path = entry["path"]
    for p in ([os.path.join(exports, model_id + ".glb"), os.path.join(exports, os.path.basename(path) + ".glb")] if exports else []) + \
            [regards.glb_materials.repo_glb(entry)]:
        if os.path.exists(p):
            return p
    raise SystemExit("GLB introuvable : " + model_id)


def saturate_image(img, sat):
    """Saturation de Godot : sur l'octet sRGB, vers la moyenne des canaux (GODOT_SATURATION du maître)."""
    if abs(sat - 1.0) < 1e-3:
        return img
    px = np.empty(len(img.pixels), np.float32)
    img.pixels.foreach_get(px)
    px = px.reshape(-1, 4)
    m = px[:, :3].mean(1, keepdims=True)
    px[:, :3] = np.clip(m + (px[:, :3] - m) * sat, 0, 1)
    out = bpy.data.images.new(img.name + "_sat", *img.size)
    out.pixels.foreach_set(px.ravel())
    out.pack()
    return out


def raw_image(name, rgb):
    img = bpy.data.images.new(name, rgb.shape[1], rgb.shape[0], is_data=True, float_buffer=True)
    img.pixels.foreach_set(np.dstack([rgb, np.ones(rgb.shape[:2], np.float32)]).ravel())
    img.pack()
    return img


def load(model_id, exports, pose, at, on):
    """Pose le modèle à l'échelle du jeu ; renvoie ses maillages et de quoi changer avant/après."""
    before, acts = set(bpy.data.objects), set(bpy.data.actions)
    path = model_glb(model_id, exports)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    scale = matiere_regles.echelle(model_id)
    for o in new:
        if o.name.startswith("Icosphere"):
            o.hide_render = True
    bpy.context.view_layer.update()
    meshes = [o for o in new if o.type == "MESH" and not o.hide_render]
    for o in meshes:
        me, mw = o.data, np.array(o.matrix_world)
        co = np.empty(len(me.vertices) * 3, np.float32)
        me.vertices.foreach_get("co", co)
        co = (co.reshape(-1, 3) @ mw[:3, :3].T + mw[:3, 3]) * 100 * scale
        me.attributes.new("repos", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", co.astype(np.float32).ravel())
        no = np.empty(len(me.loops) * 3, np.float32)
        me.corner_normals.foreach_get("vector", no)
        no = no.reshape(-1, 3) @ np.linalg.inv(mw[:3, :3])
        me.attributes.new("repos_n", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", no.astype(np.float32).ravel())
    root = bpy.data.objects.new("racine_" + model_id, None)
    bpy.context.scene.collection.objects.link(root)
    for o in new:
        if o.parent is None:
            o.parent = root
        if o.type == "ARMATURE":
            clip, part = pose.split(":")
            got = [a for a in bpy.data.actions if a not in acts and a.name.split(".")[0] == clip]
            if got:
                o.animation_data_create()
                o.animation_data.action, a = got[0], got[0]
                o.animation_data.action_slot = a.slots[0]
                f = a.frame_range[0] + (a.frame_range[1] - a.frame_range[0]) * float(part)
                bpy.context.scene.frame_set(int(f), subframe=f % 1)
                freeze(o)
            else:
                o.data.pose_position = "REST"
    root.scale = (scale,) * 3
    root.location = at
    switch = []
    bpy.context.view_layer.update()
    high = max((o.matrix_world @ Vector(c)).z for o in meshes for c in o.bound_box)
    for o in meshes:
        for slot in o.material_slots:
            if slot.material and "bs" not in slot.material:
                slot.material = slot.material.copy()
                slot.material["bs"] = 1
                switch.append(dress(slot.material, model_id, path, on, high))
    return meshes, switch


def freeze(arm):
    """Garde la pose en place quand un second modèle change l'image courante."""
    for b in arm.pose.bones:
        b["m"] = [c for row in b.matrix_basis for c in row]
    arm.animation_data_clear()
    from mathutils import Matrix
    for b in arm.pose.bones:
        m = b["m"]
        b.matrix_basis = Matrix((m[0:4], m[4:8], m[8:12], m[12:16]))


def dress(mat, model_id, path, on, high):
    """Remplace la matière importée par la copie du maître ; renvoie une fonction (actif) qui rebranche le calcul."""
    look = regards.look(model_id, mat.name.split(".")[0], path)
    entries = regards.glb_materials.read_materials(path)
    lueur = next((m for m in entries if m["name"] == mat.name.split(".")[0]), entries[0])["vectors"]["emissivefactor"]   # le maître multiplie l'image par ce facteur
    tree = mat.node_tree
    bsdf = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")

    def source(socket):
        node = bsdf.inputs[socket].links[0].from_node if bsdf.inputs[socket].links else None
        while node and node.type != "TEX_IMAGE":
            link = next((i.links[0] for i in node.inputs if i.links), None)
            node = link.from_node if link else None
        return node.image if node else None
    base, rough, normal, emi = (source(s) for s in ("Base Color", "Roughness", "Normal", "Emission Color"))
    strength = bsdf.inputs["Emission Strength"].default_value
    tree.nodes.clear()

    def tex(image, linear):
        n = tree.nodes.new("ShaderNodeTexImage")
        n.image = image
        if linear:
            n.image = image.copy() if image.colorspace_settings.name != "Non-Color" else image
            n.image.colorspace_settings.name = "Non-Color"
        return n
    link = tree.links.new
    bs = tree.nodes.new("ShaderNodeBsdfPrincipled")
    link(bs.outputs[0], tree.nodes.new("ShaderNodeOutputMaterial").inputs[0])
    b = tex(saturate_image(base, look["Saturation"]), False) if base else None
    r = tex(rough, True) if rough else None
    n = tree.nodes.new("ShaderNodeNormalMap")
    if normal:
        link(tex(normal, True).outputs[0], n.inputs["Color"])
    e = tex(emi, False) if emi else None
    near = matiere_regles.parametres(model_id, materiau=mat.name)
    mask_path = matiere_regles.masque(model_id) if near else ""
    m = curve = None
    if os.path.exists(mask_path):
        px = np.asarray(Image.open(mask_path), dtype=np.float32)[::-1] / 255.0
        # Deux images : Blender multiplierait la couleur par l'alpha (ici les arêtes)
        m, curve = (tex(raw_image(model_id + tag, part), True) for tag, part in (("_zone", px[..., :3]), ("_arete", px[..., 3:].repeat(3, 2))))
    split = tree.nodes.new("ShaderNodeSeparateColor")
    if r:
        link(r.outputs[0], split.inputs[0])
    state = {}
    over = etats(model_id, path, high)
    reads = {}
    rest = []
    for name in ("repos", "repos_n"):
        at = tree.nodes.new("ShaderNodeAttribute")
        at.attribute_name = name
        rest.append(at.outputs["Vector"])
    if m and near:
        bruit_uv = script_node(tree, shader_source(near, look, True, "matiere_bruit"), model_id + "_bruit", "matiere_bruit")
        link(rest[0], bruit_uv.inputs["Repos"])
        bruit = tex(bpy.data.images.load(matiere_regles.BRUIT, check_existing=True), True)
        link(bruit_uv.outputs[0], bruit.inputs[0])
        reads["Bruit"] = bruit.outputs[0]
        if near["pieces"]:
            px = np.asarray(Image.open(matiere_regles.pieces(model_id)), dtype=np.float32)[::-1] / 127.5 - 1.00392
            up = np.stack([-px[..., 0], px[..., 1], np.ones(px.shape[:2], np.float32)], 2)      # v d'Unreal descend, celui de Blender monte
            up /= np.linalg.norm(up, axis=2, keepdims=True)
            bump = tree.nodes.new("ShaderNodeNormalMap")
            link(tex(raw_image(model_id + "_pente", up * 0.5 + 0.5), True).outputs[0], bump.inputs["Color"])
            reads["NPiece"] = bump.outputs[0]
            reads["Piece0"] = tex(raw_image(model_id + "_piece", np.stack([px[..., 2], px[..., 3], px[..., 3] * 0], 2)), True).outputs[0]
        plans = script_node(tree, shader_source(near, look, True, "matiere_plans"), model_id + "_plans", "matiere_plans")
        link(m.outputs[0], plans.inputs["Zone0"])
        link(rest[0], plans.inputs["Repos"])
        link(rest[1], plans.inputs["ReposN"])
        link(reads["Bruit"], plans.inputs["Bruit"])
        for slot, name in near["planches"].items():
            for i in "12":
                t = tex(bpy.data.images.load(matiere_regles.planche(name), check_existing=True), True)
                link(plans.outputs["UV" + i], t.inputs[0])
                reads[slot + i] = t.outputs[0]

    def activate(active):
        if "node" in state:
            tree.nodes.remove(state["node"])
        s = state["node"] = script_node(tree, shader_source(near, look, active, state=over), model_id)
        if b:
            link(b.outputs[0], s.inputs["Base"])
        else:
            s.inputs["Base"].default_value = (*look["base"], 1)
        if r:
            link(split.outputs[1], s.inputs["Rug0"])
            link(split.outputs[2], s.inputs["Met0"])
        else:
            s.inputs["Rug0"].default_value = s.inputs["Met0"].default_value = 1.0
        link(n.outputs[0], s.inputs["NCarte"])
        if m:
            link(m.outputs[0], s.inputs["Zone0"])
            link(curve.outputs[0], s.inputs["Courbe0"])
        link(rest[0], s.inputs["Repos"])
        link(rest[1], s.inputs["ReposN"])
        for pin, out in reads.items():
            link(out, s.inputs[pin])
        if e:
            glow = tree.nodes.new("ShaderNodeVectorMath")
            glow.operation = "MULTIPLY"
            glow.inputs[1].default_value = [c * strength * look["glow"] for c in lueur]
            link(e.outputs[0], glow.inputs[0])
            link(glow.outputs[0], s.inputs["Lueur"])
        for out, pin in (("Couleur", "Base Color"), ("Rugosite", "Roughness"), ("Metal", "Metallic"), ("Normale", "Normal"), ("Emission", "Emission Color"),
                         ("Opacite", "Alpha")):
            link(s.outputs[out], bs.inputs[pin])
        bs.inputs["Emission Strength"].default_value = 1.0
        bs.inputs["Specular IOR Level"].default_value = look["Specular"]
        if DEBUG:
            em = tree.nodes.new("ShaderNodeEmission")
            link(s.outputs[DEBUG], em.inputs[0])
            link(em.outputs[0], next(q for q in tree.nodes if q.type == "OUTPUT_MATERIAL").inputs[0])
    activate(on)
    return activate


# --- Lieux ---------------------------------------------------------------------------------------------------------------

def sun(name, energy, color, direction, soft, shadow=True, cast=None, specular=1.0):
    """specular : SpecularScale d'Unreal, rendu par une lampe jumelle vue des seuls reflets."""
    if specular < 1.0 and specular > 0.0:
        sun(name + "_reflets", energy * specular, color, direction, soft, shadow, cast)
        bpy.data.objects[name + "_reflets"].visible_diffuse = False
    L = bpy.data.lights.new(name, "SUN")
    L.energy, L.color, L.angle, L.use_shadow = energy, color, soft, shadow
    o = bpy.data.objects.new(name, L)
    o.rotation_mode = "QUATERNION"
    o.rotation_quaternion = Vector(direction).to_track_quat("-Z", "Y")
    o.visible_glossy = specular == 1.0
    if cast:
        o.light_linking.receiver_collection = cast
    bpy.context.scene.collection.objects.link(o)


def point(at, cd, color, radius, reach):
    L = bpy.data.lights.new("feu", "POINT")
    L.energy, L.color, L.shadow_soft_size = 4 * math.pi * cd, color, radius
    o = bpy.data.objects.new("feu", L)
    o.location = at
    o.visible_camera = False
    bpy.context.scene.collection.objects.link(o)


def ground(color, rough, wall):
    up = math.pi / 2
    walls = [("mur", 36, at, rot) for at, rot in (((0, 17, -8), (up, 0, 0)), ((0, -17, -8), (up, 0, 0)), ((17, 0, -8), (up, 0, up)), ((-17, 0, -8), (up, 0, up)))]
    for name, size, at, rot in [("sol", 60, (0, 0, 0), (0, 0, 0))] + (walls if wall else []):      # cour fermée : murs de 10 m
        bpy.ops.mesh.primitive_plane_add(size=size, location=at, rotation=rot)
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        t, p = mat.node_tree, next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        co, tx, mx = t.nodes.new("ShaderNodeTexCoord"), t.nodes.new("ShaderNodeTexImage"), t.nodes.new("ShaderNodeMix")
        mp = t.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (.4, .4, .4)
        tx.image = bpy.data.images.load(os.path.join(REPO, "assets/textures/pbr/sol_dalles_cour/albedo.jpg" if name == "sol" else "assets/textures/pbr/mur_grand_appareil/albedo.jpg"), check_existing=True)
        mx.data_type, mx.blend_type, mx.inputs["Factor"].default_value = "RGBA", "MULTIPLY", 1.0
        k = 5.5 if name == "sol" else 8.0
        mx.inputs["B"].default_value = (*[c * k for c in color], 1)
        t.links.new(co.outputs["Object"], mp.inputs[0])
        t.links.new(mp.outputs[0], tx.inputs[0])
        t.links.new(tx.outputs[0], mx.inputs["A"])
        t.links.new(mx.outputs["Result"], p.inputs["Base Color"])
        p.inputs["Roughness"].default_value = rough
        bpy.context.object.data.materials.append(mat)


def sky(pixels, strength):
    img = bpy.data.images.new("ciel", pixels.shape[1], pixels.shape[0], float_buffer=True, is_data=True)
    img.pixels.foreach_set(pixels.astype(np.float32).ravel())
    img.pack()
    w = bpy.context.scene.world = bpy.data.worlds.new("w")
    w.use_nodes = True
    t = w.node_tree
    env = t.nodes.new("ShaderNodeTexEnvironment")
    env.image = img
    bg = next(n for n in t.nodes if n.type == "BACKGROUND")
    bg.inputs[1].default_value = strength
    t.links.new(env.outputs[0], bg.inputs[0])


def godot_dir(deg):
    """Sens d'une lumière de Godot (tangage, lacet) dans le repère de l'aperçu : on regarde +Y, le nord de Godot (−Z)."""
    rx, ry = math.radians(deg[0]), math.radians(deg[1])
    g = (-math.cos(rx) * math.sin(ry), math.sin(rx), -math.cos(rx) * math.cos(ry))
    return Vector((g[0], -g[2], g[1]))


def place(name, cast):
    """Pose les lumières et le fond ; renvoie l'exposition (EV)."""
    lin = fonderie.rgb
    fill = data("unreal", "BestSlayer", "Data", "presentation.json")["character_fill"]
    if name == "fonderie":
        R, L = fonderie.RENDER, fonderie.LIGHT
        d = godot_dir(L["moon_rotation_deg"])
        sun("lune", L["moon_energy"] * R["moon_lux_per_energy"], lin(L["moon_color"]), d, .06, specular=R["moon_specular_scale"])
        flat = Vector((d.x, d.y, 0)).normalized()
        low = Vector((0, 0, math.sin(math.radians(fill["pitch_deg"]))))
        sun("contre", R["character_fill_lux"], lin(fill["color"]), -flat + low, .01, False, cast)
        sun("face", R["character_key_lux"], lin(fill["color"]), flat + low, .01, False, cast)
        # Les braseros de la cour (grille de 9 m) : un devant à gauche, un derrière à droite
        for at in ((-5.2, -3.5, 1.5), (6.0, 4.5, 1.5)):
            point(at, L["brazier_energy"] * R["brazier_cd_per_energy"], lin(R["fire_color"]), R["fire_source_radius_cm"] / 100, L["brazier_range"])
        image = fonderie.sky_image(1024, 512)
        sky(image, L["physique"]["sky_energy"] * R["sky_light_per_energy"])
        ground((.030, .032, .036), .55, True)
        return R["exposure_ev100"]
    R, A = data("unreal", "BestSlayer", "Data", "arena_render_radome.json"), data("assets", "data", "arena_radome.json")
    L = {**A["look_aaa"], **A["look_dusk"]}
    d = godot_dir(L["sun_rotation_deg"])
    sun("soleil", L["sun_energy"] * R["sun_lux_per_energy"], L["sun_color"], d, math.radians(2 * L["sun_soft_deg"]))
    sun("contre", L["rim_energy"] * R["rim_lux_per_energy"], lin(L["rim_color"]), godot_dir(L["rim_rotation_deg"]), .02, False, specular=L["rim_specular"])
    sun("personnages", fill["lux"], lin(fill["color"]), Vector((-d.x, -d.y, -.36)), .01, False, cast)
    for at in ((-6, -4, 3.6), (6, 5, 3.6)):
        point(at, L["accent_energy"] * R["accent_cd_per_energy"] * .4, lin(L["accent_color"]), .15, 12)
    S = L["sky"]
    v = np.linspace(-1, 1, 256)[:, None, None]
    top, mid, low = (np.array(lin(S[k])) for k in ("zenith", "horizon", "ground"))
    img = np.where(v > 0, mid + (top - mid) * np.clip(v * 2.2, 0, 1) ** .6, low * np.ones(3)) * np.ones((256, 512, 1))
    sky(np.dstack([img, np.ones((256, 512))]), L["ambient_energy"] * R["sky_light_per_energy"])
    ground((.055, .055, .058), .7, False)
    tone = data("assets", "data", "arena_grade.json").get("tonemap", {})
    return math.log2(float(tone.get("exposure", 1.0))) + R["exposure_ev"]


def follow(cast, look, name, ids):
    """Contour des personnages qui suit la caméra ; il remplace l'appoint fixe (BSArenaStage::SpawnCharacterFill)."""
    spec = foule.rim(name)
    if not spec:
        return
    for o in [o for o in bpy.data.objects if o.name.split("_")[0] in ("contre", "face", "personnages") and o.light_linking.receiver_collection]:
        bpy.data.objects.remove(o)
    dark = bpy.data.collections.new("Figurants sombres")
    if ids[0] in foule.SHARED["sombres"]["types"]:
        for o in cast.objects:
            dark.objects.link(o)
    foule.follow_lights(types.SimpleNamespace(cast=cast, dark=dark), look.normalized(), spec, fonderie.rgb)


# --- Image ---------------------------------------------------------------------------------------------------------------

def shoot(path, exposure):
    sc = bpy.context.scene
    sc.render.image_settings.file_format = "OPEN_EXR"
    sc.render.image_settings.color_depth = "32"
    sc.render.filepath = path + ".exr"
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(path + ".exr")
    px = np.empty(len(img.pixels), np.float32)
    img.pixels.foreach_get(px)
    w, h = img.size
    px = px.reshape(h, w, 4)[::-1, :, :3].astype(np.float64)
    bpy.data.images.remove(img)
    os.remove(path + ".exr")
    if DEBUG:
        return px
    o = fonderie.film(px * 2 ** exposure)
    return np.where(o <= .0031308, o * 12.92, 1.055 * np.maximum(o, 1e-9) ** (1 / 2.4) - .055)


def main():
    global DEBUG
    ap = argparse.ArgumentParser()
    ap.add_argument("sortie")
    ap.add_argument("modele")
    ap.add_argument("--vue", default="jeu")
    ap.add_argument("--lieu", default="fonderie")
    ap.add_argument("--taille", default="960x540")
    ap.add_argument("--ech", type=int, default=48)
    ap.add_argument("--pose", default="idle:0.3")
    ap.add_argument("--exports", default="")
    ap.add_argument("--viser", default="")
    ap.add_argument("--point", default="", help="x,hauteur (m) : gros plan de ce qui est devant")
    ap.add_argument("--recul", type=float, default=0)
    ap.add_argument("--cote", type=float, default=0, help="degrés autour du modèle")
    ap.add_argument("--seul", default="")
    ap.add_argument("--cadre", default="", help="gauche,droite,bas,haut (0 à 1) : ne rend que cette part de l'image")
    ap.add_argument("--annonce", type=float, default=0, help="0 à 1 : annonce lumineuse sur le membre qui frappe")
    ap.add_argument("--coup", type=float, default=0, help="0 à 1 : éclat d'un coup reçu")
    ap.add_argument("--critique", action="store_true")
    ap.add_argument("--touche", default="", help="x,y,z (m) du point touché ; sans lui, le point que calcule le jeu, coup porté de face")
    ap.add_argument("--partout", action="store_true", help="éclat sur tout le corps, comme avant")
    ap.add_argument("--fonte", type=float, default=0, help="0 à 1 : dissolution du corps")
    ap.add_argument("--voir", default="", help="sortie brute : Couleur, Rugosite, Metal, Normale")
    a = ap.parse_args(ARGV[1:])
    DEBUG = a.voir
    ETAT.update(annonce=a.annonce, coup=a.coup, fonte=a.fonte, critique=a.critique, zone=not a.partout)
    if a.touche:
        ETAT["touche"] = tuple(float(v) for v in a.touche.split(","))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine, sc.cycles.device = "CYCLES", "CPU"
    sc.cycles.shading_system = True
    sc.cycles.samples, sc.cycles.use_denoising = a.ech, True
    sc.cycles.max_bounces, sc.cycles.sample_clamp_indirect = 3, 4
    sc.render.threads_mode, sc.render.threads = "FIXED", 3
    sc.render.resolution_x, sc.render.resolution_y = (int(v) for v in a.taille.split("x"))
    if a.cadre:
        sc.render.use_border = sc.render.use_crop_to_border = True
        sc.render.border_min_x, sc.render.border_max_x, sc.render.border_min_y, sc.render.border_max_y = (float(v) for v in a.cadre.split(","))
    cast = bpy.data.collections.new("Figurants")
    ids = a.modele.split(",")
    switches, x = [], 0.0
    for i, mid in enumerate(ids):
        meshes, sw = load(mid, a.exports, a.pose, (x, 0, 0), True)
        for o in meshes:
            cast.objects.link(o)
        switches += sw
        x += 1.9
    sc.view_layers[0].update()
    dg = bpy.context.evaluated_depsgraph_get()
    pts = np.array([o.evaluated_get(dg).matrix_world @ Vector(c) for o in cast.objects for c in o.evaluated_get(dg).bound_box])
    high, front = pts[:, 2].max(), pts[:, 1].min()
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.angle = math.radians(102)   # champ du jeu, en largeur
    if a.vue == "jeu":      # caméra de jeu : héros à 4 m du boss, recul 3,9 m, épaule 1,1 m
        hero = Vector((0, front - 4.0, 0))
        eye = hero + Vector((1.1, -3.9, 1.9))
        aim = Vector((0.4, 0, max(1.5, high * .42)))
        if len(ids) == 1:
            hm, hs = load("fantassin", a.exports, "ual__Sword_Idle:0.3", hero, True)
            for o in hm:
                cast.objects.link(o)
                o.data.materials  # le héros se tourne vers le boss
            bpy.data.objects["racine_fantassin"].rotation_euler.z = math.pi
            switches += hs
    else:                   # corps à corps : l'œil à 1,6 m du corps, hauteur du torse
        aim = Vector((0, front, high * (.5 if a.vue == "contact" else .8)))
        eye = aim + Vector((.4, -1.8, .15))
    if a.point:            # le premier corps rencontré devant (x, hauteur), vu à `recul` mètres : la distance du corps à corps
        px, pz = (float(v) for v in a.point.split(","))
        hit = sc.ray_cast(dg, Vector((px, front - 5, pz)), Vector((0, 1, 0)))
        if not hit[0]:
            raise SystemExit("rien devant ce point")
        aim = hit[1]
        eye = aim + Vector((.35, -1.0, .25)).normalized() * (a.recul or 1.6)
    elif a.viser:
        aim = Vector([float(v) for v in a.viser.split(",")])
        eye = aim + Vector((.3, -(a.recul or 2.0), .15))
    elif a.recul:
        eye = aim + (eye - aim).normalized() * a.recul
    if a.cote:
        from mathutils import Matrix
        eye = aim + Matrix.Rotation(math.radians(a.cote), 3, "Z") @ (eye - aim)
    cam.location, cam.rotation_mode = eye, "QUATERNION"
    cam.rotation_quaternion = (aim - eye).to_track_quat("-Z", "Y")
    ev = place(a.lieu, cast)
    follow(cast, aim - eye, a.lieu, ids)
    images = []
    for name, on in (("avant", False), ("apres", True)):
        if a.seul and a.seul != name:
            continue
        for f in switches:
            f(on)
        images.append(shoot(a.sortie + "." + name, ev))
    out = np.clip(np.concatenate(images, 1), 0, 1)
    Image.fromarray((out * 255 + .5).astype(np.uint8)).save(a.sortie, quality=88)
    print(a.sortie, out.shape)


DEBUG = ""
if __name__ == "__main__":
    main()
