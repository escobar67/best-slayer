extends SceneTree
## Nouveau modèle du Fantassin (2026-12-06) : sort l'épée et les lames du dos de l'ancien modèle
## (`chr_fantassin_anim.glb`, absentes du GLB Tripo) en maillages à part, et calcule la pose de repos des lames sur
## l'os Spine2 du squelette Tripo (même place dans le monde au repos, décalée du dos de l'ancien vers celui du nouveau).
## godot --headless --path . -s res://tools/art/extraire_armes_fantassin.gd
const OLD := "res://assets/models/characters/chr_fantassin_anim.glb"
const NEW := "res://assets/models/characters/chr_fantassin_tripo.glb"
const OUT := "res://assets/models/characters/chr_fantassin_tripo_%s.res"


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var old := (load(OLD) as PackedScene).instantiate() as Node3D
	var new := (load(NEW) as PackedScene).instantiate() as Node3D
	root.add_child(old)
	root.add_child(new)
	var osk := old.find_child("Skeleton3D", true, false) as Skeleton3D
	var nsk := new.find_child("Skeleton3D", true, false) as Skeleton3D
	for part in ["Epee", "Lames"]:
		var mi := old.find_child(part, true, false) as MeshInstance3D
		var mesh := mi.mesh.duplicate() as Mesh
		for s in mi.get_surface_override_material_count():
			if mi.get_surface_override_material(s) != null:
				mesh.surface_set_material(s, mi.get_surface_override_material(s))
		var path := OUT % part.to_lower()
		print(part, " -> ", path, " err ", ResourceSaver.save(mesh, path))
		var bone := (mi.get_parent() as BoneAttachment3D).bone_name
		var o_bone := osk.global_transform * osk.get_bone_global_rest(osk.find_bone(bone))
		var n_bone := nsk.global_transform * nsk.get_bone_global_rest(nsk.find_bone(bone))
		var world := o_bone * mi.transform
		world.origin += n_bone.origin - o_bone.origin
		var local := n_bone.affine_inverse() * world
		local.basis = local.basis.orthonormalized()
		print(part, " os ", bone, " local ", local, " ancien local ", mi.transform)
	quit()
