extends GdUnitTestSuite
## Couvre : GDD Héros & compétences (présentation des héros) — Chantier 1 du 2026-11-14 : les modèles animés des
## héros ne prennent plus de poses aberrantes. Verrouille : Sévère au repos a les bras le long du corps (plus d'air
## de T-pose), ses épines suivent le buste, chaque héros garde les clips appelés par le code, et les clips corrigés
## de Brèche et de Demain-9 restent dans des angles d'articulation humains.

const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const RosterAnimator := preload("res://src/gameplay/player/roster_animator.gd")
## Écart maximal du bras à la verticale au repos et en lévitation (degrés).
const ARM_FROM_VERTICAL_MAX := 30.0


func _model(hero: String) -> Node3D:
	var model := (Roster.MODELS[hero] as PackedScene).instantiate() as Node3D
	add_child(model)
	return auto_free(model)


func _playback(model: Node3D) -> AnimationPlayer:
	var player := model.get_node_or_null("Rig/RosterMotion") as AnimationPlayer
	if player == null:
		player = model.get_node("Rig").find_child("AnimationPlayer", true, false) as AnimationPlayer
	return player


func _skeleton(model: Node3D) -> Skeleton3D:
	return model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D


## Os nommé comme sur les anciens squelettes ; les modèles Tripo (2026-12-07) le préfixent « mixamorig_ ».
func _bone(skeleton: Skeleton3D, bone: String) -> int:
	var b := skeleton.find_bone(bone)
	if b < 0:
		b = skeleton.find_bone("mixamorig_" + bone)
	assert_int(b).override_failure_message("os absent : " + bone).is_greater_equal(0)
	return b


func _bone_world(skeleton: Skeleton3D, bone: String) -> Vector3:
	return (skeleton.global_transform * skeleton.get_bone_global_pose(_bone(skeleton, bone))).origin


func _pose_at(player: AnimationPlayer, clip: String, time: float) -> void:
	player.play(clip)
	player.seek(time, true)
	player.advance(0.0)


func test_severe_rest_and_levitation_hang_arms_close_to_vertical() -> void:
	var model := _model("severe")
	var player := _playback(model)
	var skeleton := _skeleton(model)
	for clip in ["Idle", "Float", "Hover"]:
		var length := player.get_animation(clip).length
		for step in 4:
			_pose_at(player, clip, length * float(step) / 4.0)
			for side in ["Left", "Right"]:
				var arm := _bone_world(skeleton, side + "ForeArm") - _bone_world(skeleton, side + "Arm")
				var angle := rad_to_deg(arm.angle_to(Vector3.DOWN))
				assert_float(angle).override_failure_message(
					"%s, %s %.2fs : bras à %.0f° de la verticale" % [clip, side, player.current_animation_position, angle]
				).is_less(ARM_FROM_VERTICAL_MAX)


func test_severe_spines_follow_the_spine2_bone() -> void:
	# Épines de l'ancien modèle (le modèle Tripo du 2026-12-07 porte les siennes, peintes sur la tête)
	var model := auto_free((load(Roster.LEGACY_MODELS["severe"]) as PackedScene).instantiate()) as Node3D
	add_child(model)
	var player := _playback(model)
	var skeleton := _skeleton(model)
	var spines := model.find_child("Epines", true, false) as Node3D
	assert_object(spines).is_not_null()
	var attachment := spines.get_parent() as BoneAttachment3D
	assert_object(attachment).is_not_null()
	assert_str(attachment.bone_name).is_equal("Spine2")
	# Le buste penche pendant la couronne : les épines gardent la même place par rapport à l'os.
	_pose_at(player, "Idle", 0.0)
	# l'attache se recale à la mise à jour du squelette : sans cet appel elle restait sur la pose de repos du GLB,
	# ce qui ne se voyait pas tant que le repos animé était identique à la pose de repos (avant le 2026-11-15)
	attachment.on_skeleton_update()
	var chest := skeleton.global_transform * skeleton.get_bone_global_pose(skeleton.find_bone("Spine2"))
	var offset := chest.affine_inverse() * spines.global_transform
	_pose_at(player, "Crown", player.get_animation("Crown").length * 0.25)
	attachment.on_skeleton_update()
	var bent := skeleton.global_transform * skeleton.get_bone_global_pose(skeleton.find_bone("Spine2"))
	assert_float(bent.basis.get_rotation_quaternion().angle_to(chest.basis.get_rotation_quaternion())).is_greater(0.1)
	var follow := bent.affine_inverse() * spines.global_transform
	assert_float(follow.origin.distance_to(offset.origin)).is_less(0.01)


func test_breche_neck_and_head_never_tilt_beyond_the_cap() -> void:
	# tools/art/fix_breche_motion.gd plafonne la bascule du cou et de la tête (avant : tête renversée vers le ciel)
	var model := _model("breche")
	var player := _playback(model)
	var skeleton := _skeleton(model)
	for clip_name in player.get_animation_list():
		var clip := player.get_animation(clip_name)
		for track in clip.get_track_count():
			var bone := str(clip.track_get_path(track).get_concatenated_subnames())
			if clip.track_get_type(track) != Animation.TYPE_ROTATION_3D or not bone in ["Neck", "Head"]:
				continue
			var rest := skeleton.get_bone_rest(skeleton.find_bone(bone)).basis.get_rotation_quaternion()
			for key in clip.track_get_key_count(track):
				var tilt := rad_to_deg((rest.inverse() * clip.track_get_key_value(track, key)).get_angle())
				assert_float(tilt).override_failure_message("%s, %s : %.0f°" % [clip_name, bone, tilt]).is_less(23.0)


func test_breche_stays_upright_when_guarding_on_the_move_and_when_hit() -> void:
	# fix_breche_motion.gd > TORSO_FROM_HIPS : le buste ne suit plus toute la bascule du bassin (regard vers le ciel)
	var model := _model("breche")
	var player := _playback(model)
	var skeleton := _skeleton(model)
	for clip in ["Walk_Carry_Loop", "Hit_Chest"]:
		var length := player.get_animation(clip).length
		for step in 6:
			_pose_at(player, clip, length * float(step) / 6.0)
			var torso := _bone_world(skeleton, "Neck") - _bone_world(skeleton, "Hips")
			var lean := rad_to_deg(torso.angle_to(Vector3.UP))
			assert_float(lean).override_failure_message("%s %.2fs : buste à %.0f° de la verticale" % [
				clip, length * float(step) / 6.0, lean]).is_less(15.0)


func _lowest_foot(skeleton: Skeleton3D, rest := false) -> float:
	var lowest := INF
	for names in [["LeftToeBase", "LeftFoot"], ["RightToeBase", "RightFoot"]]:
		for bone_name: String in names:
			var bone := skeleton.find_bone(bone_name)
			if bone < 0:
				bone = skeleton.find_bone("mixamorig_" + bone_name)   # modèle Tripo (2026-12-07)
			if bone >= 0:
				var pose := skeleton.get_bone_global_rest(bone) if rest else skeleton.get_bone_global_pose(bone)
				lowest = minf(lowest, (skeleton.global_transform * pose).origin.y)
				break
	return lowest


func test_demain_feet_never_sink_below_the_floor() -> void:
	# tools/art/fix_demain_motion.gd remonte le bassin quand un pied passerait sous le sol (glissade, accroupi…)
	var model := _model("demain_9")
	var player := _playback(model)
	var skeleton := _skeleton(model)
	var floor_height := _lowest_foot(skeleton, true)
	for clip_name in player.get_animation_list():
		var length := player.get_animation(clip_name).length
		for step in 9:
			_pose_at(player, clip_name, length * float(step) / 8.0)
			var lowest := _lowest_foot(skeleton)
			assert_float(lowest).override_failure_message("%s %.2fs : pied à %.3f m sous le sol" % [
				clip_name, length * float(step) / 8.0, floor_height - lowest]).is_greater(floor_height - 0.01)


func test_demain_drop_kick_raises_a_leg() -> void:
	# kick_drop (attaque plongeante) était une pose debout presque immobile
	var model := _model("demain_9")
	var player := _playback(model)
	var skeleton := _skeleton(model)
	var highest := 0.0
	for step in 11:
		_pose_at(player, "kick_drop", player.get_animation("kick_drop").length * float(step) / 10.0)
		for side in ["Left", "Right"]:
			var thigh := _bone_world(skeleton, side + "Leg") - _bone_world(skeleton, side + "UpLeg")
			highest = maxf(highest, rad_to_deg(thigh.angle_to(Vector3.DOWN)))
	assert_float(highest).is_greater(45.0)


func test_each_roster_hero_keeps_the_clips_its_animator_plays() -> void:
	for hero: String in RosterAnimator.PROFILES:
		var model := _model(hero)
		var player := _playback(model)
		var profile: Dictionary = RosterAnimator.PROFILES[hero]
		var clips: Array = [profile.idle, profile.run, profile.dash, profile.jump, profile.plunge, profile.skill,
			profile.charge, profile.ultimate, "Hit_Chest", "Death01"]
		clips.append_array(profile.combo)
		for key in ["air", "land"]:
			if profile.has(key):
				clips.append(profile[key])
		for clip: String in clips:
			assert_bool(player.has_animation(clip)).override_failure_message(
				"%s : clip « %s » absent" % [hero, clip]).is_true()
