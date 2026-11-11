extends SceneTree
## Bake des clips Quaternius sans déplacement horizontal, depuis les deux GLB Standard.
## godot --headless --script tools/art/bake_roster_motion.gd -- <UAL1_Standard.glb> <UAL2_Standard.glb>

const FIRST := ["Idle_Loop", "Walk_Loop", "Jog_Fwd_Loop", "Sprint_Loop", "Jump_Start", "Jump_Loop", "Crouch_Idle_Loop",
	"Roll", "Hit_Chest", "Death01", "Punch_Jab", "Punch_Cross", "Spell_Simple_Enter",
	"Spell_Simple_Shoot", "Sword_Attack"]
const SECOND := ["Idle_Shield_Loop", "Idle_FoldArms_Loop", "Shield_Dash", "Shield_OneShot",
	"OverhandThrow", "Melee_Hook", "Sword_Regular_A", "Sword_Regular_B", "Sword_Regular_C",
	"Sword_Heavy_Combo", "Sword_Dash", "NinjaJump_Start", "Slide_Start", "Walk_Carry_Loop"]
const BRECHE := ["Idle_Shield_Loop", "Walk_Loop", "Walk_Carry_Loop", "Punch_Jab", "Punch_Cross",
	"Shield_OneShot", "Shield_Dash", "Jump_Start", "Jump_Loop", "OverhandThrow", "Hit_Chest", "Death01"]
const FACING := Quaternion(Vector3.UP, PI)
const JOINTS := {
	"ArmL": ["upperarm_l", "lowerarm_l", "hand_l"],
	"ArmR": ["upperarm_r", "lowerarm_r", "hand_r"],
	"LegL": ["thigh_l", "calf_l", "foot_l", "ball_l"],
	"LegR": ["thigh_r", "calf_r", "foot_r", "ball_r"],
}
const FANTASSIN := {
	"pelvis": "Hips", "spine_01": "Spine", "spine_02": "Spine1", "spine_03": "Spine2",
	"neck_01": "Neck", "Head": "Head",
	"clavicle_l": "LeftShoulder", "upperarm_l": "LeftArm", "lowerarm_l": "LeftForeArm",
	"hand_l": "LeftHand", "thigh_l": "LeftUpLeg", "calf_l": "LeftLeg", "foot_l": "LeftFoot",
	"clavicle_r": "RightShoulder", "upperarm_r": "RightArm", "lowerarm_r": "RightForeArm",
	"hand_r": "RightHand", "thigh_r": "RightUpLeg", "calf_r": "RightLeg", "foot_r": "RightFoot",
}

var _library := AnimationLibrary.new()
var _fantassin := AnimationLibrary.new()
var _breche := AnimationLibrary.new()


func _initialize() -> void:
	call_deferred("_bake")


func _bake() -> void:
	var paths := OS.get_cmdline_user_args()
	if paths.size() != 2:
		push_error("Fournir les deux GLB Standard Quaternius, versions sans root motion.")
		quit(1)
		return
	for i in paths.size():
		var state := GLTFState.new()
		var document := GLTFDocument.new()
		if document.append_from_file(paths[i], state) != OK:
			quit(1)
			return
		var source := document.generate_scene(state)
		root.add_child(source)
		var rig := source.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
		var playback := source.find_children("*", "AnimationPlayer", true, false)[0] as AnimationPlayer
		for label: String in FIRST if i == 0 else SECOND:
			var clip := playback.get_animation(label)
			if clip == null:
				quit(1)
				return
			playback.play(label)
			_library.add_animation(label, _adapt(rig, playback, clip, label))
			if label in BRECHE:
				_bake_skeleton(rig, playback, label, label, "chr_breche_rig.glb", "", _breche, true)
		if i == 0:
			_bake_skeleton(rig, playback, "Spell_Simple_Shoot", "ultimate",
				"chr_fantassin_anim.glb", "mixamorig_", _fantassin, false)
		source.free()
	var error := ResourceSaver.save(_library, "res://assets/animations/roster_quaternius.res")
	if error == OK:
		error = ResourceSaver.save(_fantassin, "res://assets/animations/fantassin_quaternius.res")
	if error == OK:
		error = ResourceSaver.save(_breche, "res://assets/animations/breche_quaternius.res")
	print("Clips adaptés : ", _library.get_animation_list().size(), " + ",
		_fantassin.get_animation_list().size(), " + ", _breche.get_animation_list().size())
	quit(error)


func _rotation_track(clip: Animation, path: String) -> int:
	var track := clip.add_track(Animation.TYPE_ROTATION_3D)
	clip.track_set_path(track, NodePath(path))
	return track


func _adapt(rig: Skeleton3D, playback: AnimationPlayer, source: Animation, label: String) -> Animation:
	var clip := Animation.new()
	clip.length = source.length
	if label.ends_with("_Loop"):
		clip.loop_mode = Animation.LOOP_LINEAR
	var torso := _rotation_track(clip, "Motion/Torso")
	var head := _rotation_track(clip, "Motion/Torso/Head")
	var root_y := clip.add_track(Animation.TYPE_POSITION_3D)
	clip.track_set_path(root_y, ^"Motion")
	var indices := {}
	var rest_corrections := {}
	for part: String in JOINTS:
		var path := "Motion/Torso/" + part if part.begins_with("Arm") else "Motion/" + part
		var bones: Array = JOINTS[part]
		var tracks: Array[int] = [_rotation_track(clip, path), _rotation_track(clip, path + "/Joint")]
		if part.begins_with("Leg"):
			tracks.append(_rotation_track(clip, path + "/Joint/Ankle"))
		indices[part] = tracks
		var corrections: Array[Quaternion] = []
		for i in tracks.size():
			var bone := rig.get_bone_global_rest(rig.find_bone(bones[i]))
			var child := rig.get_bone_global_rest(rig.find_bone(bones[i + 1]))
			var reference := Vector3.FORWARD if i == 2 else Vector3.DOWN
			corrections.append(Quaternion(reference, (FACING * (child.origin - bone.origin)).normalized()))
		rest_corrections[part] = corrections
	var pelvis := rig.find_bone("pelvis")
	var floor_height := rig.get_bone_global_rest(pelvis).origin.y
	var sample_count := maxi(1, ceili(clip.length * 24.0))
	for frame in sample_count + 1:
		var time := clip.length * float(frame) / sample_count
		playback.seek(time, true)
		var chest := _facing_delta(rig, "spine_03")
		var skull := _facing_delta(rig, "Head")
		clip.rotation_track_insert_key(torso, time, chest)
		clip.rotation_track_insert_key(head, time, chest.inverse() * skull)
		var height := rig.get_bone_global_pose(pelvis).origin.y - floor_height
		clip.position_track_insert_key(root_y, time, Vector3(0, clampf(height, -0.86, 0.34), 0))
		for part: String in JOINTS:
			var parent := chest if part.begins_with("Arm") else Quaternion.IDENTITY
			for i in indices[part].size():
				var desired: Quaternion = _facing_delta(rig, JOINTS[part][i]) * rest_corrections[part][i]
				clip.rotation_track_insert_key(indices[part][i], time, (parent.inverse() * desired).normalized())
				parent = desired
	return clip


func _delta(rig: Skeleton3D, bone: int) -> Quaternion:
	var rest := rig.get_bone_global_rest(bone).basis.get_rotation_quaternion()
	var pose := rig.get_bone_global_pose(bone).basis.orthonormalized().get_rotation_quaternion()
	return (pose * rest.inverse()).normalized()


func _facing_delta(rig: Skeleton3D, bone_name: String) -> Quaternion:
	return FACING * _delta(rig, rig.find_bone(bone_name)) * FACING.inverse()


func _bake_skeleton(source: Skeleton3D, playback: AnimationPlayer, label: String, output: String,
		model_file: String, prefix: String, library: AnimationLibrary, use_height: bool) -> void:
	var model := (load("res://assets/models/characters/" + model_file) as PackedScene).instantiate()
	root.add_child(model)
	var target := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var to_source := target.global_basis.orthonormalized().get_rotation_quaternion()
	var clip := Animation.new()
	clip.length = playback.get_animation(label).length
	if label.ends_with("_Loop"):
		clip.loop_mode = Animation.LOOP_LINEAR
	var mappings := {}
	var tracks := {}
	for source_name: String in FANTASSIN:
		var target_name := prefix + str(FANTASSIN[source_name])
		var bone := target.find_bone(target_name)
		if bone >= 0:
			mappings[bone] = source.find_bone(source_name)
			tracks[bone] = _rotation_track(clip, str(model.get_path_to(target)) + ":" + target_name)
	var height_track := -1
	var hips := target.find_bone(prefix + "Hips")
	var pelvis := source.find_bone("pelvis")
	if use_height:
		height_track = clip.add_track(Animation.TYPE_POSITION_3D)
		clip.track_set_path(height_track, NodePath(str(model.get_path_to(target)) + ":" + prefix + "Hips"))
	playback.play(label)
	var sample_count := maxi(1, ceili(clip.length * 24.0))
	for frame in sample_count + 1:
		var time := clip.length * float(frame) / sample_count
		playback.seek(time, true)
		if height_track >= 0:
			var height := source.get_bone_global_pose(pelvis).origin.y - source.get_bone_global_rest(pelvis).origin.y
			var offset := to_source.inverse() * Vector3(0, clampf(height, -0.85, 0.34), 0)
			clip.position_track_insert_key(height_track, time, target.get_bone_rest(hips).origin + offset)
		var poses: Array[Quaternion] = []
		for bone in target.get_bone_count():
			var parent := target.get_bone_parent(bone)
			var parent_pose := poses[parent] if parent >= 0 else Quaternion.IDENTITY
			var rest := target.get_bone_rest(bone).basis.get_rotation_quaternion()
			var pose := parent_pose * rest
			if mappings.has(bone):
				var global_rest := target.get_bone_global_rest(bone).basis.get_rotation_quaternion()
				pose = to_source.inverse() * _delta(source, mappings[bone]) * to_source * global_rest
				clip.rotation_track_insert_key(tracks[bone], time, (parent_pose.inverse() * pose).normalized())
			poses.append(pose)
	library.add_animation(output, clip)
	model.free()
