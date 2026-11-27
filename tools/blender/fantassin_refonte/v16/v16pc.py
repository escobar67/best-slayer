"""v16 sur le PC : chemins (dossier fantassin-v16), import des modules v15 (rendus, soudure) redirigés vers r16.
`import v16pc as P16` depuis la console MCP (sys.path = s16). Les textures v15 (tex15) restent lues sur place, jamais réécrites."""
import sys, bpy, bmesh, numpy as np
D16 = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v16"
S16, R16, T16D = D16 + r"\s16", D16 + r"\r16", D16 + r"\tex16"
if S16 not in sys.path: sys.path.insert(0, S16)
import v15pc as K
K.D9 = D16; K.R9 = R16          # rendus et minuteur (bg_*.json) dans fantassin-v16 ; K.T9D reste tex15 (lecture seule)
import v15_cou as CO

def P(o):
    """Sommets en cm, repère monde."""
    M = np.array(o.matrix_world); return (K.co(o) @ M[:3, :3].T + M[:3, 3]) * 100
def pose(o, Q):
    M = np.linalg.inv(np.array(o.matrix_world)); K.set_co(o, (np.asarray(Q) / 100) @ M[:3, :3].T + M[:3, 3])
def peau(o):
    """Masque des sommets de la peau (plus grande île) d'un objet."""
    bm = bmesh.new(); bm.from_mesh(o.data); lab, k = CO.peau(bm); bm.free(); return lab == k
def iles(o):
    bm = bmesh.new(); bm.from_mesh(o.data); lab, n = CO.iles(bm); bm.free(); return lab, n
def copie(src, nom):
    """Copie (maillage dupliqué, groupes de sommets conservés) ; remplace une copie existante du même nom."""
    old = bpy.data.objects.get(nom)
    if old: bpy.data.objects.remove(old)
    s = bpy.data.objects[src]; o = s.copy(); o.data = s.data.copy(); o.name = nom; o.data.name = nom
    o.animation_data_clear(); bpy.context.scene.collection.objects.link(o); return o
def tris(o): return sum(len(p.vertices) - 2 for p in o.data.polygons)
