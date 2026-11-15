extends SceneTree
## Adapte les animations du prototype au squelette de la version texturée.

const Motions := preload("res://assets/animations/roster_quaternius.res")
const Kicks := preload("res://src/gameplay/player/demain_kicks.gd")
const RIG := "res://assets/models/characters/chr_demain_9_rig.glb"
const OUTPUT := "res://assets/animations/demain_9_motion.res"
const BASE_CLIPS := ["Idle_Loop", "Idle_FoldArms_Loop", "Sprint_Loop", "Slide_Start", "NinjaJump_Start",
	"Jump_Loop", "Crouch_Idle_Loop", "Hit_Chest", "Death01"]
const MIXAMO := {
	"kick_jab": ["quick_kick", 0.55],
	"kick_hook": ["side_kick", 0.533333],
	"kick_heel": ["high_kick", 0.666667],
	"kick_skate": ["after_dash", 0.733333],
	"kick_mma": ["mma_kick", 0.533333],
	"flip_jump": ["flip_kick", 0.716667],
}
const FACING := Quaternion(Vector3.UP, PI)
const BONE_PATHS := {
	"Hips": "Motion/Torso", "Spine": "Motion/Torso", "Spine2": "Motion/Torso",
	"Neck": "Motion/Torso/Head", "Head": "Motion/Torso/Head",
	"LeftArm": "Motion/Torso/ArmL", "LeftForeArm": "Motion/Torso/ArmL/Joint",
	"RightArm": "Motion/Torso/ArmR", "RightForeArm": "Motion/Torso/ArmR/Joint",
	"LeftUpLeg": "Motion/LegL", "LeftLeg": "Motion/LegL/Joint", "LeftFoot": "Motion/LegL/Joint/Ankle",
	"RightUpLeg": "Motion/LegR", "RightLeg": "Motion/LegR/Joint", "RightFoot": "Motion/LegR/Joint/Ankle",
}
const TIP_BONES := {
	"LeftArm": "LeftForeArm", "LeftForeArm": "LeftHand",
	"RightArm": "RightForeArm", "RightForeArm": "RightHand",
	"LeftUpLeg": "LeftLeg", "LeftLeg": "LeftFoot",
	"RightUpLeg": "RightLeg", "RightLeg": "RightFoot",
}
const SPINE_WEIGHT := {"Hips": 0.22, "Spine": 0.50, "Neck": 0.72}


func _initialize() -> void:
	call_deferred("_bake")


func _bake() -> void:
	var model := (load(RIG) as PackedScene).instantiate() as Node3D
	root.add_child(model)
	var skeleton := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var library := AnimationLibrary.new()
	for label: String in BASE_CLIPS:
		library.add_animation(label, _transfer(model, skeleton, Motions.get_animation(label)))
	var kicks := Kicks.library()
	for label in kicks.get_animation_list():
		if not MIXAMO.has("kick_" + label):
			library.add_animation("kick_" + label, _transfer(model, skeleton, kicks.get_animation(label)))
	for label: String in MIXAMO:
		var input: Array = MIXAMO[label]
		var source := (load("res://assets/models/characters/source/mixamo/demain_9/%s.fbx" % input[0]) as PackedScene).instantiate()
		root.add_child(source)
		library.add_animation(label, _mixamo(model, skeleton, source, float(input[1]), label == "flip_jump"))
		source.free()
	print("Demain-9 : ", library.get_animation_list().size(), " clips adaptés")
	quit(ResourceSaver.save(library, OUTPUT))


func _transfer(model: Node3D, skeleton: Skeleton3D, source: Animation) -> Animation:
	var clip := Animation.new()
	clip.length = source.length
	clip.loop_mode = source.loop_mode
	var path := str(model.get_path_to(skeleton))
	var tracks := {}
	var corrections := {}
	var rig_to_game := FACING * skeleton.global_basis.orthonormalized().get_rotation_quaternion()
	for index in skeleton.get_bone_count():
		var bone := skeleton.get_bone_name(index)
		if not BONE_PATHS.has(bone):
			continue
		var track := clip.add_track(Animation.TYPE_ROTATION_3D)
		clip.track_set_path(track, NodePath(path + ":" + bone))
		tracks[index] = track
		if TIP_BONES.has(bone):
			var rest := skeleton.get_bone_global_rest(index).origin
			var tip := skeleton.get_bone_global_rest(skeleton.find_bone(TIP_BONES[bone])).origin
			corrections[index] = Quaternion((rig_to_game * (tip - rest)).normalized(), Vector3.DOWN)
	var hips := skeleton.find_bone("Hips")
	var position_track := clip.add_track(Animation.TYPE_POSITION_3D)
	clip.track_set_path(position_track, NodePath(path + ":Hips"))
	var source_height := source.find_track(^"Motion", Animation.TYPE_POSITION_3D)
	var samples := maxi(1, ceili(source.length * 60.0))
	for frame in samples + 1:
		var time := float(frame) * source.length / samples
		var source_poses := {}
		for bone: String in BONE_PATHS:
			var source_path: String = BONE_PATHS[bone]
			source_poses[source_path] = _source_rotation(source, source_path, time, source_poses)
		var global_poses: Array[Quaternion] = []
		for index in skeleton.get_bone_count():
			var parent := skeleton.get_bone_parent(index)
			var parent_pose := global_poses[parent] if parent >= 0 else Quaternion.IDENTITY
			var pose := parent_pose * skeleton.get_bone_rest(index).basis.get_rotation_quaternion()
			if tracks.has(index):
				var bone := skeleton.get_bone_name(index)
				var motion: Quaternion = source_poses[BONE_PATHS[bone]]
				motion = Quaternion.IDENTITY.slerp(motion, float(SPINE_WEIGHT.get(bone, 1.0)))
				var rest := skeleton.get_bone_global_rest(index).basis.get_rotation_quaternion()
				var correction: Quaternion = corrections.get(index, Quaternion.IDENTITY)
				pose = (rig_to_game.inverse() * motion * correction * rig_to_game * rest).normalized()
				clip.rotation_track_insert_key(tracks[index], time, (parent_pose.inverse() * pose).normalized())
			global_poses.append(pose)
		var offset := Vector3.ZERO if source_height < 0 else source.position_track_interpolate(source_height, time)
		clip.position_track_insert_key(position_track, time, skeleton.get_bone_rest(hips).origin + rig_to_game.inverse() * offset)
	return clip


func _source_rotation(source: Animation, path: String, time: float, cache: Dictionary) -> Quaternion:
	if cache.has(path):
		return cache[path]
	var track := source.find_track(NodePath(path), Animation.TYPE_ROTATION_3D)
	var local := Quaternion.IDENTITY if track < 0 else source.rotation_track_interpolate(track, time)
	var parent := path.get_base_dir()
	if parent == "Motion" or parent.is_empty():
		return local
	return (_source_rotation(source, parent, time, cache) * local).normalized()


func _mixamo(model: Node3D, target: Skeleton3D, source: Node3D, contact: float, full_jump: bool) -> Animation:
	var skeleton := source.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var player := source.find_children("*", "AnimationPlayer", true, false)[0] as AnimationPlayer
	var source_clip := player.get_animation("mixamo_com")
	var start := 0.0 if full_jump else maxf(0.0, contact - 0.18)
	var finish := source_clip.length if full_jump else minf(source_clip.length, contact + 0.28)
	var clip := Animation.new()
	clip.length = finish - start if full_jump else 1.0
	var tracks := {}
	var to_target := target.global_basis.orthonormalized().get_rotation_quaternion().inverse() * skeleton.global_basis.orthonormalized().get_rotation_quaternion()
	for bone in target.get_bone_count():
		var name := target.get_bone_name(bone)
		if skeleton.find_bone("mixamorig_" + name) < 0:
			continue
		var track := clip.add_track(Animation.TYPE_ROTATION_3D)
		clip.track_set_path(track, NodePath(str(model.get_path_to(target)) + ":" + name))
		tracks[bone] = track
	var hips := target.find_bone("Hips")
	var source_hips := skeleton.find_bone("mixamorig_Hips")
	var height_track := clip.add_track(Animation.TYPE_POSITION_3D)
	clip.track_set_path(height_track, NodePath(str(model.get_path_to(target)) + ":Hips"))
	player.play("mixamo_com")
	var samples := ceili(clip.length * 60.0)
	for frame in samples + 1:
		var t := float(frame) / samples
		player.seek(lerpf(start, finish, t), true)
		var poses: Array[Quaternion] = []
		for bone in target.get_bone_count():
			var parent := target.get_bone_parent(bone)
			var parent_pose := poses[parent] if parent >= 0 else Quaternion.IDENTITY
			var pose := parent_pose * target.get_bone_rest(bone).basis.get_rotation_quaternion()
			if tracks.has(bone):
				var source_bone := skeleton.find_bone("mixamorig_" + target.get_bone_name(bone))
				var rest := skeleton.get_bone_global_rest(source_bone).basis.get_rotation_quaternion()
				var motion := skeleton.get_bone_global_pose(source_bone).basis.orthonormalized().get_rotation_quaternion() * rest.inverse()
				pose = (to_target * motion * to_target.inverse() * target.get_bone_global_rest(bone).basis.get_rotation_quaternion()).normalized()
				clip.rotation_track_insert_key(tracks[bone], clip.length * t, (parent_pose.inverse() * pose).normalized())
			poses.append(pose)
		var height := skeleton.get_bone_global_pose(source_hips).origin.y - skeleton.get_bone_global_rest(source_hips).origin.y
		clip.position_track_insert_key(height_track, clip.length * t, target.get_bone_rest(hips).origin + Vector3.UP * clampf(height, -0.55, 0.75))
	return clip
