"""Fantassin v22 sur le PC (Blender 4.5.17, MCP) : outils v17 -> v21 avec les chemins redirigés vers fantassin-v22.
`import v22pc as K` (sys.path = s22, s21, s20, s19, s18, s17). Fichier : fantassin-v22\\22_modele.blend (copie de 21_modele.blend, intact).
"""
import os, sys, bpy
D = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v22"
S = D + r"\s22"
for p in (S,):
    if p not in sys.path: sys.path.insert(0, p)
import v20pc as _K20
from v20pc import *      # noqa
D = r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v22"
S = D + r"\s22"
R, TX, GLB = D + r"\r22", D + r"\tex22", D + r"\glb"
REF = r"C:\Users\escoj\Documents\best-slayer\design\art\concepts"
for _d in (R, TX, GLB): os.makedirs(_d, exist_ok=True)
