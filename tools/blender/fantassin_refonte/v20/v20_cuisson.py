"""Fantassin v20 : bas-polys, cuisson haut-poly -> bas-poly (Cycles), atlas par groupe, en réutilisant v18_cuisson.
Atlas (2048, contrat) : gilet (Gilet20 : gilet v19 resserré + col en cœur), epauliere (Epauliere20 : dalles v20), cuir (Equipement20 :
jupe/ceinture, bottes, brassard, bandage, poche), tissu (Tissu20, scindé en Vetements20 : pantalon et Cape20 : cape + écharpe — deux objets, un atlas),
armes (Epee20, Lames20). Cartes : albédo, normale, AO, rugosité, métal, émission (+ ORM assemblé). UNE carte par appel MCP.
    import v20_cuisson as CU ; CU.bas_gilet_epauliere() ; CU.preparer(atlas) ; CU.cuire(atlas, carte) ; CU.orm(atlas) ; CU.final(atlas)
4096 : `cuire(..., taille=4096)` (essai mesuré pour le gilet, voir le journal).
"""
import bpy, numpy as np
import v20pc as K, v18_cuisson as C18, v17_cuisson as C17, v18_detail as DT
import v19_gilet as GI, v19_epauliere as EP, v20_correctifs as CO, v20_pieces as PI

C18.K = K
OBJ = {'gilet': 'Gilet20', 'epauliere': 'Epauliere20', 'cuir': 'Equipement20', 'tissu': 'Tissu20', 'armes': 'Armes20'}
C18.OBJ = OBJ
C18.nomim = lambda at, c: 'chr_fantassin_v20_%s_%s' % (at, c)
CARTES = ('albedo', 'normal', 'ao', 'rough', 'metal', 'emission')
GROUPES = {'cuir': ('jupe', 'bottes', 'brassard', 'bandage'), 'tissu': ('pantalon', 'cape'), 'armes': ('epee', 'lames')}

def bp(atlas):
    if atlas == 'gilet': return [n for n in GI.ETAT['bp'] if n != 'G19_COL_BP'] + ['G20_COL_BP']
    if atlas == 'epauliere': return EP.ETAT['bp']
    out = []
    for g in GROUPES[atlas]: out += [n for n in PI.ETAT['bp'].get(g, []) if bpy.data.objects.get(n)]
    if atlas == 'cuir': out += [n for n in PI.ETAT['bp'].get('pantalon', []) if n.startswith(('P20_POCHE', 'P20_SANGLE'))]
    if atlas == 'tissu': out = [n for n in out if not n.startswith(('P20_POCHE', 'P20_SANGLE'))]
    return out
def hp(atlas):
    if atlas == 'gilet':
        import v20_rendu as RD; return RD.gilet_hp()
    if atlas == 'epauliere':
        import v20_rendu as RD; return RD.epauliere_hp()
    out = []
    for g in GROUPES[atlas]: out += [n for n in PI.ETAT['hp'].get(g, []) if bpy.data.objects.get(n)]
    poche = [n for n in PI.ETAT['hp'].get('pantalon', []) if n.startswith(('P20_POCHE', 'P20_SANGLE', 'P20_BOUCLE'))]
    if atlas == 'cuir': out += poche
    if atlas == 'tissu': out = [n for n in out if n not in poche]
    return out
def bas_gilet_epauliere():
    """Le resserrement des aisselles est appliqué aussi aux bas-polys G19 (même champ) ; dalles v20 : mêmes bas-polys (même contour)."""
    r = CO.serrer(objs=[n for n in GI.ETAT['bp'] if bpy.data.objects.get(n)]); return {k: v['max_mm'] for k, v in r.items() if v['max_mm'] > 1}
NOEUDS = {'tissu': {'Vetements20': ('P20_',), 'Cape20': ('C20_',)}, 'armes': {'Epee20': ('W20_',), 'Lames20': ('L20_',)}}
def preparer(atlas, marge=0.004, angle=66.0):
    """Joint les bas-polys de l'atlas ; attribut de face `piece` (indice du nœud du GLB) pour scinder ensuite les atlas partagés."""
    noms = bp(atlas); groupes = list(NOEUDS.get(atlas, {OBJ[atlas]: ('',)}).values())
    for n in noms:
        o = bpy.data.objects[n]; k = next((i for i, pre in enumerate(groupes) if n.startswith(pre)), 0)
        a = o.data.attributes.get('piece') or o.data.attributes.new('piece', 'INT', 'FACE'); a.data.foreach_set('value', [k] * len(o.data.polygons))
    r = C18.preparer(atlas, noms, marge=marge, angle=angle); o = bpy.data.objects[OBJ[atlas]]
    for cl in list(o.users_collection): cl.objects.unlink(o)
    K.coll('V20_FINAL').objects.link(o); return r
# cage de cuisson (extrusion, distance max) : le pantalon et la cape ont des plis de 1 à 3,4 cm que le bas-poly coupe en corde
# (taches noires = rayons perdus avec 1 cm / 3 cm) ; la jupe : sous-couche ondulée
CAGE = {'tissu': (0.045, 0.10), 'cuir': (0.022, 0.055)}
_CY = C17._cycles
def _ao_noeuds(objs, muet):
    """Nœuds d'occlusion des matières de travail : coupés (distance 0, 1 échantillon) pour toutes les cartes sauf l'AO.
    Mesure : albédo du gilet 451 s avec l'AO de matière (16 échantillons x 4), d'où ce réglage ; l'AO revient par la carte AO
    (ORM) et par `assombrir()` (albédo x (0,55 + 0,45 AO))."""
    vus = set()
    for o in objs:
        for m in o.data.materials:
            if not m or m.name in vus or not m.use_nodes: continue
            vus.add(m.name)
            for n in m.node_tree.nodes:
                if n.type == 'AMBIENT_OCCLUSION':
                    if muet: n['_d'] = n.inputs['Distance'].default_value; n['_s'] = n.samples; n.inputs['Distance'].default_value = 0.0; n.samples = 1
                    elif '_d' in n: n.inputs['Distance'].default_value = n['_d']; n.samples = n['_s']
def cuire(atlas, carte, taille=2048):
    H = [bpy.data.objects[n] for n in hp(atlas)]; muet = carte != 'ao'
    K.only(*(hp(atlas) + [OBJ[atlas]]))          # scène de rendu réduite à l'atlas : BVH plus petit, AO juste (sans les anciennes versions)
    C17._cycles = (lambda samples=8: _CY(1 if carte in ('albedo', 'emission', 'metal', 'rough', 'normal') else samples))
    _ao_noeuds(H, muet)
    ex, di = CAGE.get(atlas, (0.010, 0.03))
    try: return C18.cuire(atlas, hp(atlas), carte, taille=taille, extr=ex, dist=di)
    finally: _ao_noeuds(H, False); C17._cycles = _CY
def assombrir(atlas, taille=2048, k=0.45):
    """Albédo x (1 - k + k AO) : creux sombres de la planche sans AO de matière à la cuisson."""
    a = bpy.data.images[C18.nomim(atlas, 'albedo')]; o = bpy.data.images[C18.nomim(atlas, 'ao')]
    A = np.array(a.pixels[:]).reshape(taille, taille, 4); O = np.array(o.pixels[:]).reshape(taille, taille, 4)[..., :1]
    A[..., :3] *= (1 - k + k * O); a.pixels.foreach_set(A.astype('f4').ravel()); a.save(); return float(A[..., :3].mean())
def orm(atlas, taille=2048): return C18.orm(atlas, taille)
def final(atlas, emission_force=6.0):
    nom = C18.final(atlas, emission_force=emission_force); m = bpy.data.materials[nom]; m.name = 'M20F_' + atlas.upper(); return m.name
def scinder(atlas):
    """Atlas partagé par deux nœuds du GLB : copies de l'objet cuit, chacune ne garde que les faces de sa pièce (même matière)."""
    import bmesh
    src = bpy.data.objects[OBJ[atlas]]; out = {}
    for k, nom in enumerate(NOEUDS[atlas]):
        K.remove(nom); o = src.copy(); o.data = src.data.copy(); o.name = nom; o.data.name = nom; K.coll('V20_FINAL').objects.link(o)
        a = o.data.attributes['piece']; v = np.zeros(len(o.data.polygons), int); a.data.foreach_get('value', v)
        bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if v[f.index] != k], context='FACES')
        bmesh.ops.delete(bm, geom=[x for x in bm.verts if not x.link_faces], context='VERTS'); bm.to_mesh(o.data); bm.free(); out[nom] = K.tris(o)
    return out
