"""Accessoire rigide → maillage fixe (sans Unreal, Python seul).

Les accessoires des boss (cubes, scies, œuf, poids, épaves) sortent de Blender skinnés à un seul os « root ». Unreal en
ferait des SkeletalMesh, alors que le jeu pose des StaticMesh (projectiles, débris) : le squelette est retiré, la
géométrie ne bouge pas. À lancer après glb_rest_pose.py. Sans effet sur un GLB sans skin ; refus s'il est animé ou si
plusieurs os le portent.

  python glb_unskin.py <fichier.glb>      (sur place)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import glb_rest_pose as rest  # noqa: E402 — module voisin


def unskin(glb):
    """Retire le skin ; renvoie le nombre de maillages rendus fixes."""
    g = glb.gltf
    if not g.get("skins"):
        return 0
    if g.get("animations"):
        raise ValueError("accessoire animé : il doit garder son squelette")
    done = 0
    for node in g["nodes"]:
        if "skin" not in node:
            continue
        if len(g["skins"][node.pop("skin")]["joints"]) != 1:
            raise ValueError("plusieurs os : {}".format(node.get("name")))
        for prim in g["meshes"][node["mesh"]]["primitives"]:
            for key in [k for k in prim["attributes"] if k.startswith(("JOINTS_", "WEIGHTS_"))]:
                del prim["attributes"][key]
        done += 1
    del g["skins"]
    return done


if __name__ == "__main__":
    for path in sys.argv[1:]:
        doc = rest.Glb(*rest.read_glb(path))
        count = unskin(doc)
        if count:
            doc.write(path)
        print("{} : {}".format(path, "{} maillage(s) fixe(s)".format(count) if count else "déjà fixe"))
