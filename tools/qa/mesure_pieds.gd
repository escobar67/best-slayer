extends SceneTree
## Mesure la hauteur réelle des semelles des héros (sommets du maillage déformé par le squelette, pas les os) au repos
## et pendant la course, dans le hub. Retour de Juan David du 2026-11-15 : « les pieds s'enfoncent dans le sol ».
## <godot> --headless --path . -s res://tools/qa/mesure_pieds.gd -- [héros…]
## Sortie : « PIEDS <héros> <clip> min=… » en mètres ; négatif = sous le sol.

const HEROES := ["fantassin", "breche", "severe", "demain_9"]
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")


func _initialize() -> void:
	_run.call_deferred()


## Point le plus bas du modèle déformé (repère monde).
static func lowest_point(visual: Node3D) -> float:
	var lowest := INF
	for node in visual.find_children("*", "MeshInstance3D", true, false):
		var mi := node as MeshInstance3D
		if mi.mesh == null or not mi.visible:
			continue
		var skel := mi.get_node_or_null(mi.skeleton) as Skeleton3D
		if skel == null or mi.skin == null:
			var aabb := mi.global_transform * mi.get_aabb()
			lowest = minf(lowest, aabb.position.y)
			continue
		var skin := mi.skin
		var mats: Array[Transform3D] = []
		for b in skin.get_bind_count():
			var bone := skin.get_bind_bone(b)
			if bone < 0:
				bone = skel.find_bone(skin.get_bind_name(b))
			mats.append(skel.global_transform * skel.get_bone_global_pose(maxi(bone, 0)) * skin.get_bind_pose(b))
		for s in mi.mesh.get_surface_count():
			var arrays := mi.mesh.surface_get_arrays(s)
			var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
			var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
			var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
			if bones.is_empty():
				continue
			var per := bones.size() / verts.size()
			for v in verts.size():
				var p := Vector3.ZERO
				for k in per:
					var w := weights[v * per + k]
					if w > 0.0:
						p += (mats[bones[v * per + k]] * verts[v]) * w
				lowest = minf(lowest, p.y)
	return lowest


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var heroes: Array = Array(args) if args.size() > 0 else HEROES
	for hero: String in heroes:
		root.get_node("MatchSettings").set("hero", hero)
		change_scene_to_file("res://src/levels/hub/hub.tscn")
		for i in 40:
			await physics_frame
		var player := current_scene.get("player") as CharacterBody3D
		var visual := player.get_node("Body/Model") as Node3D
		var idle := INF
		for i in 30:
			await physics_frame
			if i % 10 == 0:
				idle = minf(idle, lowest_point(visual))
		var run_low := INF
		var run_high := -INF
		for i in 60:
			player.submit_frame(InputFrame.make(0, Vector2(0, -1), player.pivot.rotation.y, 0))
			await physics_frame
			if i > 20 and i % 4 == 0:
				var low := lowest_point(visual) - player.global_position.y
				run_low = minf(run_low, low)
				run_high = maxf(run_high, low)
		print("PIEDS %s repos min=%.3f course min=%.3f max=%.3f sol=%.3f" % [hero, idle - player.global_position.y,
			run_low, run_high, player.global_position.y])
	quit()
