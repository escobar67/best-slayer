"""Chute physique des boss (2026-12-12, retour de Juan David : « il ne touche pas le sol [...] je veux qu'il s'écrase
comme un torchon par terre [...] une statue qui tombe au lieu d'avoir une vraie physique »).

Le clip `death` d'anime_boss_tripo.py n'est plus une suite de poses interpolées : la partie jouée (sursaut, cri,
genoux qui cèdent) va jusqu'à l'instant `release`, puis une vraie simulation de corps rigides (Bullet, le moteur
physique de Blender) prend la main et la chute est cuite image par image dans le clip :
- chaque groupe d'os (`groups`) devient un corps rigide dont la forme est l'enveloppe convexe des sommets du maillage
  qu'il porte (poids de peau dominants), dans la pose de `release` : le contact se fait avec la vraie surface du
  modèle, donc le corps touche le sol (ni lévitation, ni enfoncement) ;
- masse de chaque corps = sa part des sommets du maillage x `mass` (un ventre lourd, des pattes légères) ;
- articulations souples entre un groupe et son parent (ressort angulaire faible, butées `limit_deg`, torsion
  `twist_deg`) : le corps se relâche, les membres ballottent et se couchent au sol ;
- vitesse héritée du jeu : les corps suivent l'animation (cinématiques) jusqu'à `release`, puis tombent avec leur
  élan ; `push` (m/s, repère du boss) ajoute une poussée au lâcher (bascule en arrière du Recycleur) ;
- sol plan (z = 0) avec frottement et rebond (`friction`, `bounce`) : rebond court et glissement réaliste.
Les corps ne se heurtent qu'au sol (pas entre eux) : simulation stable, aucune explosion de membres imbriqués.
La simulation est déterministe (pas de hasard) : la même cuisson donne le même clip.

`simulate()` renvoie les chocs mesurés (instant et vitesse d'impact du corps principal et des membres) : la cuisson
les écrit dans un rapport JSON, recopié dans bosses.json > <boss> > model > death_impacts (son et poussière calés
sur le contact réel).
"""
import math
import os

import bmesh
import bpy
import mathutils

V = mathutils.Vector
M = mathutils.Matrix

# Valeurs par défaut d'une chute (unités du modèle Blender, avant `scale` de bosses.json)
DEFAULTS = {
    "release": 0.4,         # part du clip où la physique prend la main
    "gravity": 9.0,         # m/s² (repère du modèle ; en jeu x scale)
    "mass": 1000.0,         # kg pour tout le corps, réparti selon les sommets
    "friction": 0.8,
    "bounce": 0.15,
    "stiffness": 30.0,      # ressort angulaire des articulations (relatif à la masse du membre)
    "damping": 0.6,
    "limit_deg": 45.0,
    "twist_deg": 15.0,
    "lin_damp": 0.04,
    "ang_damp": 0.25,
    "push": (0.0, 0.0, 0.0),
    "spin": (0.0, 0.0, 0.0),   # rad/s ajoutés au corps principal au lâcher (bascule)
    "max_verts": 4000,
    "impact_speed": 1.2,    # m/s : vitesse verticale minimale d'un choc rapporté
    "substeps": 240,
    "iterations": 40,
    "joint_limits": {},
    "min_bone": 0.12,
    "hull_bias": {},        # os -> facteur de distance (< 1 : l'os prend plus de sommets, ex. ventre contre cuisses)
    "no_hull": [],          # os dont les sommets n'entrent dans aucune enveloppe (pièces arrachées, chaîne)       # m : os plus courts ignorés pour répartir les sommets     # groupe -> limite propre (degrés)
}


def _dominant_bone(mesh_obj, arm):
    """Os de peau dominant de chaque sommet (nom), ou None."""
    names = {i: g.name for i, g in enumerate(mesh_obj.vertex_groups)}
    bones = set(b.name for b in arm.data.bones)
    out = []
    for v in mesh_obj.data.vertices:
        best, w = None, 0.0
        for g in v.groups:
            n = names.get(g.group)
            if n in bones and g.weight > w:
                best, w = n, g.weight
        out.append(best)
    return out


def _group_of(arm, groups):
    """Os -> rang de groupe : un os non listé suit son plus proche ancêtre listé (-1 : aucun, il ne bouge pas)."""
    listed = {}
    for i, g in enumerate(groups):
        for b in g["bones"]:
            listed[b] = i
    out = {}
    for b in arm.data.bones:
        p = b
        while p is not None and p.name not in listed:
            p = p.parent
        out[b.name] = listed[p.name] if p is not None else -1
    return out


def _parent_group(arm, groups, bone_group):
    """Groupe parent de chaque groupe (celui du parent de son os le plus haut), -1 pour le corps principal."""
    out = []
    for i, g in enumerate(groups):
        top = arm.data.bones[g["bones"][0]]
        p = top.parent
        while p is not None and bone_group.get(p.name, -1) in (-1, i):
            p = p.parent
        out.append(bone_group[p.name] if p is not None else -1)
    return out


def _seg_dist(p, a, b):
    ab = b - a
    t = 0.0 if ab.length_squared < 1e-9 else max(0.0, min(1.0, (p - a).dot(ab) / ab.length_squared))
    return (p - (a + ab * t)).length


def _hull_object(name, points, coll):
    c = sum(points, V()) / len(points)
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    for p in points:
        bm.verts.new(p - c)
    bmesh.ops.convex_hull(bm, input=bm.verts)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    coll.objects.link(ob)
    ob.location = c
    return ob


def simulate(arm, cfg_in, start, end, fps):
    """Simule la chute de l'image `start` (pose de lâcher, déjà clée) à `end` et clé chaque os à chaque image.
    Renvoie la liste des chocs [{t, speed, group}] (t en s depuis le début du clip, image 1 = 0)."""
    cfg = dict(DEFAULTS)
    cfg.update(cfg_in)
    if os.environ.get("BS_PHYS_OVERRIDE"):   # mise au point : réglages essayés sans toucher au script
        import json
        cfg.update(json.loads(os.environ["BS_PHYS_OVERRIDE"]))
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="OBJECT")
    groups = cfg["groups"]
    scene = bpy.context.scene
    lead = 3   # images cinématiques avant le lâcher : la vitesse du geste passe dans la chute
    target = cfg.get("_target")   # pose visée (os -> matrice monde), calculée par anime_boss_tripo.py
    first = max(3 if target else 1, start - lead)
    cache0 = first - 2 if target else first
    meshes = [o for o in bpy.data.objects if o.type == "MESH" and any(m.type == "ARMATURE" for m in o.modifiers)]
    bone_group = _group_of(arm, groups)
    parent_g = _parent_group(arm, groups, bone_group)

    # Matrices des os (monde) à chaque image cinématique, et points du maillage de chaque groupe à `start`
    bone_world = {}
    for f in range(first, start + 1):
        scene.frame_set(f)
        bone_world[f] = {pb.name: arm.matrix_world @ pb.matrix for pb in arm.pose.bones}
    scene.frame_set(start)
    dg = bpy.context.evaluated_depsgraph_get()
    # Points de chaque groupe : chaque sommet va à l'os simulé le plus proche (géométrie), pas à son poids de peau
    # dominant : les poids automatiques de Tripo « fuient » (orteils comptés dans le bassin) et l'enveloppe du ventre
    # touchait alors le sol, le corps restait porté. Les os très courts (bouts, contrôles) ne prennent aucun sommet.
    segs = []
    for pb in arm.pose.bones:
        if bone_group.get(pb.name, -1) < 0 or pb.length < float(cfg["min_bone"]):
            continue
        m = arm.matrix_world @ pb.matrix
        # Os `no_hull` : ses sommets sont écartés (et ne gonflent pas l'enveloppe d'un voisin)
        gi = -1 if pb.name in cfg["no_hull"] else bone_group[pb.name]
        segs.append((gi, m.translation.copy(), (m @ V((0.0, pb.length, 0.0))).copy(),
                     float(cfg["hull_bias"].get(pb.name, 1.0))))
    pts = [[] for _ in groups]
    for mo in meshes:
        ev = mo.evaluated_get(dg)
        me = ev.to_mesh()
        mw = ev.matrix_world
        for v in me.vertices:
            q = mw @ v.co
            best, bd = -1, 1e9
            for gi, a0, b0, bias in segs:
                d = _seg_dist(q, a0, b0) * bias
                if d < bd:
                    best, bd = gi, d
            if best >= 0:
                pts[best].append(q)
        ev.to_mesh_clear()
    total = sum(len(p) for p in pts) or 1

    coll = bpy.data.collections.new("_mort_physique")
    scene.collection.children.link(coll)
    if scene.rigidbody_world is None:
        bpy.ops.rigidbody.world_add()
    rbw = scene.rigidbody_world
    rbw.substeps_per_frame = max(1, int(cfg["substeps"] / fps))
    rbw.solver_iterations = int(cfg["iterations"])
    rbw.point_cache.frame_start = cache0
    rbw.point_cache.frame_end = end
    rbw.enabled = True
    scene.gravity = (0.0, 0.0, -float(cfg["gravity"]))

    bodies = []
    for i, g in enumerate(groups):
        p = pts[i]
        if len(p) < 4:   # groupe sans peau (os de contrôle) : un petit cube autour de sa tête
            h = bone_world[start][g["bones"][0]].translation
            p = [h + V((x, y, z)) * 0.05 for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]
        step = max(1, len(p) // int(cfg["max_verts"]))
        ob = _hull_object("_rb_" + g["name"], p[::step], coll)
        bpy.context.view_layer.objects.active = ob
        ob.select_set(True)
        bpy.ops.rigidbody.object_add()
        rb = ob.rigid_body
        rb.type = "ACTIVE"
        rb.collision_shape = "CONVEX_HULL"
        rb.collision_margin = 0.0
        rb.use_margin = True
        rb.mass = max(1.0, float(cfg["mass"]) * len(pts[i]) / total * float(g.get("mass_mult", 1.0)))
        rb.friction = float(g.get("friction", cfg["friction"])) * float(cfg.get("friction_mult", 1.0))
        rb.restitution = float(g.get("bounce", cfg["bounce"]))
        rb.linear_damping = float(cfg["lin_damp"])
        rb.angular_damping = float(g.get("ang_damp", cfg["ang_damp"]))
        cc = [False] * 20
        cc[i % 19] = True   # un calque par corps : ils ne touchent que le sol (calque 19 + tous)
        rb.collision_collections = cc
        if os.environ.get("BS_PHYS_DEBUG"):
            zs = [q.z for q in p]
            xs = [q.x for q in p]
            ys = [q.y for q in p]
            print("BODY", g["name"], round(rb.mass), len(p), "z %.2f..%.2f x %.2f..%.2f y %.2f..%.2f"
                  % (min(zs), max(zs), min(xs), max(xs), min(ys), max(ys)))
        ob.select_set(False)
        # Cinématique jusqu'au lâcher : suit l'os du haut du groupe
        top = g["bones"][0]
        rest_top = bone_world[start][top]
        off = rest_top.inverted() @ ob.matrix_world
        if target:
            # Physique dirigée : à la première image du cache, les corps sont posés dans la pose visée ; Blender y
            # construit les articulations, dont le ressort ramène donc vers cette pose (et les butées l'entourent).
            # Ils sont ensuite replacés (cinématiques) dans la pose jouée, puis lâchés
            ob.matrix_world = target[top] @ off
            for f in (cache0, cache0 + 1):
                ob.keyframe_insert("location", frame=f)
                ob.keyframe_insert("rotation_euler", frame=f)
                rb.kinematic = True
                ob.keyframe_insert("rigid_body.kinematic", frame=f)
        for f in range(first, start + 1):
            ob.matrix_world = bone_world[f][top] @ off
            ob.keyframe_insert("location", frame=f)
            ob.keyframe_insert("rotation_euler", frame=f)
            rb.kinematic = True
            ob.keyframe_insert("rigid_body.kinematic", frame=f)
        rb.kinematic = False
        ob.keyframe_insert("rigid_body.kinematic", frame=start + 1)
        bodies.append({"ob": ob, "top": top, "xf0": ob.matrix_world.copy()})

    # Poussée au lâcher (bascule) : les images cinématiques qui précèdent sont décalées pour donner l'élan voulu
    push = V(cfg["push"])
    spin = V(cfg["spin"])
    if push.length > 0 or spin.length > 0:
        piv = bodies[0]["xf0"].translation
        for b in bodies:
            ob = b["ob"]
            for k in range(1, lead + 1):
                f = start - k
                if f < first:
                    continue
                dt = k / fps
                rot = M.Rotation(-spin.length * dt, 4, spin.normalized()) if spin.length > 0 else M()
                xf = M.Translation(-push * dt) @ M.Translation(piv) @ rot @ M.Translation(-piv) @ b["xf0"]
                ob.matrix_world = xf
                ob.keyframe_insert("location", frame=f)
                ob.keyframe_insert("rotation_euler", frame=f)

    # Sol : boîte de 200 m dont le dessus est à z = 0
    gm = bpy.data.meshes.new("_sol")
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = V((v.co.x * 200.0, v.co.y * 200.0, v.co.z * 2.0))
    bm.to_mesh(gm)
    bm.free()
    ground = bpy.data.objects.new("_sol", gm)
    ground.location = (0.0, 0.0, -1.0)   # la forme BOX est centrée sur l'origine
    coll.objects.link(ground)
    bpy.context.view_layer.objects.active = ground
    ground.select_set(True)
    bpy.ops.rigidbody.object_add()
    ground.rigid_body.type = "PASSIVE"
    ground.rigid_body.collision_shape = "BOX"
    ground.rigid_body.collision_margin = 0.0
    ground.rigid_body.use_margin = True
    ground.rigid_body.friction = float(cfg["friction"])
    ground.rigid_body.restitution = float(cfg["bounce"])
    ground.rigid_body.collision_collections = [True] * 20
    ground.select_set(False)

    # Articulations souples
    for i, g in enumerate(groups):
        pg = parent_g[i]
        if pg < 0 or os.environ.get("BS_PHYS_NOJOINT"):
            continue
        joint = (target or bone_world[start])[g["bones"][0]]
        emp = bpy.data.objects.new("_rbc_" + g["name"], None)
        coll.objects.link(emp)
        emp.matrix_world = M.Translation(joint.translation) @ joint.to_3x3().normalized().to_4x4()
        bpy.context.view_layer.objects.active = emp
        emp.select_set(True)
        bpy.ops.rigidbody.constraint_add()
        emp.select_set(False)
        c = emp.rigid_body_constraint
        c.type = "GENERIC_SPRING"
        c.spring_type = "SPRING2"
        c.object1 = bodies[pg]["ob"]
        c.object2 = bodies[i]["ob"]
        c.disable_collisions = True
        lim = math.radians(float(cfg["joint_limits"].get(g["name"], g.get("limit_deg", cfg["limit_deg"]))))
        tw = math.radians(float(g.get("twist_deg", cfg["twist_deg"])))
        for ax in "xyz":
            setattr(c, "use_limit_lin_" + ax, True)
            setattr(c, "limit_lin_%s_lower" % ax, 0.0)
            setattr(c, "limit_lin_%s_upper" % ax, 0.0)
            setattr(c, "use_limit_ang_" + ax, not os.environ.get("BS_PHYS_FREE"))
            a = tw if ax == "y" else lim   # y = axe de l'os : torsion
            setattr(c, "limit_ang_%s_lower" % ax, -a)
            setattr(c, "limit_ang_%s_upper" % ax, a)
            m = bodies[i]["ob"].rigid_body.mass
            k = float(g.get("stiffness", cfg["stiffness"])) * m
            setattr(c, "use_spring_ang_" + ax, k > 0.0)
            setattr(c, "spring_stiffness_ang_" + ax, k)
            setattr(c, "spring_damping_ang_" + ax, float(cfg["damping"]))

    # Articulations construites dans la pose visée : Blender les valide à la reconstruction du monde (image de début
    # du cache), AVANT d'évaluer l'animation des objets ; ils doivent donc déjà être dans la pose visée (image d'après,
    # même pose), puis les articulations sont invalidées pour être reconstruites là
    if target:
        scene.frame_set(cache0 + 1)
        for emp in [o for o in coll.objects if o.rigid_body_constraint]:
            emp.rigid_body_constraint.enabled = False
            emp.rigid_body_constraint.enabled = True
    # Simulation, image par image depuis le début du cache
    scene.frame_set(cache0)
    traj = {}
    for f in range(cache0, end + 1):
        scene.frame_set(f)
        dg = bpy.context.evaluated_depsgraph_get()
        traj[f] = [b["ob"].evaluated_get(dg).matrix_world.copy() for b in bodies]
        if os.environ.get("BS_PHYS_DEBUG"):
            print("PHYS", f, " ".join("%s:%.2f,%.2f,%.2f" % ((groups[i]["name"][:6],) + tuple(m.translation))
                                      for i, m in enumerate(traj[f][:4])))

    if os.environ.get("BS_PHYS_DEBUG"):
        for i, b in enumerate(bodies):
            mw = traj[end][i]
            zs = [(mw @ v.co).z for v in b["ob"].data.vertices]
            print("FIN", groups[i]["name"], "bas %.2f haut %.2f" % (min(zs), max(zs)))
    # Chocs : vitesse verticale d'un corps qui s'annule près du sol
    impacts = []
    thr = float(cfg["impact_speed"])
    for i, b in enumerate(bodies):
        for f in range(start + 1, end):
            vz0 = (traj[f][i].translation.z - traj[f - 1][i].translation.z) * fps
            vz1 = (traj[f + 1][i].translation.z - traj[f][i].translation.z) * fps
            if vz0 < -thr and vz1 > vz0 * 0.35:
                impacts.append({"t": round((f - 1) / fps, 3), "speed": round(-vz0, 2), "group": groups[i]["name"],
                                "mass": round(b["ob"].rigid_body.mass, 1)})

    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="POSE")
    # Os : chaque groupe suit son corps rigide (os non listés : comme leur ancêtre listé)
    arm_inv = arm.matrix_world.inverted()
    order = [b.name for b in arm.data.bones]   # parents avant enfants
    start_world = bone_world[start]
    for f in range(start + 1, end + 1):
        for name in order:
            g = bone_group.get(name, -1)
            if g < 0:
                continue
            delta = traj[f][g] @ bodies[g]["xf0"].inverted()
            pb = arm.pose.bones[name]
            pb.matrix = arm_inv @ delta @ start_world[name]
            bpy.context.view_layer.update()
        for pb in arm.pose.bones:
            pb.keyframe_insert("location", frame=f)
            pb.keyframe_insert("rotation_quaternion", frame=f)
            pb.keyframe_insert("scale", frame=f)

    # Nettoyage : la scène exportée ne garde que le modèle
    extra = [c for c in (rbw.collection, rbw.constraints) if c is not None]
    for ob in list(coll.objects):
        bpy.data.objects.remove(ob)
    bpy.ops.rigidbody.world_remove()
    bpy.context.view_layer.objects.active = arm
    for c in extra + [coll]:
        bpy.data.collections.remove(c)
    return impacts
