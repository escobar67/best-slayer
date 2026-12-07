extends GdUnitTestSuite
## Couvre : refonte Tripo des héros du roster (2026-12-07, design/art/pipeline-tripo.md ; GDD Héros & compétences,
## présentation des héros). Verrouille, pour chaque héros passé sur son modèle Tripo : le modèle et ses clips cuits par
## `tools/art/cuire_heros_tripo.gd` sont branchés, il garde la taille de l'ancien modèle, aucun clip ne passe sous le
## sol, et les clips que l'animateur demande existent.

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const RosterAnimator := preload("res://src/gameplay/player/roster_animator.gd")
## Héros déjà passés sur leur modèle Tripo.
const TRIPO_HEROES := ["severe", "demain_9", "breche"]
## Hauteur au repos attendue (m) : celle de l'ancien modèle (échelle d'import mesurée par la cuisson).
const HEIGHT := {"severe": 1.980, "demain_9": 1.969, "breche": 1.914}
const HEIGHT_TOLERANCE := 0.03
## Enfoncement toléré d'un sommet sous le sol (m).
const SINK_MAX := 0.03
## Morts : couché, le tissu peint sur les cuisses (robe) passe sous le sol ; c'est le dos qui doit le toucher.
const LYING_CLIPS := ["Death01", "banque/Death01"]
const TORSO_MIN := 0.08
## Un sommet sur VERTEX_STEP suffit pour la mesure.
const VERTEX_STEP := 24


func _model(hero: String) -> Node3D:
	var model := auto_free((Roster.MODELS[hero] as PackedScene).instantiate()) as Node3D
	add_child(model)
	return model


func _skeleton(model: Node3D) -> Skeleton3D:
	return model.find_child("Skeleton3D", true, false) as Skeleton3D


func _playback(model: Node3D) -> AnimationPlayer:
	return model.get_node("Rig/RosterMotion") as AnimationPlayer


func _pose(player: AnimationPlayer, clip: String, time: float) -> void:
	player.play(clip)
	player.seek(time, true)
	player.advance(0.0)


## Hauteur monde du sommet le plus bas (ou le plus haut) des maillages à peau, skinning linéaire.
func _skin_extreme(model: Node3D, sk: Skeleton3D, top: bool) -> float:
	var best := -INF if top else INF
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if mi.skin == null:
			continue
		var mats: Array[Transform3D] = []
		for i in mi.skin.get_bind_count():
			var b := sk.find_bone(mi.skin.get_bind_name(i))
			mats.append(sk.global_transform * sk.get_bone_global_pose(b) * mi.skin.get_bind_pose(i))
		for surf in mi.mesh.get_surface_count():
			var arrays := mi.mesh.surface_get_arrays(surf)
			var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
			var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
			var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
			var per := bones.size() / verts.size()
			var v := 0
			while v < verts.size():
				var y := 0.0
				for k in per:
					var w := weights[v * per + k]
					if w > 0.0:
						y += w * (mats[bones[v * per + k]] * verts[v]).y
				best = maxf(best, y) if top else minf(best, y)
				v += VERTEX_STEP
	return best


func _bone_y(sk: Skeleton3D, bone: String) -> float:
	return (sk.global_transform * sk.get_bone_global_pose(sk.find_bone("mixamorig_" + bone))).origin.y


func test_tripo_heroes_use_their_tripo_model_with_a_mixamo_skeleton() -> void:
	for hero: String in TRIPO_HEROES:
		# Arrange / Act
		var model := _model(hero)
		# Assert
		assert_str(str(model.get_meta("rig", ""))).override_failure_message(hero).is_equal("tripo")
		var sk := _skeleton(model)
		assert_int(sk.get_bone_count()).override_failure_message(hero).is_equal(65)
		assert_int(sk.find_bone("mixamorig_Hips")).is_greater_equal(0)
		assert_object(_playback(model)).override_failure_message(hero + " : lecteur RosterMotion absent").is_not_null()


func test_tripo_heroes_keep_the_height_of_their_old_model() -> void:
	for hero: String in TRIPO_HEROES:
		var model := _model(hero)
		var sk := _skeleton(model)
		_playback(model).stop()
		sk.reset_bone_poses()
		var top := _skin_extreme(model, sk, true)
		assert_float(top).override_failure_message("%s : %.3f m au repos" % [hero, top]) \
			.is_between(float(HEIGHT[hero]) - HEIGHT_TOLERANCE, float(HEIGHT[hero]) + HEIGHT_TOLERANCE)


func test_tripo_heroes_have_every_clip_their_animator_plays() -> void:
	for hero: String in TRIPO_HEROES:
		var player := _playback(_model(hero))
		var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/%s.json" % hero))
		var profile := RosterAnimator.apply_bank(RosterAnimator.PROFILES[hero], data.get("animation_bank", {}), player)
		for key: String in profile:
			var value: Variant = profile[key]
			for clip: String in (value if value is Array else [value] if value is String else []):
				assert_bool(player.has_animation(clip)).override_failure_message("%s : clip absent %s (%s)" % [hero, clip, key]).is_true()
		for clip: String in RosterAnimator.CHARGE_CLIPS[hero] if RosterAnimator.CHARGE_CLIPS[hero] is Array else [RosterAnimator.CHARGE_CLIPS[hero]]:
			assert_bool(player.has_animation(clip)).override_failure_message("%s : clip absent %s" % [hero, clip]).is_true()
		assert_bool(player.has_animation(str(RosterAnimator.RELEASE_CLIPS[hero][0]))).is_true()


func test_no_tripo_clip_sinks_below_the_floor() -> void:
	for hero: String in TRIPO_HEROES:
		var model := _model(hero)
		var sk := _skeleton(model)
		var player := _playback(model)
		for clip: StringName in player.get_animation_list():
			var length := player.get_animation(clip).length
			for step in 4:
				_pose(player, clip, length * float(step) / 3.0)
				if str(clip) in LYING_CLIPS:
					var torso := minf(_bone_y(sk, "Hips"), minf(_bone_y(sk, "Spine2"), _bone_y(sk, "Head")))
					assert_float(torso).override_failure_message("%s %s : buste à %.3f m" % [hero, clip, torso]).is_greater(TORSO_MIN)
					continue
				var low := _skin_extreme(model, sk, false)
				assert_float(low).override_failure_message("%s %s à %d/3 : sommet à %.3f m" % [hero, clip, step, low]) \
					.is_greater(-SINK_MAX)


func test_severe_levitates_with_pointed_feet() -> void:
	# L'ancien modèle de Sévère n'avait pas de jambes : la cuisson pose les jambes Tripo en lévitation (pieds pointés).
	var model := _model("severe")
	var sk := _skeleton(model)
	var player := _playback(model)
	for clip in ["Idle", "Float", "Hover", "banque/Spell_Simple_Idle_Loop"]:
		_pose(player, clip, 0.0)
		for side in ["Left", "Right"]:
			var drop := _bone_y(sk, side + "Foot") - _bone_y(sk, side + "ToeBase")
			assert_float(drop).override_failure_message("%s : pied %s à plat (%.3f m)" % [clip, side, drop]).is_greater(0.03)


## Courses au sol (2026-12-07, « Demain-9 ne touche pas le sol ») : à chaque image, le pied le plus bas touche le sol.
const RUN_CLIPS := {"demain_9": "Sprint_Loop", "breche": "Walk_Loop"}
const FLOAT_MAX := 0.03


func test_tripo_run_clips_keep_a_foot_on_the_floor() -> void:
	for hero: String in RUN_CLIPS:
		var model := _model(hero)
		var sk := _skeleton(model)
		var player := _playback(model)
		var clip: String = RUN_CLIPS[hero]
		var length := player.get_animation(clip).length
		for step in 8:
			_pose(player, clip, length * float(step) / 8.0)
			var low := _skin_extreme(model, sk, false)
			assert_float(low).override_failure_message("%s %s à %d/8 : plus bas sommet à %.3f m" % [hero, clip, step, low]) \
				.is_less(FLOAT_MAX)


## Robe de Sévère (2026-12-07, « problèmes visuels avec les capes ») : la jupe et les grandes manches suivent le bassin
## et le rachis, pas les cuisses ni les bras (sinon la robe s'ouvre sur les jambes et la manche fait voile).
func test_severe_robe_hangs_from_the_torso_not_the_limbs() -> void:
	var model := _model("severe")
	var sk := _skeleton(model)
	var mi := model.find_children("*", "MeshInstance3D", true, false)[0] as MeshInstance3D
	var arrays := mi.mesh.surface_get_arrays(0)
	var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
	var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
	var per := bones.size() / (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size()
	var limb := 0.0
	var total := 0.0
	for i in range(0, weights.size(), per):
		for k in per:
			var name := mi.skin.get_bind_name(bones[i + k])
			if name.ends_with("UpLeg") or name.ends_with("Arm"):
				limb += weights[i + k]
			total += weights[i + k]
	# GLB brut : 50 % du poids sur cuisses, bras et avant-bras (jupe, manches) ; pans reportés au tronc : 26 %.
	assert_float(limb / total).override_failure_message("part cuisses et bras : %.2f" % (limb / total)).is_less(0.35)
	assert_int(sk.get_bone_count()).is_equal(65)
