extends GdUnitTestSuite
## Couvre : retour de Juan David du 2026-12-12 (« quand il charge ses attaques, l'Astrarix s'enfonce dans le sol », puis
## « le Crapaud aussi, ils sont plusieurs ») ; règle des fins de mort (design/art/squelettes-boss-tripo.md : jamais de
## corps sous le sol). Pour chaque boss Tripo branché, chaque clip est échantillonné et le point le plus bas du maillage
## déformé, à l'échelle du jeu (`bosses.json > <boss> > model`), ne passe pas sous le sol de plus de TOLERANCE_M.
## Avant la correction, la première image de chaque clip reprenait la pose du clip cuit avant lui
## (`tools/blender/anime_boss_tripo.py`) : jusqu'à 3,3 m sous le sol au début des charges.

const BOSSES := ["astrarique", "mere_crachat", "grand_recycleur", "contremaitre"]
const SAMPLES := 12
const TOLERANCE_M := 0.12   # un pied ou un ventre qui effleure le sol (SINK_TOLERANCE du script × échelle)
const VERTEX_STEP := 5


func _model_cfg(boss: String) -> Dictionary:
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/bosses.json"))
	var bosses: Dictionary = data.get("bosses", data)
	return bosses[boss]["model"]


func _lowest(mi: MeshInstance3D) -> float:
	var skel := mi.get_node_or_null(mi.skeleton) as Skeleton3D
	var skin := mi.skin
	var low := INF
	for s in mi.mesh.get_surface_count():
		var arr := mi.mesh.surface_get_arrays(s)
		var verts: PackedVector3Array = arr[Mesh.ARRAY_VERTEX]
		if skel == null or skin == null or arr[Mesh.ARRAY_BONES] == null:
			for i in range(0, verts.size(), VERTEX_STEP):
				low = minf(low, (mi.global_transform * verts[i]).y)
			continue
		var bones: PackedInt32Array = arr[Mesh.ARRAY_BONES]
		var weights: PackedFloat32Array = arr[Mesh.ARRAY_WEIGHTS]
		var per := bones.size() / verts.size()
		var mats: Array[Transform3D] = []
		for bi in skin.get_bind_count():
			var bone := skin.get_bind_bone(bi)
			if bone < 0:
				bone = skel.find_bone(skin.get_bind_name(bi))
			mats.append(skel.global_transform * skel.get_bone_global_pose(bone) * skin.get_bind_pose(bi))
		for i in range(0, verts.size(), VERTEX_STEP):
			var p := Vector3.ZERO
			for j in per:
				var w := weights[i * per + j]
				if w > 0.0:
					p += (mats[bones[i * per + j]] * verts[i]) * w
			low = minf(low, p.y)
	return low


func test_aucun_clip_de_boss_ne_passe_sous_le_sol() -> void:
	var sinking: Array[String] = []
	for boss: String in BOSSES:
		var cfg := _model_cfg(boss)
		var model := (load(str(cfg["scene"])) as PackedScene).instantiate() as Node3D
		var holder := auto_free(Node3D.new()) as Node3D
		add_child(holder)
		holder.add_child(model)
		model.rotation.y = PI
		model.scale = Vector3.ONE * float(cfg.get("scale", 2.0))
		model.position.y = float(cfg.get("offset_y", 0.0))
		var player := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		assert_object(player).override_failure_message("%s : pas d'AnimationPlayer" % boss).is_not_null()
		var meshes := model.find_children("*", "MeshInstance3D", true, false)
		for clip: String in player.get_animation_list():
			var length := player.get_animation(clip).length
			var worst := INF
			var worst_t := 0.0
			for k in SAMPLES + 1:
				var t := length * float(k) / float(SAMPLES)
				player.play(clip)
				player.seek(t, true)
				for mi: MeshInstance3D in meshes:
					var low := _lowest(mi)
					if low < worst:
						worst = low
						worst_t = t
			if worst < -TOLERANCE_M:
				sinking.append("%s/%s %.2f m à %.2f s" % [boss, clip, worst, worst_t])
	assert_array(sinking).override_failure_message("Clips qui s'enfoncent dans le sol : %s" % [sinking]).is_empty()
