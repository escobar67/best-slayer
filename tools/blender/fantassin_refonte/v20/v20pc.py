"""Fantassin v20 sur le PC (Blender 4.5.16, MCP) : outils v17/v18/v19 avec les chemins redirigés vers fantassin-v20.
`import v20pc as K` (sys.path = s20, s19, s18, s17). Fichier de travail : fantassin-v20\\20_modele.blend (copie de 19_modele.blend, intact).
TRACE20 = décalque automatique de la planche (`v20_trace.json`, fait dans le cloud par `v20_trace.py`).
"""
import os, json, bpy, numpy as np
import v19pc as _K19
import v17pc as _K
D = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v20"
for _n, _v in dict(D=D, S=D + r"\s20", R=D + r"\r20", TX=D + r"\tex20", GLB=D + r"\glb").items(): setattr(_K, _n, _v)
from v17pc import *          # noqa
from v18pc import coll, mesh_obj, copie, evalue, CC0, REF_EQ   # noqa
from v19pc import TRACE, gilet_xz, epauliere_xz   # noqa
S, R, TX, GLB = _K.S, _K.R, _K.TX, _K.GLB
TRACE20 = json.load(open(os.path.join(S, 'v20_trace.json'), encoding='utf-8'))
PLANCHE = r"C:\Users\escoj\Documents\best-slayer\design\art\concepts\fantassin_refs_2026-11-26\planche_equipement.png"

def masque(piece, region):
    """Masque PNG du décalque (recadrage de la pièce) -> tableau booléen (ligne 0 = haut de l'image)."""
    p = os.path.join(S, 'v20_masque_%s_%s.png' % (piece, region))
    if not os.path.exists(p): return None
    return img(p)[..., 0] > 0.5
def echantillonner(M, px, py):
    """Valeur du masque M (recadrage) aux pixels (px, py) du recadrage ; 0 hors image."""
    h, w = M.shape; i = np.clip(np.round(py).astype(int), 0, h - 1); j = np.clip(np.round(px).astype(int), 0, w - 1)
    ok = (px >= 0) & (px < w) & (py >= 0) & (py < h); return np.where(ok, M[i, j], False)
