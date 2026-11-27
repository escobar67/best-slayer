extends SceneTree
## Contrôle du GLB de jeu du Fantassin v22 (2026-11-27) : contrat de nœuds, os, matières et textures, budget, et
## fidélité des clips reciblés (direction de chaque membre, repère du modèle, comparée à l'ancien GLB de
## `assets/models/characters/legacy/`).
## godot --headless --path . -s tools/qa/verif_fantassin_v22.gd

const NEW := "res://assets/models/characters/chr_fantassin_anim.glb"
const OLD := "assets/models/characters/legacy/chr_fantassin_anim.glb"
const CLIPS := ["idle", "run", "attack_1", "attack_2", "attack_3", "throw", "dash", "jump", "hit", "death"]
const LIMBS := [["LeftArm", "LeftForeArm"], ["LeftForeArm", "LeftHand"], ["RightArm", "RightForeArm"],
	["RightForeArm", "RightHand"], ["LeftUpLeg", "LeftLeg"], ["LeftLeg", "LeftFoot"], ["RightUpLeg", "RightLeg"],
	["RightLeg", "RightFoot"], ["Spine", "Neck"], ["Neck", "Head"], ["LeftFoot", "LeftToeBase"],
	["RightFoot", "RightToeBase"]]


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var fails := 0
	var model := (load(NEW) as PackedScene).instantiate() as Node3D
	root.add_child(model)
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	print("os : ", sk.get_bone_count())
	for path in ["Fantassin_Rig/Skeleton3D/Fantassin", "Fantassin_Rig/Skeleton3D/Gilet",
			"Fantassin_Rig/Skeleton3D/Epauliere", "Fantassin_Rig/Skeleton3D/Equipement",
			"Fantassin_Rig/Skeleton3D/Vetements", "Fantassin_Rig/Skeleton3D/Cape",
			"Fantassin_Rig/Skeleton3D/mixamorig_RightHand/Epee", "Fantassin_Rig/Skeleton3D/mixamorig_Spine2/Lames",
			"Fantassin_Rig/Skeleton3D/mixamorig_Head/Cheveux"]:
		var ok := model.get_node_or_null(path) != null
		fails += 0 if ok else 1
		print("  %s %s" % ["OK " if ok else "MANQUE", path])
	# Matières, textures, triangles
	var tris := 0
	var surfaces := 0
	var tex_bytes := 0
	var seen := {}
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		var t := 0
		for s in mi.mesh.get_surface_count():
			surfaces += 1
			var arr := mi.mesh.surface_get_arrays(s)
			var idx: PackedInt32Array = arr[Mesh.ARRAY_INDEX]
			t += (idx.size() if idx.size() > 0 else (arr[Mesh.ARRAY_VERTEX] as PackedVector3Array).size()) / 3
			var mat := mi.mesh.surface_get_material(s) as StandardMaterial3D
			if mat == null or mat.albedo_texture == null:
				fails += 1
				print("  SANS ALBÉDO ", mi.name, " surface ", s)
				continue
			for tex: Texture2D in [mat.albedo_texture, mat.normal_texture, mat.roughness_texture, mat.emission_texture]:
				if tex != null and not seen.has(tex.resource_path):
					seen[tex.resource_path] = true
					tex_bytes += tex.get_width() * tex.get_height()   # BC1/BC3/BC5 ≈ 0,5 à 1 o/px (+ mips)
			print("  %-12s s%d %-16s alb=%s n=%s em=%s(%.2f)" % [mi.name, s, mat.resource_name,
				mat.albedo_texture.resource_path.get_file(), mat.normal_texture != null, mat.emission_enabled,
				mat.emission_energy_multiplier])
		tris += t
	print("triangles : %d, surfaces : %d, textures : %d (≈ %.0f Mo VRAM mips compris)" % [tris, surfaces,
		seen.size(), tex_bytes * 1.33 / 1048576.0])
	# Taille et pivot (repère du modèle, au repos)
	var aabb := AABB()
	var first := true
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		var b := mi.global_transform * mi.get_aabb()
		aabb = b if first else aabb.merge(b)
		first = false
	print("boîte au repos : ", aabb, " hauteur %.3f m" % aabb.size.y)
	var player := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	print("clips : ", player.get_animation_list())
	for c: String in CLIPS:
		if not player.has_animation(c):
			fails += 1
			print("  CLIP MANQUANT ", c)
	# Fidélité du reciblage : on joue chaque clip sur l'ancien et le nouveau modèle et on compare les directions
	var old := _load_old()
	var old_sk := old.find_child("Skeleton3D", true, false) as Skeleton3D
	var old_player := old.find_child("AnimationPlayer", true, false) as AnimationPlayer
	var worst := 0.0
	var blade_worst := 0.0
	for c: String in CLIPS:
		var length := player.get_animation(c).length
		var clip_worst := 0.0
		var foot_min := INF
		for k in 9:
			var t := length * k / 8.0
			for p: AnimationPlayer in [player, old_player]:
				p.play(c)
				p.seek(t, true)
				p.advance(0)
			for limb: Array in LIMBS:
				var a := _dir(sk, model, limb)
				var b := _dir(old_sk, old, limb)
				clip_worst = maxf(clip_worst, rad_to_deg(a.angle_to(b)))
			blade_worst = maxf(blade_worst, rad_to_deg(_blade(sk, model).angle_to(_blade(old_sk, old))))
			for foot in ["mixamorig_LeftToeBase", "mixamorig_RightToeBase"]:
				foot_min = minf(foot_min, (model.global_transform.affine_inverse() * sk.global_transform * sk.get_bone_global_pose(sk.find_bone(foot))).origin.y)
		worst = maxf(worst, clip_worst)
		print("  %-9s écart de direction max %.1f°  orteil le plus bas %.3f m" % [c, clip_worst, foot_min])
	# Ultime (bibliothèque « quaternius », reciblée par tools/art/recibler_ultime_fantassin.gd) contre la copie
	# d'origine gardée dans legacy/
	var lib_new := load("res://assets/animations/fantassin_quaternius.res") as AnimationLibrary
	var lib_old := ResourceLoader.load("res://assets/models/characters/legacy/fantassin_quaternius.res") as AnimationLibrary
	if lib_old != null:
		player.add_animation_library("q", lib_new)
		old_player.add_animation_library("q", lib_old)
		var u_worst := 0.0
		var length := lib_new.get_animation("ultimate").length
		for k in 9:
			for p: AnimationPlayer in [player, old_player]:
				p.play("q/ultimate")
				p.seek(length * k / 8.0, true)
				p.advance(0)
			for limb: Array in LIMBS:
				u_worst = maxf(u_worst, rad_to_deg(_dir(sk, model, limb).angle_to(_dir(old_sk, old, limb))))
			blade_worst = maxf(blade_worst, rad_to_deg(_blade(sk, model).angle_to(_blade(old_sk, old))))
		worst = maxf(worst, u_worst)
		print("  ultimate  écart de direction max %.1f°" % u_worst)
	else:
		print("  (copie d'origine de l'ultime absente : comparaison sautée)")
	if worst > 12.0:
		fails += 1
	print("écart max tous clips : %.1f° ; direction de la lame (vs ancien modèle) : %.1f°" % [worst, blade_worst])
	if blade_worst > 12.0:
		fails += 1
	print("RÉSULTAT : ", "OK" if fails == 0 else "%d ÉCHEC(S)" % fails)
	quit(0 if fails == 0 else 1)


func _dir(sk: Skeleton3D, model: Node3D, limb: Array) -> Vector3:
	var to_model := model.global_transform.affine_inverse() * sk.global_transform
	var a := (to_model * sk.get_bone_global_pose(sk.find_bone("mixamorig_" + str(limb[0])))).origin
	var b := (to_model * sk.get_bone_global_pose(sk.find_bone("mixamorig_" + str(limb[1])))).origin
	return (b - a).normalized()


## Axe de la lame (+Y du nœud `Epee`) dans le repère du modèle, d'après la pose de la main droite.
func _blade(sk: Skeleton3D, model: Node3D) -> Vector3:
	var to_model := model.global_transform.affine_inverse() * sk.global_transform
	var hand := to_model * sk.get_bone_global_pose(sk.find_bone("mixamorig_RightHand"))
	var epee := sk.find_child("Epee", true, false) as Node3D
	return (hand.basis.orthonormalized() * epee.transform.basis.orthonormalized() * Vector3.UP).normalized()


func _load_old() -> Node3D:
	var state := GLTFState.new()
	var doc := GLTFDocument.new()
	doc.append_from_file(ProjectSettings.globalize_path("res://" + OLD), state)
	var scene := doc.generate_scene(state) as Node3D
	root.add_child(scene)
	return scene
