"""Géométrie d'un héros en pose de repos, lue depuis son GLB avec Blender (module bpy).

Repère Blender : Z vers le haut, le personnage regarde vers -Y, sa gauche est +X.
"""
import bpy
import numpy as np


class MeshData:
    """Triangles d'un maillage en coordonnées monde (pose de repos) avec UV et normales lissées par coin."""

    def __init__(self, name, pos, nrm, uv, image_name):
        self.name = name
        self.pos = pos      # (T, 3, 3) positions monde des coins
        self.nrm = nrm      # (T, 3, 3) normales monde des coins
        self.uv = uv        # (T, 3, 2) UV (origine en bas à gauche)
        self.image_name = image_name


def load_meshes(glb_path, names):
    """Charge `glb_path` et renvoie {nom: MeshData} pour les maillages demandés, squelette au repos."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=glb_path)
    for arm in [o for o in bpy.data.objects if o.type == "ARMATURE"]:
        arm.data.pose_position = "REST"
    bpy.context.view_layer.update()
    depsgraph = bpy.context.evaluated_depsgraph_get()
    out = {}
    for name in names:
        obj = next(o for o in bpy.data.objects if o.type == "MESH" and o.name.split(".")[0] == name)
        eval_obj = obj.evaluated_get(depsgraph)
        mesh = eval_obj.to_mesh()
        mesh.calc_loop_triangles()
        world = np.array(eval_obj.matrix_world)
        n_verts, n_loops, n_tris = len(mesh.vertices), len(mesh.loops), len(mesh.loop_triangles)
        co = np.empty(n_verts * 3, np.float32)
        mesh.vertices.foreach_get("co", co)
        co = co.reshape(-1, 3) @ world[:3, :3].T + world[:3, 3]
        normals = np.empty(n_loops * 3, np.float32)
        mesh.corner_normals.foreach_get("vector", normals)
        normal_matrix = np.linalg.inv(world[:3, :3]).T
        normals = normals.reshape(-1, 3) @ normal_matrix.T
        normals /= np.linalg.norm(normals, axis=1, keepdims=True) + 1e-9
        loop_vert = np.empty(n_loops, np.int32)
        mesh.loops.foreach_get("vertex_index", loop_vert)
        uv = np.empty(n_loops * 2, np.float32)
        mesh.uv_layers.active.data.foreach_get("uv", uv)
        uv = uv.reshape(-1, 2)
        tri_loops = np.empty(n_tris * 3, np.int32)
        mesh.loop_triangles.foreach_get("loops", tri_loops)
        tri_loops = tri_loops.reshape(-1, 3)
        image_name = ""
        for material in obj.data.materials:
            for node in (material.node_tree.nodes if material and material.node_tree else []):
                if node.type == "TEX_IMAGE" and node.image and any(
                        link.to_socket.name == "Base Color" for link in node.outputs[0].links):
                    image_name = node.image.name
        out[name] = MeshData(name, co[loop_vert[tri_loops]].astype(np.float32),
                             normals[tri_loops].astype(np.float32), uv[tri_loops], image_name)
        eval_obj.to_mesh_clear()
    return out
