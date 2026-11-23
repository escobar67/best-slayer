"""Contrôle d'articulations d'un héros AVANT intégration : pose le GLB dans les vraies poses du jeu et en fait une planche.

    python3 controle_articulations.py <héros.glb> <poses.json> <héros> <planche.png> [--poses N] [--vues q34,dos,buste]
                                      [--clips Idle_Loop:2,Punch_Cross:1] [--geo] [--res 380]

`poses.json` vient de `tools/qa/dump_poses_heros.gd` (Godot sans rendu, quelques secondes) : poses globales des os à
5 instants de chaque clip joué par le jeu. Le script applique le même calcul que le moteur (mélange linéaire des os),
rend chaque pose (Cycles, bpy) et écrit à côté de la planche un fichier `.json` de mesures :
  - `etirement` : part des faces dont l'aire change de plus de 35 % autour de chaque articulation (pli, écrasement) ;
  - `rigide`    : étirement maximal des pièces dures (plaques d'armure), qui ne doivent pas se déformer ;
  - `influences`: nombre maximal d'os par sommet (4 au plus pour le jeu).
Ce sont des mesures, pas un verdict : la planche se regarde, à côté de la planche de référence du héros.
`--geo` rend sans texture (argile) : les plis et les trous se voient mieux."""
import bpy, json, math, os, sys
import numpy as np
from mathutils import Vector

argv = [a for a in sys.argv[1:] if not a.startswith("--")] if "--" not in sys.argv else sys.argv[sys.argv.index("--") + 1:]
opts = {a.split("=")[0]: (a.split("=")[1] if "=" in a else True) for a in sys.argv if a.startswith("--") and a != "--"}
argv = [a for a in argv if not a.startswith("--")]
GLB, POSES, HERO, OUT = argv[:4]
NPOSES = int(opts.get("--poses", 6)); VUES = str(opts.get("--vues", "q34,dos,buste")).split(","); RES = int(opts.get("--res", 380)); GEO = "--geo" in opts
C = np.array([[1, 0, 0, 0], [0, 0, -1, 0], [0, 1, 0, 0], [0, 0, 0, 1]], float)      # glTF / Godot (Y haut) -> Blender (Z haut)
ARTICULATIONS = {"epaule": ("LeftArm", "RightArm"), "coude": ("LeftForeArm", "RightForeArm"), "poignet": ("LeftHand", "RightHand"),
                 "hanche": ("LeftUpLeg", "RightUpLeg"), "genou": ("LeftLeg", "RightLeg"), "cou": ("Neck", "Head")}          # fin du nom de l'os


def nom_os(n): return n.replace(":", "_")          # Godot remplace « : » par « _ » dans les noms d'os (squelettes Mixamo)


def mat(flat):
    m = np.eye(4); b = np.array(flat[:9], float).reshape(3, 3).T; m[:3, :3] = b; m[:3, 3] = flat[9:12]; return m


def charger():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=GLB)
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
    for o in list(bpy.data.objects):
        if o.type == 'MESH' and o.parent is None and len(o.data.vertices) < 100: bpy.data.objects.remove(o)      # icosphère d'os de l'import
    arm.data.pose_position = 'REST'; bpy.context.view_layer.update()
    return arm


def pieces(arm, bones):
    """Sommets en repère d'armature, poids (n x os) et faces de chaque maillage."""
    out = []; inv = np.array(arm.matrix_world.inverted())
    for o in bpy.data.objects:
        if o.type != 'MESH': continue
        me = o.data; n = len(me.vertices); co = np.zeros(n * 3); me.vertices.foreach_get("co", co); co = co.reshape(n, 3)
        mw = inv @ np.array(o.matrix_world); V = co @ mw[:3, :3].T + mw[:3, 3]
        W = np.zeros((n, len(bones)), np.float32)
        if o.parent_type == 'BONE' and nom_os(o.parent_bone) in bones: W[:, bones.index(nom_os(o.parent_bone))] = 1.0
        else:
            gi = {g.index: bones.index(nom_os(g.name)) for g in o.vertex_groups if nom_os(g.name) in bones}
            for v in me.vertices:
                for g in v.groups:
                    if g.group in gi: W[v.index, gi[g.group]] = g.weight
        s = W.sum(1, keepdims=True); W = np.where(s > 1e-8, W / np.maximum(s, 1e-8), W)
        tri = [];
        me.calc_loop_triangles()
        T = np.zeros(len(me.loop_triangles) * 3, int); me.loop_triangles.foreach_get("vertices", T); T = T.reshape(-1, 3)
        mi = np.zeros(len(me.loop_triangles), int); me.loop_triangles.foreach_get("material_index", mi)
        names = [m.name if m else "" for m in me.materials] or [""]
        out.append(dict(o=o, V=V, W=W, T=T, mat=[names[i] for i in mi], to_local=np.linalg.inv(mw), monde=o.matrix_world.copy()))
    return out


def poser(p, M):
    """Mélange linéaire : sommet = somme des poids x (matrice de l'os x sommet)."""
    V = p["V"]; W = p["W"]; out = np.zeros_like(V)
    for b in np.where(W.max(0) > 0)[0]:
        out += W[:, b:b + 1] * (V @ M[b][:3, :3].T + M[b][:3, 3])
    return out


def aires(V, T):
    return 0.5 * np.linalg.norm(np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]), axis=1)


def main():
    data = json.load(open(POSES))[HERO]; bones = data["bones"]
    rest = [mat(f) for f in data["rest"]]; rinv = [np.linalg.inv(m) for m in rest]
    # pose de liaison du GLB (matrices de liaison inverses) : elle peut différer du repos du squelette (relier_pose.py)
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from articuler_heros import Glb
    g = Glb(GLB); sk = g.js["skins"][0]; noms = [nom_os(g.js["nodes"][j]["name"]) for j in sk["joints"]]
    ibm = g.lire(sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
    binv = [ibm[noms.index(b)] if b in noms else rinv[i] for i, b in enumerate(bones)]
    arm = charger(); P = pieces(arm, bones)
    # le repère de l'armature Blender doit être celui du squelette Godot, à la conversion d'axes près
    ab = {nom_os(b.name): b for b in arm.data.bones}
    ecart = max(np.linalg.norm(np.array(ab[b].head_local) - (C @ np.linalg.inv(binv[i]))[:3, 3]) for i, b in enumerate(bones) if b in ab)
    print("écart de repère squelette Godot / Blender : %.4f m" % ecart)
    assert ecart < 0.02, "les os du GLB et du relevé de poses ne coïncident pas : relever les poses sur ce GLB"
    # --- choix des poses : repos du jeu, course, puis les poses qui plient le plus les bras
    cand = []
    for clip, frames in data["clips"].items():
        for k, fr in enumerate(frames):
            G = [mat(f) for f in fr]; ang = 0.0
            for i, b in enumerate(bones):
                if "Arm" in b:
                    R = (G[i] @ rinv[i])[:3, :3]; ang = max(ang, math.degrees(math.acos(max(-1.0, min(1.0, (np.trace(R) - 1) / 2)))))
            cand.append((clip, k, ang, G))
    cand.append(("repos", 0, 0.0, [m.copy() for m in rest]))          # repos du squelette (bras en croix), pour comparer
    # « planche » : la pose bras baissés des planches de référence (bras à 42° sous l'horizontale), pour comparer les silhouettes
    Gp = [m.copy() for m in rest]; par = data["parents"]
    for cote, sg in (("Left", 1.0), ("Right", -1.0)):
        i0 = next((i for i, b in enumerate(bones) if b.endswith(cote + "Arm")), None)
        if i0 is None: continue
        a_ = math.radians(-42.0 * sg); Rz = np.eye(4); Rz[:2, :2] = [[math.cos(a_), -math.sin(a_)], [math.sin(a_), math.cos(a_)]]
        piv = np.eye(4); piv[:3, 3] = rest[i0][:3, 3]; X = piv @ Rz @ np.linalg.inv(piv); fils = {i0}
        for i in range(len(bones)):
            if par[i] in fils: fils.add(i)
        for i in fils: Gp[i] = X @ rest[i]
    cand.append(("planche", 0, 42.0, Gp))
    if "--clips" in opts:
        want = [(c.split(":")[0], int(c.split(":")[1])) for c in str(opts["--clips"]).split(",")]
        sel = [next(c for c in cand if (c[0], c[1]) == w) for w in want]
    else:
        clips = list(data["clips"]); sel = []          # repos puis déplacement du jeu, reconnus à leur nom
        for mots in (("idle",), ("walk", "sprint", "run", "float")):
            nom = next((c for c in clips if any(m in c.lower() for m in mots) and "crouch" not in c.lower()), None)
            if nom: sel.append(next(c for c in cand if c[0] == nom and c[1] == 1))
        for c in sorted(cand, key=lambda c: -c[2]):
            if len(sel) >= NPOSES: break
            if all(c[0] != s[0] for s in sel): sel.append(c)
    # --- mesures
    mes = {"hero": HERO, "glb": os.path.basename(GLB), "poses": [], "influences": int(max((p["W"] > 1e-4).sum(1).max() for p in P))}
    jb = {k: [i for i, b in enumerate(bones) if any(b == x or b.endswith("_" + x) for x in v)] for k, v in ARTICULATIONS.items()}
    posed_all = []
    for clip, k, ang, G in sel:
        M = [C @ G[i] @ binv[i] @ np.linalg.inv(C) for i in range(len(bones))]
        row = {"clip": clip, "instant": k, "rotation_bras_deg": round(ang, 1), "etirement": {}, "rigide": 0.0}; posed = []
        bad = {a: [0, 0] for a in jb}; rig = 0.0
        for p in P:
            Vp = poser(p, M); posed.append(Vp); T = p["T"]
            if not len(T): continue
            a0 = aires(p["V"], T); a1 = aires(Vp, T); r = a1 / np.maximum(a0, 1e-12)
            Wt = p["W"][T].mean(1)                                   # poids moyen de la face par os
            for a, idx in jb.items():
                for b in idx:
                    par = data["parents"][b]
                    if par < 0: continue
                    near = (Wt[:, b] > 0.1) & (Wt[:, b] < 0.9) & (Wt[:, par] > 0.05)      # faces à cheval sur l'articulation
                    bad[a][0] += int(((r[near] < 0.65) | (r[near] > 1.35)).sum()); bad[a][1] += int(near.sum())
            dur = np.array([("plaque" in m.lower() or "armure" in m.lower()) for m in p["mat"]])
            if dur.any():
                e0 = np.linalg.norm(p["V"][T[dur][:, 0]] - p["V"][T[dur][:, 1]], axis=1); e1 = np.linalg.norm(Vp[T[dur][:, 0]] - Vp[T[dur][:, 1]], axis=1)
                ok = e0 > 1e-5                                    # les arêtes nulles (plaques allégées) ne mesurent rien
                if ok.any(): rig = max(rig, float(np.percentile(np.abs(e1[ok] / e0[ok] - 1), 99)))
        row["etirement"] = {a: (round(100.0 * v[0] / v[1], 1) if v[1] else None) for a, v in bad.items()}; row["rigide"] = round(rig, 3)
        mes["poses"].append(row); posed_all.append(posed)
        print("%-18s t%d  bras %5.1f°  étirement %s  rigide %.3f" % (clip, k, ang, row["etirement"], rig))
    json.dump(mes, open(os.path.splitext(OUT)[0] + ".json", "w"), indent=1, ensure_ascii=False)
    if "--mesures" in opts: return
    rendre(arm, P, sel, posed_all, bones)


def rendre(arm, P, sel, posed_all, BONES):
    from PIL import Image, ImageDraw
    sc = bpy.context.scene
    for p in P:
        o = p["o"]
        for m in list(o.modifiers): o.modifiers.remove(m)
        if GEO:
            clay = bpy.data.materials.get("argile") or bpy.data.materials.new("argile"); clay.use_nodes = True
            bs = next(n for n in clay.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); bs.inputs["Base Color"].default_value = (0.62, 0.6, 0.58, 1); bs.inputs["Roughness"].default_value = 0.75
            o.data.materials.clear(); o.data.materials.append(clay)
    w = bpy.data.worlds.new("W"); sc.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.16, 0.165, 0.18, 1); w.node_tree.nodes["Background"].inputs[1].default_value = float(opts.get("--fond", 0.7))
    def light(name, energy, loc, rot, size, col):
        l = bpy.data.lights.new(name, 'AREA'); l.energy = energy; l.color = col; l.size = size
        o = bpy.data.objects.new(name, l); sc.collection.objects.link(o); o.location = loc; o.rotation_euler = rot
    light("Cle", 900, (2.2, -3.0, 3.2), (math.radians(55), 0, math.radians(35)), 2.5, (1.0, 0.95, 0.88))
    light("Debouche", 350, (-3.0, -2.2, 1.6), (math.radians(70), 0, math.radians(-55)), 3.0, (0.85, 0.9, 1.0))
    light("Contre", 700, (0.5, 3.2, 2.8), (math.radians(-55), 0, math.radians(175)), 2.0, (0.8, 0.9, 1.0))
    sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = int(opts.get("--samples", 10)); sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 3; sc.cycles.transparent_max_bounces = 6
    sc.view_settings.view_transform = 'Standard'; sc.view_settings.exposure = -1.0
    sc.render.resolution_x = RES; sc.render.resolution_y = int(RES * 1.3)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); sc.collection.objects.link(cam); sc.camera = cam
    aw = np.array(arm.matrix_world)
    tiles = []
    for (clip, k, ang, G), posed in zip(sel, posed_all):
        allv = []
        for p, Vp in zip(P, posed):
            loc = Vp @ p["to_local"][:3, :3].T + p["to_local"][:3, 3]
            o = p["o"]
            if o.parent_type != 'OBJECT':      # pièce attachée à un os (cornes de Sévère) : la détacher la déplaçait hors champ, elle manquait sur les planches
                o.parent_type = 'OBJECT'; o.matrix_world = p["monde"]
            o.data.vertices.foreach_set("co", loc.ravel()); o.data.update()
            allv.append(Vp @ aw[:3, :3].T + aw[:3, 3])
        allv = np.concatenate(allv); lo, hi = np.percentile(allv, 0.5, axis=0), np.percentile(allv, 99.5, axis=0); ctr = (lo + hi) / 2; h = hi[2] - lo[2]
        row = []
        for vue in VUES:
            if vue.startswith("buste"):
                tgt = Vector((ctr[0], ctr[1], lo[2] + h * 0.78)); dist = 2.3; az = {"buste": 25, "bustedos": 155, "busteface": 0, "busteprofil": 90}[vue]
            elif vue.startswith("main"):      # gros plan sur un avant-bras et sa main : mainG, mainD (jonction du poignet, torsion)
                ib_ = BONES.index(("Left" if vue.endswith("G") else "Right") + "Hand")
                pts_ = np.concatenate([Vp[p["W"][:, ib_] > 0.9] for p, Vp in zip(P, posed)])
                tgt = Vector(pts_.mean(0) @ aw[:3, :3].T + aw[:3, 3]); dist = 1.25; az = 15 if vue.endswith("G") else -15
            elif vue == "dos": tgt = Vector(ctr); dist = 5.4; az = 155
            elif vue == "arriere": tgt = Vector(ctr); dist = 5.4; az = 180
            elif vue == "face": tgt = Vector(ctr); dist = 5.4; az = 0
            elif vue == "profil": tgt = Vector(ctr); dist = 5.4; az = 90
            else: tgt = Vector(ctr); dist = 5.4; az = 30
            cam.data.lens = 70; a = math.radians(az)
            cam.location = tgt + Vector((math.sin(a) * dist, -math.cos(a) * dist, 0.35 if not vue.startswith("buste") else 0.25))
            cam.rotation_euler = (tgt - cam.location).to_track_quat('-Z', 'Y').to_euler()
            path = "%s_%s_%d_%s.png" % (os.path.splitext(OUT)[0], clip.replace("/", "-"), k, vue); sc.render.filepath = path
            bpy.ops.render.render(write_still=True); row.append(path)
        tiles.append(((clip, k, ang), row))
    W_, H_ = RES, int(RES * 1.3); sheet = Image.new("RGB", (W_ * len(tiles), H_ * len(VUES) + 26), (24, 24, 28)); d = ImageDraw.Draw(sheet)
    for i, ((clip, k, ang), row) in enumerate(tiles):
        d.text((i * W_ + 6, 6), "%s  t%d  (bras %d°)" % (clip, k, ang), fill=(235, 235, 235))
        for j, path in enumerate(row):
            sheet.paste(Image.open(path).convert("RGB"), (i * W_, 26 + j * H_)); os.remove(path)
    sheet.save(OUT); print("planche :", OUT)


main()
