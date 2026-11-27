"""Fantassin v20 : CORRECTIFS du gilet et de l'épaulière v19 (direction validée par Juan David) — rien n'est reconstruit au hasard :
- `serrer()` : largeur aux aisselles et aux flancs ramenée sur la silhouette relevée de la planche (champ de déplacement en x, doux,
  limité à 0,84-1,34 m), puis tout point entré dans la peau ressort à 2,5 mm (le gilet épouse le corps athlétique au lieu de flotter).
  Même champ sur les haut-polys G19 et sur le bas-poly `Gilet19` (UV gardées : la cuisson reste valable).
- `col_coeur()` : col roulé ARRONDI EN CŒUR de la planche (ouverture en cœur : deux lobes ronds, pointe en V devant) : bande de 7 mm
  autour du cou relevé, bord supérieur roulé, piqûre, relief ; remplace G19_COL.
- `liseres()` : attribut `bord` = 1 sur le dessus des plaques à moins de 3,5 mm de leur contour (liseré clair de la planche).
- `fissures()` : craquelures MOINS UNIFORMES : zones sans craquelure (bruit basse fréquence), intensité variable, et 2 à 4 grandes
  fissures ramifiées par plaque, plus profondes (attribut `fis` et relief).
- Épaulière : `Dalle20.haut` (cratères IRRÉGULIERS : ellipses déformées par un bruit, bord relevé, profondeurs variées, grappes ;
  pierre variée : attribut `var` par zone et par dalle ; VEINES turquoise qui débordent des joints sur la pierre : attribut `lum`,
  sillon de 0,6 mm) ; `joints()` rubans plus larges (3,4 cm) et plus lumineux.
- Matières `M20_CUIR`, `M20_PIERRE` (lisent `bord`, `fis`, `var`, `lum`).
    import v20_correctifs as CO ; CO.matieres() ; CO.serrer() ; CO.col_coeur() ; CO.liseres() ; CO.fissures()
    CO.epauliere(nom) pour chaque dalle (un appel MCP par dalle) ; CO.joints()
"""
import bpy, bmesh, math, numpy as np
from mathutils import Vector, noise
from mathutils.kdtree import KDTree
from mathutils.bvhtree import BVHTree
import v20pc as K, v18_detail as DT, v18_forme as FO, v19_gilet as GI, v19_epauliere as EP, v19_matieres as MA

HP = 'V19_HP'
def ss(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

# ------------------------------------------------------------------ matières
def matieres():
    """M20_CUIR / M20_PIERRE : copies des M19 + liseré (`bord`), craquelures modulées, variation de pierre (`var`), veines (`lum`)."""
    out = []
    for src, dst in (('M19_CUIR', 'M20_CUIR'), ('M19_PIERRE', 'M20_PIERRE')):
        old = bpy.data.materials.get(dst)
        if old: bpy.data.materials.remove(old)
        m = bpy.data.materials[src].copy(); m.name = dst; nt = m.node_tree; L = nt.links
        b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'); src_col = b.inputs['Base Color'].links[0].from_socket
        at = nt.nodes.new('ShaderNodeAttribute'); at.attribute_name = 'bord'; at.location = (200, 500)
        mx = nt.nodes.new('ShaderNodeMix'); mx.data_type = 'RGBA'; mx.location = (500, 400)
        L.new(src_col, mx.inputs[6]); mx.inputs[7].default_value = (0.36, 0.38, 0.42, 1) if dst == 'M20_CUIR' else (0.52, 0.54, 0.57, 1)
        r = nt.nodes.new('ShaderNodeMapRange'); r.location = (350, 500); r.inputs[1].default_value = 0.15; r.inputs[2].default_value = 0.9
        r.inputs[4].default_value = 0.85; L.new(at.outputs['Fac'], r.inputs[0]); L.new(r.outputs[0], mx.inputs[0]); last = mx
        if dst == 'M20_PIERRE':
            av = nt.nodes.new('ShaderNodeAttribute'); av.attribute_name = 'var'; av.location = (500, 700)
            ramp = nt.nodes.new('ShaderNodeValToRGB'); ramp.location = (650, 700); cr = ramp.color_ramp
            cr.elements[0].position = 0.0; cr.elements[0].color = (0.55, 0.58, 0.66, 1); cr.elements[1].position = 1.0; cr.elements[1].color = (1.45, 1.40, 1.32, 1)
            e = cr.elements.new(0.5); e.color = (1.0, 1.0, 1.0, 1); L.new(av.outputs['Fac'], ramp.inputs[0])
            mu = nt.nodes.new('ShaderNodeMix'); mu.data_type = 'RGBA'; mu.blend_type = 'MULTIPLY'; mu.location = (850, 500); mu.inputs[0].default_value = 1.0
            L.new(last.outputs[2], mu.inputs[6]); L.new(ramp.outputs[0], mu.inputs[7]); last = mu
            al = nt.nodes.new('ShaderNodeAttribute'); al.attribute_name = 'lum'; al.location = (500, -900)
            rl = nt.nodes.new('ShaderNodeMapRange'); rl.location = (700, -900); rl.inputs[1].default_value = 0.08; rl.inputs[2].default_value = 0.7
            L.new(al.outputs['Fac'], rl.inputs[0])
            ce = nt.nodes.new('ShaderNodeMix'); ce.data_type = 'RGBA'; ce.location = (900, -900); ce.inputs[6].default_value = (0, 0, 0, 1)
            ce.inputs[7].default_value = (0.0, 0.85, 0.80, 1); L.new(rl.outputs[0], ce.inputs[0]); L.new(ce.outputs[2], b.inputs['Emission Color'])
            b.inputs['Emission Strength'].default_value = 9.0
            ca = nt.nodes.new('ShaderNodeMix'); ca.data_type = 'RGBA'; ca.location = (1000, 400); L.new(last.outputs[2], ca.inputs[6])
            ca.inputs[7].default_value = (0.05, 0.55, 0.55, 1); L.new(rl.outputs[0], ca.inputs[0]); last = ca
        L.new(last.outputs[2], b.inputs['Base Color']); out.append(m.name)
        if dst == 'M20_CUIR':                       # cuir bleu-noir mat de la planche (moins de reflet gris), liseré bleuté
            b.inputs['Specular IOR Level'].default_value = 0.22; rr = b.inputs['Roughness'].links[0].from_node
            rr.inputs[3].default_value = 0.78; rr.inputs[4].default_value = 0.5; mx.inputs[7].default_value = (0.30, 0.33, 0.40, 1)
    return out
def remplacer_mat(o, a, b):
    for i, s in enumerate(o.material_slots):
        if s.material and s.material.name == a: o.data.materials[i] = bpy.data.materials[b]

# ------------------------------------------------------------------ largeur aux aisselles
def _demi_largeur_sil():
    sil = np.array([K.gilet_xz(*p) for p in K.TRACE['gilet']['silhouette']]); n = len(sil)
    zs = np.arange(0.80, 1.52, 0.005); G = np.full(len(zs), np.nan); D = np.full(len(zs), np.nan)
    for k, z in enumerate(zs):
        xs = []
        for i in range(n):
            a, b = sil[i], sil[(i + 1) % n]
            if (a[1] - z) * (b[1] - z) <= 0 and a[1] != b[1]: t = (z - a[1]) / (b[1] - a[1]); xs.append(a[0] + t * (b[0] - a[0]))
        if xs: G[k], D[k] = max(xs), -min(xs)
    return zs, G, D
def serrer(objs=None, z0=0.84, z1=1.34, trans=0.025, marge=0.004, peau=0.0025):
    """x ramené doucement sous la demi-largeur relevée (+ marge) entre z0 et z1 ; sortie de peau à `peau`."""
    zs, G, D = _demi_largeur_sil(); b = FO.peau(2)
    objs = objs or [o.name for o in bpy.data.collections[HP].objects if o.name.startswith('G19_') and o.type == 'MESH'] + ['Gilet19']
    out = {}
    for n in objs:
        o = bpy.data.objects[n]; P = K.wco(o); z = P[:, 2]; x = P[:, 0]
        lim = np.where(x > 0, np.interp(z, zs, np.nan_to_num(G, nan=0.3)), np.interp(z, zs, np.nan_to_num(D, nan=0.3))) + marge
        w = ss(z0, z0 + 0.04, z) * (1 - ss(z1 - 0.05, z1, z)); ax = np.abs(x); a0 = lim - trans
        tgt = np.where(ax > a0, a0 + trans * np.tanh((ax - a0) / trans), ax); nx = np.sign(x) * (ax + (tgt - ax) * w)
        dx = nx - x; P2 = P.copy(); P2[:, 0] = nx; moved = np.abs(dx) > 1e-5; pouss = 0
        for i in np.where(moved)[0]:
            h0 = b.find_nearest(Vector(P[i])); c0 = max(peau, (Vector(P[i]) - h0[0]).dot(h0[1])) if h0[0] is not None else peau
            h = b.find_nearest(Vector(P2[i]))
            if h[0] is None: continue
            s = (Vector(P2[i]) - h[0]).dot(h[1])
            if s < c0 * 0.92: P2[i] = np.array(h[0] + h[1] * c0); pouss += 1     # garde l'épaisseur de couche d'origine (empilement)
        K.set_wco(o, P2); out[n] = dict(bouges=int(moved.sum()), max_mm=round(float(np.abs(dx).max()) * 1000, 1), peau=pouss)
    return out

# ------------------------------------------------------------------ col en cœur
_CORPS = {}
def corps_bvh():
    """BVH monde de CORPS18 (corps athlétique soudé à la tête : le cou est complet, contrairement à HBM18)."""
    if 'b' not in _CORPS:
        o = bpy.data.objects['CORPS18']; P = K.wco(o); _CORPS['b'] = BVHTree.FromPolygons([tuple(p) for p in P], [tuple(p.vertices) for p in o.data.polygons])
    return _CORPS['b']
def _rayons_cou(zs, angles, centre=(0.0, -0.005)):
    b = corps_bvh(); R = np.zeros((len(zs), len(angles)))
    for i, z in enumerate(zs):
        for j, a in enumerate(angles):
            d = Vector((math.sin(a), -math.cos(a), 0.0)); o = Vector((centre[0], centre[1], z)); h = b.ray_cast(o + d * 0.25, -d, 0.25)
            R[i, j] = 0.25 - h[3] if h[0] is not None else np.nan
    for i in range(len(zs)):
        r = R[i]; ok = ~np.isnan(r); R[i] = np.interp(np.arange(len(r)), np.where(ok)[0], r[ok], period=len(r))
    return R
def col_coeur(ep=0.0070, nseg=160, nh=26):
    """Col roulé en cœur. Angle a : 0 = devant (-y), croît vers la gauche du personnage (+x)."""
    angles = np.linspace(-math.pi, math.pi, nseg, endpoint=False); zb_f, zb_b = 1.452, 1.468
    z_bas = lambda a: zb_f + (zb_b - zb_f) * (1 - np.cos(a)) / 2
    def z_haut(a):
        aa = np.abs(np.angle(np.exp(1j * a))); w = math.radians(62)                 # demi-ouverture du V (vue de face)
        dos = 1.530; lobe = 1.524; pointe = 1.466
        t = np.clip(aa / w, 0, 1); front = pointe + (lobe - pointe) * (1 - (1 - t) ** 1.7) ** 0.75   # flancs du V bombés (lobes)
        return np.where(aa < w, front, lobe + (dos - lobe) * ss(w, math.pi, aa))
    zz = np.linspace(1.44, 1.535, 12); R = _rayons_cou(zz, angles)
    V = []; F = []
    for i in range(nh):
        t = i / (nh - 1)
        for j, a in enumerate(angles):
            z = z_bas(a) + (z_haut(a) - z_bas(a)) * t
            r = np.interp(z, zz, R[:, j]) + 0.012 + 0.006 * t ** 1.5 - 0.004 * (1 - t) ** 2        # décollé du cou, évasé en haut
            V.append((math.sin(a) * r, -0.005 - math.cos(a) * r, z))
    for i in range(nh - 1):
        for j in range(nseg):
            j2 = (j + 1) % nseg; F.append([i * nseg + j, i * nseg + j2, (i + 1) * nseg + j2, (i + 1) * nseg + j])
    K.remove('G20_COL_HP'); o = K.mesh_obj('G20_COL_HP', np.array(V), F, 'M20_CUIR', HP, smooth=True)
    m = o.modifiers.new('ep', 'SOLIDIFY'); m.thickness = ep; m.offset = 1.0; m.use_even_offset = True
    m2 = o.modifiers.new('sub', 'SUBSURF'); m2.levels = 1; K.appliquer_mods(o)
    DT.biseau(o, 0.0028, 3, 35); DT.remailler(o, 0.0008)
    # rebord roulé : bourrelet sur le bord supérieur (les 9 derniers mm), pli de flexion devant, piqûre gravée à 6 mm du bord
    P = K.wco(o); a = np.arctan2(P[:, 0], -(P[:, 1] + 0.005)); zt = z_haut(a); dtop = zt - P[:, 2]
    rad = np.column_stack([np.sin(a), -np.cos(a), np.zeros(len(a))])
    bour = 0.0022 * np.exp(-((dtop - 0.004) / 0.0035) ** 2); pli = 0.0012 * np.sin(a * 9) * ss(0.01, 0.04, dtop) * (np.abs(a) < 1.2)
    P += rad * (bour + pli)[:, None]; K.set_wco(o, P)
    lig = []
    for aa in np.linspace(-math.pi, math.pi, 900, endpoint=False):
        z = float(z_haut(np.array([aa]))[0]) - 0.0065; r = np.interp(z, zz, R[:, int((aa + math.pi) / (2 * math.pi) * nseg) % nseg]) + 0.012 + ep + 0.0045
        lig.append((math.sin(aa) * r, -0.005 - math.cos(aa) * r, z))
    kd = KDTree(len(lig))
    for i, p in enumerate(lig): kd.insert(p, i)
    kd.balance()
    DT.relief(o, lambda P_: np.column_stack([np.sin(np.arctan2(P_[:, 0], -(P_[:, 1] + 0.005))), -np.cos(np.arctan2(P_[:, 0], -(P_[:, 1] + 0.005))), np.zeros(len(P_))]),
              cellule=0.020, prof=0.0006, larg=0.0009, bombe=0.0001, cellule2=0.008, prof2=0.0003, eclats=0.0005, grain=0.00004, seed=41,
              sillons=kd, sillon_prof=0.0008, sillon_larg=0.0014)
    DT.reduire(o, 120000)
    # points de couture le long de la ligne gravée
    Pl = np.array(lig); Nl = Pl - np.array([0, -0.005, 0]); Nl[:, 2] = 0; Nl /= np.linalg.norm(Nl, axis=1)[:, None]
    pt = DT.semer('G20_COL_PIQ_HP', DT.point_couture(), DT.couture(np.vstack([Pl, Pl[:1]]), np.vstack([Nl, Nl[:1]]), 0.0045), 'M19_FIL', HP)
    for n in ('G19_COL_HP',):
        x = bpy.data.objects.get(n)
        if x: x.hide_render = True; x.hide_viewport = True
    # bas-poly du col
    Vb = []; Fb = []; nb = 48; ang = np.linspace(-math.pi, math.pi, nb, endpoint=False); Rb = _rayons_cou(zz, ang)
    for i, t in enumerate((0.0, 0.5, 1.0)):
        for j, a in enumerate(ang):
            z = z_bas(a) + (z_haut(a) - z_bas(a)) * t; r = np.interp(z, zz, Rb[:, j]) + 0.012 + ep * 0.6 + 0.006 * t ** 1.5 - 0.004 * (1 - t) ** 2
            Vb.append((math.sin(a) * r, -0.005 - math.cos(a) * r, z))
    for i in range(2):
        for j in range(nb): j2 = (j + 1) % nb; Fb.append([i * nb + j, i * nb + j2, (i + 1) * nb + j2, (i + 1) * nb + j])
    K.remove('G20_COL_BP'); ob = K.mesh_obj('G20_COL_BP', np.array(Vb), Fb, 'M20_CUIR', 'V19_BP', smooth=True)
    mb = ob.modifiers.new('ep', 'SOLIDIFY'); mb.thickness = -ep * 0.6; mb.offset = 0.0; K.appliquer_mods(ob)
    return dict(hp=K.tris(o), piq=len(pt.data.vertices) // 8 if pt else 0, bp=K.tris(ob))

# ------------------------------------------------------------------ liserés et craquelures
def _bord_kd(pc):
    """Contour du dessus de la plaque en 3D, rééchantillonné à 1 mm."""
    c = DT.reechantillonner(pc.c, 0.001); V = np.column_stack([c, np.full(len(c), pc.ep + pc.bombe * 0.2)])
    P3 = pc.p.plaquer(pc._h(V), 0.0); kd = KDTree(len(P3))
    for i, p in enumerate(P3): kd.insert(p, i)
    kd.balance(); return kd
def liseres(larg=0.0035):
    """Attribut `bord` (1 au contour, 0 à `larg`) sur les plaques ; bandoulières : bords longs ; col : bord supérieur."""
    out = {}
    for nom, pc in GI.ETAT['plaques'].items():
        o = bpy.data.objects.get(nom)
        if o is None: continue
        kd = _bord_kd(pc); P = K.wco(o); d = np.array([kd.find(Vector(p))[2] for p in P]); f = np.clip(1 - d / larg, 0, 1) ** 0.7
        _attr(o, 'bord', f); remplacer_mat(o, 'M19_CUIR', 'M20_CUIR'); out[nom] = round(float((f > 0.5).mean()), 3)
    for nom, sg in GI.ETAT.get('sangles', {}).items():
        o = bpy.data.objects.get(nom + '_HP') or bpy.data.objects.get(nom)
        if o is None: continue
        P = K.wco(o); kd = KDTree(len(sg.B.C) * 2 if hasattr(sg.B, 'C') else 1)
        try:
            s_ = np.arange(0, sg.B.L, 0.001); E = []
            for w in (-sg.larg / 2, sg.larg / 2): E += [sg.pose(x, w, sg.ep)[0] for x in s_]
            kd = KDTree(len(E))
            for i, p in enumerate(E): kd.insert(p, i)
            kd.balance(); d = np.array([kd.find(Vector(p))[2] for p in P]); f = np.clip(1 - d / larg, 0, 1) ** 0.7
        except Exception as e: f = np.zeros(len(P)); out[nom + '_err'] = str(e)[:80]
        _attr(o, 'bord', f); remplacer_mat(o, 'M19_CUIR', 'M20_CUIR'); out[nom] = round(float((f > 0.5).mean()), 3)
    for n in ('G19_BASE_HP', 'G19_PASSANT_HP'):
        o = bpy.data.objects.get(n)
        if o: _attr(o, 'bord', np.zeros(len(o.data.vertices))); remplacer_mat(o, 'M19_CUIR', 'M20_CUIR')
    o = bpy.data.objects.get('G20_COL_HP')
    if o:
        P = K.wco(o); a = np.arctan2(P[:, 0], -(P[:, 1] + 0.005)); top = np.array([P[:, 2].max()])
        kd = KDTree(len(P)); zmax = {}
        b = np.round((a + math.pi) / (2 * math.pi) * 400).astype(int) % 400
        for k in np.unique(b): zmax[k] = P[b == k, 2].max()
        dz = np.array([zmax[k] for k in b]) - P[:, 2]; f = np.clip(1 - dz / 0.004, 0, 1); _attr(o, 'bord', f)
    return out
def _attr(o, nom, f):
    ca = o.data.color_attributes.get(nom) or o.data.color_attributes.new(nom, 'FLOAT_COLOR', 'POINT')
    col = np.column_stack([f, f, f, np.ones(len(f))]).astype('f4'); ca.data.foreach_set('color', col.ravel())
def _lire(o, nom):
    ca = o.data.color_attributes.get(nom)
    if ca is None: return np.zeros(len(o.data.vertices))
    a = np.empty(len(o.data.vertices) * 4, 'f4'); ca.data.foreach_get('color', a); return a.reshape(-1, 4)[:, 0].astype('f8')
def _branche(rng, p0, d0, L, pas=0.002, courbe=0.35):
    pts = [np.array(p0)]; d = np.array(d0, 'f8'); d /= np.linalg.norm(d)
    for _ in range(int(L / pas)):
        d = d + rng.normal(0, courbe, 3) * 0.3; d /= np.linalg.norm(d); pts.append(pts[-1] + d * pas)
    return pts
def _eclair(rng, p0, d0, nn, L, pas=0.0028, ecart=0.62):
    """Trait en éclair : segments de 2,8 mm dont l'angle autour de la direction PRINCIPALE varie de ±35° (brisé, pas sinueux)."""
    pts = [np.array(p0, 'f8')]; d0 = np.asarray(d0, 'f8'); s_ = np.cross(nn, d0)
    for _ in range(int(L / pas)):
        a = rng.uniform(-ecart, ecart); d = d0 * math.cos(a) + s_ * math.sin(a); pts.append(pts[-1] + d * pas * rng.uniform(0.6, 1.4))
    return pts
def fissures(prof_grande=0.0011, seed=7):
    """Craquelures moins uniformes : `fis` × masque basse fréquence (zones lisses), relief des craquelures comblé là où le masque
    est bas (sillons fondus), + grandes fissures ramifiées profondes (2 à 4 par plaque, sillon de 1,1 mm, ligne claire)."""
    rng = np.random.default_rng(seed); out = {}
    for nom, pc in GI.ETAT['plaques'].items():
        o = bpy.data.objects.get(nom)
        if o is None: continue
        P = K.wco(o); Nv = K.normals(o); fis = _lire(o, 'fis'); bord = _lire(o, 'bord')
        mk = np.array([noise.noise(Vector(p) * 11.0 + Vector((3.1, 7.7, 1.3))) for p in P]); mk = ss(-0.25, 0.35, mk)
        mk2 = np.array([noise.noise(Vector(p) * 37.0 + Vector((8, 2, 5))) for p in P]); inten = 0.55 + 0.45 * ss(-0.3, 0.4, mk2)
        comble = 0.0007 * fis ** 1.5 * (1 - mk); P = P + Nv * comble[:, None]
        # grandes fissures ramifiées
        top = (np.einsum('ij,j->i', Nv, -pc.p.d) > 0.5) & (bord < 0.2); cand = np.where(top)[0]; lignes = []
        if len(cand):
            for _ in range(int(rng.integers(2, 5))):
                i0 = cand[rng.integers(len(cand))]; d0 = np.cross(Nv[i0], rng.normal(0, 1, 3)); L = rng.uniform(0.03, 0.08)
                br = _branche(rng, P[i0], d0, L); lignes += br
                for k in range(int(rng.integers(1, 3))):
                    j = int(rng.integers(len(br) // 3, len(br))); lignes += _branche(rng, br[j], np.cross(Nv[i0], rng.normal(0, 1, 3)), L * rng.uniform(0.3, 0.55))
        g = np.zeros(len(P))
        if lignes:
            kd = KDTree(len(lignes))
            for i, p in enumerate(lignes): kd.insert(p, i)
            kd.balance(); dd = np.array([kd.find(Vector(p))[2] for p in P]); g = np.clip(1 - dd / 0.0013, 0, 1) * top
            P = P - Nv * (prof_grande * g ** 1.3)[:, None]
        K.set_wco(o, P); _attr(o, 'fis', np.clip(np.maximum(fis * mk * inten, g), 0, 1)); out[nom] = dict(lisse=round(float((mk < 0.3).mean()), 2), grandes=len(lignes))
    return out

# ------------------------------------------------------------------ épaulière
class Dalle20:
    """Re-détaille une dalle v19 (même contour, même plan, même empilement) : cratères irréguliers, pierre variée, veines."""
    def __init__(self, dl, nom): self.dl = dl; self.nom = nom
    def haut(self, seed, voxel=0.0010, cible=170000, joints=None):
        dl = self.dl; V, F = dl.prisme(0.003, 0.006, usure=0.0009, seed=seed); nom = 'E20_DALLE_%s_HP' % self.nom; K.remove(nom)
        o = DT.objet(nom, V, F, 'M20_PIERRE', HP); DT.biseau(o, 0.0045, 1, 25); DT.remailler(o, voxel); nn = dl.n
        rng = np.random.default_rng(seed); lo, hi = dl.c.min(0), dl.c.max(0); cr = []
        nb = int(8 + 520 * (hi - lo).prod())
        for k in range(nb):
            a, b = rng.uniform(lo, hi)
            if not DT.dans(np.array([[a, b]]), DT.decaler(dl.c, 0.006))[0]: continue
            c = EP.monde(np.array([a]), np.array([b]), dl.t(np.array([a]), np.array([b])))[0]
            r = rng.choice([rng.uniform(0.002, 0.004), rng.uniform(0.004, 0.009), rng.uniform(0.009, 0.016)], p=[0.55, 0.35, 0.10])
            el = rng.uniform(1.0, 2.6); th = rng.uniform(0, math.pi); prof = r * rng.uniform(0.25, 0.6)
            cr.append((c, r, el, th, prof, rng.uniform(0, 100)))
            if rng.random() < 0.3:                              # grappe de petites piqûres autour
                for _ in range(int(rng.integers(2, 6))):
                    off = rng.normal(0, r * 1.4, 2); c2 = EP.monde(np.array([a + off[0]]), np.array([b + off[1]]), dl.t(np.array([a + off[0]]), np.array([b + off[1]])))[0]
                    cr.append((c2, r * rng.uniform(0.2, 0.45), rng.uniform(1, 2), rng.uniform(0, 3), r * 0.2, rng.uniform(0, 100)))
        t1 = np.cross(nn, [0, 0, 1.0]); t1 /= np.linalg.norm(t1); t2 = np.cross(nn, t1)
        def extra(P):
            d = np.zeros(len(P))
            for c, r, el, th, prof, s in cr:
                Q = P - c; u = Q @ t1; v = Q @ t2; cu, su = math.cos(th), math.sin(th); uu = (u * cu + v * su) / el; vv = -u * su + v * cu
                q = np.hypot(uu, vv); near = q < r * 2.2
                if not near.any(): continue
                ang = np.arctan2(vv[near], uu[near]); dist = 1 + 0.35 * np.sin(ang * 3 + s) + 0.2 * np.sin(ang * 5 + 2 * s)   # bord déchiqueté
                x = q[near] / (r * dist); d[near] += -prof * np.clip(1 - x ** 2, 0, 1) ** 0.8 + prof * 0.25 * np.exp(-((x - 1.05) / 0.18) ** 2)
            return d
        DT.relief(o, lambda P: np.tile(nn, (len(P), 1)), cellule=rng.uniform(0.017, 0.027), prof=0.0012, larg=0.0011, bombe=0.0003, cellule2=0.006,
                  prof2=0.0006, eclats=0.0016, grain=0.00010, seed=seed, distord=0.0045, extra=extra)
        DT.reduire(o, cible); P = K.wco(o); Nv = K.normals(o)
        # variation de pierre : zones claires / sombres (bruit à 2 échelles) + décalage propre à la dalle
        v1 = np.array([noise.noise(Vector(p) * 14.0 + Vector((seed, 1, 2))) for p in P]); v2 = np.array([noise.noise(Vector(p) * 55.0 + Vector((2, seed, 9))) for p in P])
        var = np.clip(0.5 + 0.55 * v1 + 0.22 * v2 + rng.uniform(-0.12, 0.12), 0, 1); _attr(o, 'var', var)
        # veines : partent des joints lumineux et débordent sur la pierre ; le trait est une GÉOMÉTRIE (ruban émissif posé
        # dans un sillon), le halo est un attribut large `lum` (lisse, survit à la réduction)
        lum = np.zeros(len(P)); self.veines = []
        if joints:
            kdj = KDTree(len(joints))
            for i, p in enumerate(joints): kdj.insert(p, i)
            kdj.balance(); dj = np.array([kdj.find(Vector(p))[2] for p in P]); dessus = (Nv @ nn) > 0.6
            cand = np.where(dessus & (dj < 0.010) & (dj > 0.003))[0]; vein = []; graines_ = []
            bv = BVHTree.FromPolygons([tuple(p) for p in P], [tuple(p.vertices) for p in o.data.polygons])
            for i in rng.permutation(cand) if len(cand) else []:          # graines espacées d'au moins 2,5 cm le long des joints
                if all(np.linalg.norm(P[i] - g) > 0.025 for g in graines_): graines_.append(P[i])
                if len(graines_) >= 6: break
            for g in graines_:
                d0 = g - np.array(kdj.find(Vector(g))[0]); d0 = d0 - nn * (d0 @ nn); d0 /= max(np.linalg.norm(d0), 1e-9)
                br = _eclair(rng, g, d0, nn, rng.uniform(0.025, 0.06)); lignes = [br]
                if rng.random() < 0.55 and len(br) > 4:
                    j = int(rng.integers(len(br) // 3, len(br) - 1)); rot = rng.choice([-1, 1]) * rng.uniform(0.5, 0.9)
                    d1 = d0 * math.cos(rot) + np.cross(nn, d0) * math.sin(rot); lignes.append(_eclair(rng, br[j], d1, nn, rng.uniform(0.012, 0.025)))
                for L in lignes:
                    Q = []
                    for p in L:
                        h = bv.find_nearest(Vector(p))
                        if h[0] is not None: Q.append(np.array(h[0]))
                    if len(Q) > 2: self.veines.append(np.array(Q)); vein += Q
            if vein:
                kv = KDTree(len(vein))
                for i, p in enumerate(vein): kv.insert(p, i)
                kv.balance(); dv = np.array([kv.find(Vector(p))[2] for p in P]); lum = 0.5 * np.clip(1 - dv / 0.0045, 0, 1) ** 2
                P = P - Nv * (0.0007 * np.clip(1 - dv / 0.0018, 0, 1))[:, None]; K.set_wco(o, P)
            lum = np.maximum(lum, 0.8 * np.clip(1 - dj / 0.012, 0, 1) ** 1.8 * dessus)            # halo saturé le long des jointures
        _attr(o, 'lum', lum); _attr(o, 'bord', np.zeros(len(P)))
        return o
def veines_ruban(lignes, nom='E20_VEINES_HP', nn=None):
    """Rubans émissifs fins (2,2 mm -> 0,6 mm à la pointe), posés 0,2 mm au-dessus du fond du sillon."""
    V, F = [], []
    for L in lignes:
        L = np.asarray(L); n = len(L)
        for i in range(n):
            tg = L[min(i + 1, n - 1)] - L[max(i - 1, 0)]; tg /= max(np.linalg.norm(tg), 1e-9); nr = np.cross(tg, nn if nn is not None else [0, -1, 0])
            nr /= max(np.linalg.norm(nr), 1e-9); w = 0.0011 * (1 - 0.7 * i / max(n - 1, 1)); b = len(V)
            V += [tuple(L[i] - nr * w), tuple(L[i] + nr * w)]
            if i: F.append([b - 2, b - 1, b + 1, b])
    K.remove(nom); return K.mesh_obj(nom, np.array(V), F, 'M19_FISSURE', HP, smooth=True) if V else None
def points_joints():
    out = []
    for i, p in enumerate(K.TRACE['epauliere']['fissures_lumineuses']):
        Q = np.array([EP.ab(x) for x in p]); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))]; t = np.arange(0, s[-1], 0.002)
        C = np.column_stack([np.interp(t, s, Q[:, 0]), np.interp(t, s, Q[:, 1])])
        b = EP._bvh([n for n in EP.ETAT['hp'] if n.startswith('E19_DALLE') and 'DOS' not in n])
        for a, b_ in C:
            q = EP.monde(np.array([a]), np.array([b_]), np.array([-0.8]))[0]; h = b.ray_cast(Vector(q), Vector(EP.W_), 1.6)
            if h[0] is not None: out.append(tuple(h[0]))
    return out
_J = []
_V = {}
def epauliere(nom):
    if not _J: _J.extend(points_joints())
    dl = EP.ETAT['dalles'][nom]; d20 = Dalle20(dl, nom); o = d20.haut(seed=sum(map(ord, nom)) * 13 % 997, joints=_J)
    _V[nom] = (d20.veines, dl.n); veines_ruban(d20.veines, 'E20_VEINES_%s_HP' % nom, dl.n)
    old = bpy.data.objects.get('E19_DALLE_%s_HP' % nom)
    if old: old.hide_render = True; old.hide_viewport = True
    return dict(dalle=nom, tris=K.tris(o), lum=round(float((_lire(o, 'lum') > 0.3).mean()), 3))
def dos():
    out = []
    for nom in ('A', 'D', 'C', 'B'):
        o = bpy.data.objects['E20_DALLE_%s_HP' % nom]; K.remove('E20_DALLE_%s_DOS_HP' % nom); m = EP.miroir_y(o, 0.02, 'E20_DALLE_%s_DOS_HP' % nom); out.append(m.name)
        x = bpy.data.objects.get('E19_DALLE_%s_DOS_HP' % nom)
        if x: x.hide_render = True; x.hide_viewport = True
    return out
def joints(larg=0.026):
    out = []
    for i, p in enumerate(K.TRACE['epauliere']['fissures_lumineuses']):
        K.remove('E20_JOINT_%d_HP' % i); o = EP.ruban(p, larg=larg, prof=0.0030, nom='E20_JOINT_%d_HP' % i); out.append(o.name)
        x = bpy.data.objects.get('E19_JOINT_%d_HP' % i)
        if x: x.hide_render = True; x.hide_viewport = True
    m = bpy.data.materials['M19_FISSURE']; b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Emission Strength'].default_value = 14.0
    b.inputs['Emission Color'].default_value = (0.0, 0.95, 0.85, 1); return out

def lueurs():
    """Réglage des émissions (évite le blanc laiteux d'AgX) : joints 7, veines 4,5 (M20_VEINE), halo de pierre 3,5 ; teintes saturées."""
    src = bpy.data.materials['M19_FISSURE']; m = bpy.data.materials.get('M20_VEINE') or src.copy(); m.name = 'M20_VEINE'
    b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Emission Strength'].default_value = 4.5
    b.inputs['Emission Color'].default_value = (0.0, 0.85, 0.75, 1); b.inputs['Base Color'].default_value = (0.0, 0.5, 0.5, 1)
    for o in bpy.data.objects:
        if o.name.startswith('E20_VEINES_'): o.data.materials.clear(); o.data.materials.append(m)
    b2 = next(n for n in src.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b2.inputs['Emission Strength'].default_value = 7.0
    b2.inputs['Emission Color'].default_value = (0.0, 0.9, 0.8, 1)
    p = bpy.data.materials['M20_PIERRE']; bp = next(n for n in p.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); bp.inputs['Emission Strength'].default_value = 3.5
    ce = [n for n in p.node_tree.nodes if n.type == 'MIX' and tuple(n.location) == (900.0, -900.0)]
    if ce: ce[0].inputs[7].default_value = (0.0, 0.6, 0.55, 1)
    return m.name
