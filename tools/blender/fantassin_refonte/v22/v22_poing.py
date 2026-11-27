"""Fantassin v22 : PRISE DE L'ÉPÉE. Pose des doigts de la main droite (poing fermé autour de la poignée, pouce par-dessus),
axe de la poignée déduit des doigts repliés, puis (`appliquer`) cette pose devient la pose de REPOS des os des doigts :
les maillages skinnés (Fantassin21, Equipement20, POIDS20) reçoivent la forme déformée, poids de peau inchangés.
Courbure = rotation +X locale des os Mixamo (vérifié : +X amène le bout de l'index vers la paume, côté cuisse).
    import v22_poing as PO ; PO.poser() ; PO.axe() ; PO.pouce() ; PO.mesure() ; PO.appliquer()
"""
import bpy, math, numpy as np
from mathutils import Quaternion, Vector, Matrix
RIG = 'Fantassin_Rig18'
DOIGTS = ('Index', 'Middle', 'Ring', 'Pinky')
# angles (degrés) MCP / PIP / DIP : prise de force d'une poignée de ~3,3 cm (petit doigt plus fermé, index un peu moins)
COURBE = {'Index': (62, 88, 42), 'Middle': (68, 92, 44), 'Ring': (72, 95, 46), 'Pinky': (78, 98, 46)}
POUCE = {}
def rig(): return bpy.data.objects[RIG]
def pb(n): return rig().pose.bones['mixamorig:RightHand' + n]
def W(v): return rig().matrix_world @ v
def raz():
    for f in DOIGTS + ('Thumb',):
        for i in (1, 2, 3): pb('%s%d' % (f, i)).rotation_quaternion = (1, 0, 0, 0)
    bpy.context.view_layer.update()
def poser(courbe=None, pouce=None):
    courbe = courbe or COURBE; pouce = POUCE if pouce is None else pouce
    for f, a in courbe.items():
        for i, d in enumerate(a, 1): pb('%s%d' % (f, i)).rotation_quaternion = Quaternion((1, 0, 0), math.radians(d))
    for i, q in pouce.items(): pb('Thumb%d' % i).rotation_quaternion = q
    bpy.context.view_layer.update()
def joints(f):
    J = [W(pb('%s%d' % (f, i)).head) for i in (1, 2, 3, 4)] + [W(pb('%s4' % f).tail)]
    return np.array([tuple(v) for v in J])
def _cercle(P, n):
    """Cercle (moindres carrés, méthode de Kasa) des points P projetés sur le plan de normale n."""
    u = np.cross(n, [0, 0, 1.0]); u = u / np.linalg.norm(u) if np.linalg.norm(u) > 1e-6 else np.array([1.0, 0, 0]); v = np.cross(n, u)
    x = P @ u; y = P @ v; A = np.column_stack([x, y, np.ones_like(x)]); b = x * x + y * y
    c = np.linalg.lstsq(A, b, rcond=None)[0]; cx, cy = c[0] / 2, c[1] / 2; r = math.sqrt(c[2] + cx * cx + cy * cy)
    z = (P @ n).mean(); return cx * u + cy * v + z * n, r
def axe():
    """Axe de la poignée : direction = ligne des articulations MCP (petit doigt -> index), centre = cercles des doigts repliés."""
    d = joints('Index')[0] - joints('Pinky')[0]; d /= np.linalg.norm(d); C = []; R = []
    for f in DOIGTS:
        c, r = _cercle(joints(f)[:4], d); C.append(c); R.append(r)
    C = np.array(C); m = C.mean(0); u, s, vt = np.linalg.svd(C - m); d2 = vt[0] * np.sign(vt[0] @ d)
    return dict(centre=m, dir=d2, r_joints=R, centres=C)
def peau(seuil=0.3):
    """Sommets évalués de la peau sous influence des doigts (hors pouce) : distance à l'axe."""
    o = bpy.data.objects['Fantassin21']; dg = bpy.context.evaluated_depsgraph_get(); oe = o.evaluated_get(dg); me = oe.to_mesh()
    P = np.array([tuple(o.matrix_world @ v.co) for v in me.vertices]); oe.to_mesh_clear()
    gi = {g.index for g in o.vertex_groups if any(f in g.name for f in DOIGTS) and 'Right' in g.name}
    mask = np.zeros(len(o.data.vertices), bool)
    for v in o.data.vertices:
        if sum(g.weight for g in v.groups if g.group in gi) > seuil: mask[v.index] = True
    gt = {g.index for g in o.vertex_groups if 'RightHandThumb' in g.name}; mt = np.zeros(len(o.data.vertices), bool)
    for v in o.data.vertices:
        if sum(g.weight for g in v.groups if g.group in gt) > seuil: mt[v.index] = True
    return P, mask, mt
def distance_axe(P, A):
    Q = P - A['centre']; t = Q @ A['dir']; R = Q - np.outer(t, A['dir']); return np.linalg.norm(R, axis=1), t
def mesure():
    A = axe(); P, m, mt = peau(); dd, t = distance_axe(P[m], A); dt, tt = distance_axe(P[mt], A)
    return dict(centre=[round(x, 4) for x in A['centre']], dir=[round(x, 3) for x in A['dir']], r_joints=[round(x, 4) for x in A['r_joints']],
                peau_min=round(float(dd.min()), 4), peau_p5=round(float(np.percentile(dd, 5)), 4), t=(round(float(t.min()), 3), round(float(t.max()), 3)),
                pouce_min=round(float(dt.min()), 4), pouce_t=(round(float(tt.min()), 3), round(float(tt.max()), 3)))

def points_main(seuil=0.3):
    o = bpy.data.objects['Fantassin21']; P, m, mt = peau(seuil)
    gh = {g.index for g in o.vertex_groups if g.name == 'mixamorig:RightHand'}; mh = np.zeros(len(P), bool)
    for v in o.data.vertices:
        if sum(g.weight for g in v.groups if g.group in gh) > seuil: mh[v.index] = True
    return P, m, mh, mt
def cylindre(D=None, pas=0.0008, demi=0.022, couverture=19):
    """Plus grand cylindre vide dans le poing : axe de direction D (défaut : axe() ), maximisant la distance minimale aux sommets
    de la peau des doigts + paume dans la longueur de prise ; le centre doit être ENTOURÉ (secteurs angulaires occupés >= couverture/24)."""
    A = axe(); D = np.asarray(D if D is not None else A['dir'], 'f8'); D /= np.linalg.norm(D)
    P, m, mh, mt = points_main(); Q = P[m | mh]; t = (Q - A['centre']) @ D; Q = Q[(t > -0.035) & (t < 0.075)]
    u = np.cross(D, [0, 0, 1.0]); u /= np.linalg.norm(u); v = np.cross(D, u); x = (Q - A['centre']) @ u; y = (Q - A['centre']) @ v
    best = (-1, None)
    g = np.arange(-demi, demi + 1e-9, pas)
    for a in g:
        for b in g:
            dx = x - a; dy = y - b; d = np.hypot(dx, dy); dm = d.min()
            if dm <= best[0]: continue
            pr = d < dm + 0.02; ang = np.arctan2(dy[pr], dx[pr]); occ = len(np.unique(((ang + math.pi) / (2 * math.pi) * 24).astype(int) % 24))
            if occ >= couverture: best = (dm, (a, b))
    a, b = best[1]; c = A['centre'] + a * u + b * v
    return dict(centre=c, dir=D, r=float(best[0]))

# ---------------------------------------------------------------- prise par fermeture (chaque articulation se ferme jusqu'au contact)
EP_DOIGT = {'Index': 0.0085, 'Middle': 0.0088, 'Ring': 0.0084, 'Pinky': 0.0076}   # demi-épaisseur des phalanges (os au centre)
def _dseg(a, b, A):
    """Distance minimale du segment ab à la droite (centre, dir)."""
    best = 1e9
    for s in np.linspace(0, 1, 9):
        p = a + (b - a) * s; q = p - A['centre']; r = q - (q @ A['dir']) * A['dir']; best = min(best, np.linalg.norm(r))
    return best
def repere_paume():
    """Repère de la main AU REPOS (doigts tendus) : n = normale de la paume (côté cuisse), k = ligne des MCP (petit doigt -> index),
    h = direction de la main (poignet -> doigts). Niveau de la paume = sommets de la peau sous `RightHand` les plus avancés selon n."""
    raz(); I = joints('Index')[0]; Pk = joints('Pinky')[0]; H = np.array(tuple(W(pb('').head))); k = I - Pk; k /= np.linalg.norm(k)
    mid = (I + Pk) / 2; h = mid - H; h -= (h @ k) * k; h /= np.linalg.norm(h); n = np.cross(h, k); n *= np.sign(n[0]) if abs(n[0]) > 1e-6 else 1
    P, m, mh, mt = points_main(); Q = P[mh]; s = (Q - mid) @ n; t = (Q - mid) @ h
    zone = (t > -0.06) & (t < 0.0)
    return dict(mid=mid, H=H, k=k, h=h, n=n, paume=float(np.percentile(s[zone], 97)))
def axe_prise(r=0.0145, recul=0.016, incl=18.0, jeu=0.0012):
    """Axe de la poignée posé contre la paume : centre = milieu des MCP reculé de `recul` vers le poignet, à r + jeu au-dessus du
    niveau de la paume ; direction = ligne des MCP inclinée de `incl` degrés (côté petit doigt vers le talon de la main : prise de force)."""
    R = repere_paume(); a = math.radians(incl); d = R['k'] * math.cos(a) + R['h'] * math.sin(a); d /= np.linalg.norm(d)
    c = R['mid'] - R['h'] * recul + R['n'] * (R['paume'] + r + jeu); return dict(centre=c, dir=d, r=r, R=R)
def fermer(A, pas=1.5, maxi=(95, 110, 80)):
    """Ferme MCP puis PIP puis DIP de chaque doigt jusqu'au contact (segment à r + demi-épaisseur de l'axe)."""
    out = {}
    for f in DOIGTS:
        lim = A['r'] + EP_DOIGT[f]; ang = [0.0, 0.0, 0.0]
        for i in (0, 1, 2):
            while ang[i] < maxi[i]:
                ang[i] += pas; pb('%s%d' % (f, i + 1)).rotation_quaternion = Quaternion((1, 0, 0), math.radians(ang[i])); bpy.context.view_layer.update()
                J = joints(f); d = min(_dseg(J[j], J[j + 1], A) for j in range(i, 4))
                if d < lim: ang[i] -= pas; pb('%s%d' % (f, i + 1)).rotation_quaternion = Quaternion((1, 0, 0), math.radians(ang[i])); bpy.context.view_layer.update(); break
        out[f] = tuple(round(x, 1) for x in ang)
    return out

from mathutils import Euler
def _pose_pouce(e1, c2, c3):
    pb('Thumb1').rotation_quaternion = Euler([math.radians(x) for x in e1], 'XYZ').to_quaternion()
    pb('Thumb2').rotation_quaternion = Quaternion((1, 0, 0), math.radians(c2)); pb('Thumb3').rotation_quaternion = Quaternion((1, 0, 0), math.radians(c3))
    bpy.context.view_layer.update()
def cible_pouce(A, sortie=0.0175):
    J = joints('Index'); m = (J[1] + J[2]) / 2; q = m - A['centre']; r = q - (q @ A['dir']) * A['dir']; r /= np.linalg.norm(r)
    return m + r * sortie
def cout_pouce(A, T):
    J = joints('Thumb'); tip = J[3]; c = np.linalg.norm(tip - T)
    lim = A['r'] + 0.0095; pen = 0.0
    for j in (1, 2, 3):
        d = _dseg(J[j], J[j + 1], A); pen += max(0.0, lim - d) * 6
    Ji = joints('Index'); Jm = joints('Middle')
    for j in (1, 2, 3):
        for F in (Ji, Jm):
            for k in (1, 2):
                for s in np.linspace(0, 1, 5):
                    p = J[j] + (J[j + 1] - J[j]) * s; e = np.min([np.linalg.norm(p - (F[k] + (F[k + 1] - F[k]) * u)) for u in np.linspace(0, 1, 5)])
                    pen += max(0.0, 0.0165 - e) * 4
    return c + pen, c
def pouce(A, t_max=100):
    import time
    T = cible_pouce(A); t0 = time.time(); best = (1e9, None)
    for ex in range(-40, 61, 10):
        for ez in range(-70, 41, 10):
            for c in (0, 20, 40, 60):
                _pose_pouce((ex, 0, ez), c, c * 0.8); v, d = cout_pouce(A, T)
                if v < best[0]: best = (v, (ex, 0, ez, c))
        if time.time() - t0 > t_max: break
    ex, ey, ez, c = best[1]
    for it in range(3):
        st = (5, 2.5, 1.2)[it]
        for dx in (-st, 0, st):
            for dy in (-st, 0, st):
                for dz in (-st, 0, st):
                    for dc in (-st, 0, st):
                        _pose_pouce((ex + dx, ey + dy, ez + dz), c + dc, (c + dc) * 0.8); v, d = cout_pouce(A, T)
                        if v < best[0]: best = (v, (ex + dx, ey + dy, ez + dz, c + dc))
        ex, ey, ez, c = best[1]
    _pose_pouce((ex, ey, ez), c, c * 0.8); POUCE.clear(); POUCE.update({i: pb('Thumb%d' % i).rotation_quaternion.copy() for i in (1, 2, 3)})
    return dict(cout=round(best[0], 4), dist=round(cout_pouce(A, T)[1], 4), e1=(ex, ey, ez), c=c, s=round(time.time() - t0, 1))

# ---------------------------------------------------------------- pose figée -> pose de repos des doigts
import json, os
FICHIER = os.path.join(os.path.dirname(__file__), 'v22_poing.json')
OS_DOIGTS = ['mixamorig:RightHand%s%d' % (f, i) for f in DOIGTS + ('Thumb',) for i in (1, 2, 3)]
def regler(r=0.0155, recul=0.026, incl=40.0, jeu=0.003):
    """Prise finale : axe contre la paume (rayon = rayon de la poignée de l'épée v22), doigts fermés au contact, pouce par-dessus ;
    enregistre l'axe (monde, repos v21) et les rotations dans v22_poing.json."""
    R = repere_paume(); raz(); A = axe_prise(r=r, recul=recul, incl=incl, jeu=jeu); f = fermer(A, pas=1.0); p = pouce(A, t_max=60)
    P, m, mh, mt = points_main(); d, t = distance_axe(P[m | mh], A); sel = (t > -0.06) & (t < 0.09) & (d < 0.04)
    dt, tt = distance_axe(P[mt], A); st = (tt > -0.06) & (tt < 0.09) & (dt < 0.04)
    rot = {b: list(rig().pose.bones[b].rotation_quaternion) for b in OS_DOIGTS}
    for b, q in rot.items(): rig().pose.bones[b].rotation_quaternion = q
    bpy.context.view_layer.update()
    out = dict(n_paume=list(map(float, R['n'])), h_main=list(map(float, R['h'])), r=r, recul=recul, incl=incl, jeu=jeu, centre=list(map(float, A['centre'])), dir=list(map(float, A['dir'])), doigts=f, pouce=p, rotations=rot,
               peau_min=float(d[sel].min()), peau_p5=float(np.percentile(d[sel], 5)), pouce_min=float(dt[st].min()),
               t_index=float(t[sel].max()), t_auriculaire=float(t[sel].min()))
    json.dump(out, open(FICHIER, 'w'), indent=1); return {k: v for k, v in out.items() if k != 'rotations'}
def appliquer():
    """Les maillages skinnés au rig dont des sommets dépendent des doigts reçoivent leur forme déformée (poids inchangés),
    puis la pose des doigts devient la pose de repos (pose.armature_apply sur les os des doigts seulement)."""
    rg = rig(); dg = bpy.context.evaluated_depsgraph_get(); out = {}
    for o in bpy.data.objects:
        if o.type != 'MESH' or not any(m.type == 'ARMATURE' and m.object == rg for m in o.modifiers): continue
        gi = {g.index for g in o.vertex_groups if g.name in OS_DOIGTS}
        if not gi or not any(g.group in gi and g.weight > 0 for v in o.data.vertices for g in v.groups): continue
        autres = [m for m in o.modifiers if m.type != 'ARMATURE' and m.show_viewport]
        for m in autres: m.show_viewport = False
        bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get(); oe = o.evaluated_get(dg); me = oe.to_mesh()
        co = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('co', co); oe.to_mesh_clear()
        for m in autres: m.show_viewport = True
        if len(co) // 3 != len(o.data.vertices): out[o.name] = 'IGNORE (nb sommets)'; continue
        old = np.empty(len(co), 'f4'); o.data.vertices.foreach_get('co', old); o.data.vertices.foreach_set('co', co); o.data.update()
        out[o.name] = round(float(np.abs(co - old).reshape(-1, 3).max()), 4)
    # pose -> repos à la main (pose.armature_apply refuse le contexte du MCP) : matrices des os édités = matrices de pose, parent avant enfant,
    # puis os terminaux « 4 » réalignés sur leur parent ; pose remise à zéro
    M = {b: rg.pose.bones[b].matrix.copy() for b in OS_DOIGTS}; vis = rg.hide_get(); rg.hide_set(False); rg.hide_viewport = False
    bpy.context.view_layer.objects.active = rg; bpy.ops.object.mode_set(mode='EDIT'); eb = rg.data.edit_bones
    for n in sorted(OS_DOIGTS, key=lambda n: (n[:-1], n[-1])): eb[n].matrix = M[n]
    for f in DOIGTS + ('Thumb',):
        b3 = eb['mixamorig:RightHand%s3' % f]; b4 = eb['mixamorig:RightHand%s4' % f]; l4 = b4.length
        b4.head = b3.tail.copy(); b4.tail = b4.head + (b3.tail - b3.head).normalized() * l4; b4.roll = b3.roll
    bpy.ops.object.mode_set(mode='OBJECT')
    for n in OS_DOIGTS: rg.pose.bones[n].rotation_quaternion = (1, 0, 0, 0)
    rg.hide_set(vis); bpy.context.view_layer.update()
    # contrôle : pose des doigts nulle, maillage évalué = maillage de base
    o = bpy.data.objects['Fantassin21']; dg = bpy.context.evaluated_depsgraph_get(); oe = o.evaluated_get(dg); me = oe.to_mesh()
    co = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('co', co); oe.to_mesh_clear(); base = np.empty(len(co), 'f4'); o.data.vertices.foreach_get('co', base)
    out['ecart_controle_mm'] = round(float(np.abs(co - base).max()) * 1000, 3)
    out['pose_residuelle'] = max(rg.pose.bones[b].rotation_quaternion.angle for b in OS_DOIGTS); return out

SOURCE = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v21\21_modele.blend"
SKINNES = ('Fantassin21', 'Fantassin20', 'POIDS20', 'Equipement20', 'Gilet20', 'Vetements20', 'Fantassin18', 'Equipement18', 'Gilet18', 'Gilet19', 'Vetements18')
def restaurer():
    """Remet les os des doigts et les maillages skinnés dans l'état de 21_modele.blend (avant toute prise v22)."""
    with bpy.data.libraries.load(SOURCE, link=False) as (src, dst):
        dst.objects = [n for n in src.objects if n in SKINNES + (RIG,)]
    out = {}; rg = rig()
    for o in dst.objects:
        if o is None: continue
        nom = o.name.rsplit('.', 1)[0]
        if o.type == 'MESH' and nom in SKINNES:
            cible = bpy.data.objects[nom]
            if len(cible.data.vertices) == len(o.data.vertices):
                co = np.empty(len(o.data.vertices) * 3, 'f4'); o.data.vertices.foreach_get('co', co); old = np.empty(len(co), 'f4')
                cible.data.vertices.foreach_get('co', old); cible.data.vertices.foreach_set('co', co); cible.data.update(); out[nom] = round(float(np.abs(co - old).max()), 4)
        if o.type == 'ARMATURE':
            ML = {b.name: b.matrix_local.copy() for b in o.data.bones if b.name in OS_DOIGTS or b.name.endswith('4') and 'RightHand' in b.name}
            L4 = {b.name: (b.head_local.copy(), b.tail_local.copy()) for b in o.data.bones if 'RightHand' in b.name}
            bpy.context.view_layer.objects.active = rg; rg.hide_set(False); bpy.ops.object.mode_set(mode='EDIT'); eb = rg.data.edit_bones
            for n, (h, t) in L4.items():
                if n == 'mixamorig:RightHand': continue
                roll_m = ML.get(n)
                eb[n].head = h; eb[n].tail = t
                if roll_m is not None: eb[n].matrix = roll_m
            bpy.ops.object.mode_set(mode='OBJECT'); out['os'] = len(L4)
    for o in dst.objects:
        if o is not None:
            d = o.data; bpy.data.objects.remove(o)
            if d is not None and d.users == 0:
                (bpy.data.meshes if isinstance(d, bpy.types.Mesh) else bpy.data.armatures).remove(d)
    return out

def attacher_epee(nom='Epee22', recul_px=2.0):
    """Place l'épée : origine locale (centre du poing sur l'axe) au centre de la prise, +Y (pointe) le long de l'axe, +Z (face avant)
    vers le dos de la main (opposé à la normale de la paume) ; parentée à l'os mixamorig:RightHand ; décalage local écrit dans le JSON."""
    import v22_epee as EP
    from mathutils import Matrix, Vector
    J = json.load(open(FICHIER)); D = np.array(J['dir']); n = np.array(J['n_paume']); C = np.array(J['centre'])
    Y = D / np.linalg.norm(D); Z = -(n - (n @ Y) * Y); Z /= np.linalg.norm(Z); X = np.cross(Y, Z)
    M = Matrix((list(X) + [0], list(Y) + [0], list(Z) + [0], [0, 0, 0, 1])).transposed(); M.translation = Vector(C - Y * (recul_px * EP.Es))
    o = bpy.data.objects[nom]; rg = rig(); o.parent = None; o.matrix_world = M
    o.parent = rg; o.parent_type = 'BONE'; o.parent_bone = 'mixamorig:RightHand'; o.matrix_world = M; bpy.context.view_layer.update()
    b = rg.pose.bones['mixamorig:RightHand']; loc = (rg.matrix_world @ b.matrix).inverted() @ o.matrix_world
    J['epee_local_os'] = dict(translation=[round(x, 5) for x in loc.translation], quaternion_wxyz=[round(x, 5) for x in loc.to_quaternion()],
                              euler_xyz_deg=[round(math.degrees(x), 2) for x in loc.to_euler()])
    J['epee_monde'] = dict(X_arete_A=list(map(float, X)), Y_pointe=list(map(float, Y)), Z_face=list(map(float, Z)), origine=list(map(float, M.translation)),
                           pointe=list(o.matrix_world @ Vector(EP.L([307], [-64], [0])[0])), pommeau=list(o.matrix_world @ Vector(EP.L([1866], [0], [0])[0])))
    json.dump(J, open(FICHIER, 'w'), indent=1); return J['epee_local_os'], J['epee_monde']['pointe']
