"""Fantassin v18 sur le PC (Blender 4.5.16, MCP) : réutilise les outils v17 (`v17pc`) en redirigeant les chemins vers fantassin-v18.
`import v18pc as K` depuis la console MCP (sys.path = s18 puis s17). Fichier de travail : fantassin-v18\\18_modele.blend
(copie de 17_modele.blend, qui reste intact). Toutes les fonctions de v17pc sont disponibles (co, wco, mesh_obj, cam, render, bg...).
"""
import os, sys, bpy, numpy as np
import v17pc as _K
D = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v18"
for _n, _v in dict(D=D, S=D + r"\s18", R=D + r"\r18", TX=D + r"\tex18", GLB=D + r"\glb").items(): setattr(_K, _n, _v)
CC0 = D + r"\cc0"
REF_EQ = r"C:\Users\escoj\Documents\best-slayer\design\art\concepts\fantassin_refs_2026-11-26\planche_equipement.png"
_K.REF_EQ = REF_EQ
from v17pc import *          # noqa  (après le changement de chemins : les fonctions lisent les globales du module v17pc)
S, R, TX, GLB = _K.S, _K.R, _K.TX, _K.GLB

def coll(name='V18'): return _K.coll(name)
def mesh_obj(name, V, F, mat=None, collection='V18', smooth=True): return _K.mesh_obj(name, V, F, mat, collection, smooth)
def copie(src, nom, collection='V18'): return _K.copie(src, nom, collection)

def evalue(o, niveau=None):
    """Sommets monde du maillage évalué (multirésolution au niveau donné) : (P, F)."""
    mr = next((m for m in o.modifiers if m.type == 'MULTIRES'), None); old = None
    if mr is not None and niveau is not None: old = mr.levels; mr.levels = niveau
    dg = bpy.context.evaluated_depsgraph_get(); dg.update(); oe = o.evaluated_get(dg); me = oe.to_mesh()
    a = np.empty(len(me.vertices) * 3, 'f4'); me.vertices.foreach_get('co', a); M = np.array(o.matrix_world)
    P = a.reshape(-1, 3).astype('f8') @ M[:3, :3].T + M[:3, 3]; oe.to_mesh_clear()
    if old is not None: mr.levels = old
    return P
