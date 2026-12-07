extends RefCounted
## Point le plus bas (y monde) du maillage skinné d'un modèle, os à la pose courante (un sommet sur 3). Outils QA du
## contact au sol des héros (2026-12-07).

static var _CACHE := {}


static func lowest(sk: Skeleton3D, model: Node3D) -> float:
	var best := INF
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if mi.skin == null or mi.mesh == null:
			continue
		if not _CACHE.has(mi):
			var all := []
			for surf in mi.mesh.get_surface_count():
				all.append(mi.mesh.surface_get_arrays(surf))
			_CACHE[mi] = all
		var mats: Array[Transform3D] = []
		for i in mi.skin.get_bind_count():
			var b := mi.skin.get_bind_bone(i)
			if b < 0:
				b = sk.find_bone(mi.skin.get_bind_name(i))
			mats.append(sk.global_transform * sk.get_bone_global_pose(b) * mi.skin.get_bind_pose(i))
		for arrays: Array in _CACHE[mi]:
			var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
			var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
			var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
			var per := bones.size() / verts.size()
			for v in range(0, verts.size(), 3):
				var p := Vector3.ZERO
				for k in per:
					var w := weights[v * per + k]
					if w > 0.0:
						p += (mats[bones[v * per + k]] * verts[v]) * w
				best = minf(best, p.y)
	return best
