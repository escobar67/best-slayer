"""Fantassin v19 sur le PC (Blender 4.5.16, MCP) : outils v17/v18 avec les chemins redirigés vers fantassin-v19.
`import v19pc as K` (sys.path = s19, s18, s17). Fichier de travail : fantassin-v19\\19_modele.blend (copie de 18_modele.blend, intact).
"""
import os, json, bpy, numpy as np
import v18pc as _K18
import v17pc as _K
D = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v19"
for _n, _v in dict(D=D, S=D + r"\s19", R=D + r"\r19", TX=D + r"\tex19", GLB=D + r"\glb").items(): setattr(_K, _n, _v)
from v17pc import *          # noqa
from v18pc import coll, mesh_obj, copie, evalue, CC0, REF_EQ   # noqa
S, R, TX, GLB = _K.S, _K.R, _K.TX, _K.GLB
TRACE = json.load(open(os.path.join(S, 'v19_trace.json'), encoding='utf-8'))

def gilet_xz(px, py):
    """Pixel du recadrage de référence du gilet -> (x, z) monde (vue de face, -y avant, +x gauche du personnage = droite de l'image)."""
    m = TRACE['gilet']['repere']; return ((px - m['px0']) * m['sx'], m['z0'] - (py - m['py0']) * m['sz'])
def epauliere_xz(px, py):
    m = TRACE['epauliere']['repere']; return (m['x0'] + px * m['s'], m['z0'] - (py - m['py0']) * m['s'])
