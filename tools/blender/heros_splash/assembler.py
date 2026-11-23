"""Assemble un héros hors de l'interface de Blender (module bpy) puis écrit sa pose de liaison.

    python3 assembler.py <dossier du héros> <GLB du jeu (squelette, animations)> <sortie.glb>

Enchaîne `assemble_fb.py` (pièces sur le squelette, tissus, un seul maillage, export) et `relier_pose.py` (corps lié bras
baissés) quand le héros a un corps MakeHuman (`liaison` dans pieces.json)."""
import json, os, sys
ICI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, ICI)
HERO_DIR, SRC_GLB, OUT_GLB = [os.path.abspath(a) for a in sys.argv[1:4]]
tmp = OUT_GLB + ".croix.glb" if json.load(open(os.path.join(HERO_DIR, "pieces.json"), encoding="utf-8")).get("liaison") else OUT_GLB
exec(compile(open(os.path.join(ICI, "assemble_fb.py"), encoding="utf-8").read(), "assemble_fb.py", "exec"), dict(HERO_DIR=HERO_DIR, SRC_GLB=SRC_GLB, OUT_GLB=tmp))
if tmp != OUT_GLB:
    import relier_pose
    relier_pose.main(tmp, HERO_DIR, OUT_GLB); os.remove(tmp)
