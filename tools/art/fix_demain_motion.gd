extends SceneTree
## Corrige les clips de Demain-9 (assets/animations/demain_9_motion.res, produits par bake_demain_9_motion.gd).
## godot --headless --path . -s res://tools/art/fix_demain_motion.gd
##
## Défauts vus image par image (production/qa/evidence/heros-demain_9-planche*-avant-2026-11-14.png) :
##  - « kick_jab » : le buste part en arrière, elle paraît en déséquilibre -> bassin et colonne gardent JAB_SPINE_SHARE
##    de leur rotation autour du repos ;
##  - « kick_drop » (attaque plongeante) : debout, presque immobile -> remplacé par le coup de talon descendant
##    (« kick_heel » décalé : la jambe est haute au départ et frappe le sol vers 0,38 du clip, moment que
##    roster_animator.gd > _on_demain_land rejoue à l'atterrissage) ;
##  - « Crouch_Idle_Loop » (charge de l'ultime) : accroupie au ras du sol -> descente du bassin réduite (CROUCH_SHARE) ;
##  - « Slide_Start », « Crouch_Idle_Loop » et d'autres clips : pieds sous le sol (le bassin du prototype descend plus
##    bas que celui de Demain-9) -> à chaque image, le bassin remonte juste assez pour que le pied le plus bas ne passe
##    pas sous le sol (jamais l'inverse : les sauts restent des sauts).
## La bibliothèque corrigée porte la métadonnée « corrige_2026_11_14 » : le script ne la corrige pas deux fois
## (relancer bake_demain_9_motion.gd pour repartir des clips d'origine).

const MOTION := "res://assets/animations/demain_9_motion.res"
const MODEL := "res://assets/models/characters/chr_demain_9.tscn"
const SPINE := ["Hips", "Spine", "Spine1", "Spine2"]
const JAB_SPINE_SHARE := 0.45
const CROUCH_SHARE := 0.6
## kick_drop(t) = kick_heel(DROP_START + DROP_SPAN * t)
const DROP_START := 0.3
const DROP_SPAN := 0.8
const FEET := [["LeftToeBase", "LeftFoot"], ["RightToeBase", "RightFoot"]]

var _skeleton: Skeleton3D
var _player: AnimationPlayer


func _initialize() -> void:
	call_deferred("_fix")


func _fix() -> void:
	var library := load(MOTION) as AnimationLibrary
	if library.has_meta("corrige_2026_11_14"):
		print("Demain-9 : clips déjà corrigés")
		quit(0)
		return
	library.set_meta("corrige_2026_11_14", true)
	var model := (load(MODEL) as PackedScene).instantiate() as Node3D
	root.add_child(model)
	_skeleton = model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	_player = model.get_node("Rig/RosterMotion") as AnimationPlayer
	_scale_rotation(library.get_animation("kick_jab"), SPINE, JAB_SPINE_SHARE)
	_scale_height(library.get_animation("Crouch_Idle_Loop"), CROUCH_SHARE)
	library.add_animation("kick_drop", _shifted(library.get_animation("kick_heel")))
	var lifted := 0
	for clip_name in library.get_animation_list():
		lifted += _keep_feet_above_floor(library.get_animation(clip_name), str(clip_name))
	print("Demain-9 : kick_jab redressé, kick_drop refait, accroupi relevé, ", lifted, " images remontées au sol")
	model.free()
	quit(ResourceSaver.save(library, MOTION))


func _bone_of(clip: Animation, track: int) -> String:
	return str(clip.track_get_path(track).get_concatenated_subnames())


func _scale_rotation(clip: Animation, bones: Array, share: float) -> void:
	for track in clip.get_track_count():
		var bone := _bone_of(clip, track)
		if clip.track_get_type(track) != Animation.TYPE_ROTATION_3D or not bone in bones:
			continue
		var rest := _skeleton.get_bone_rest(_skeleton.find_bone(bone)).basis.get_rotation_quaternion()
		for key in clip.track_get_key_count(track):
			var motion := rest.inverse() * (clip.track_get_key_value(track, key) as Quaternion)
			clip.track_set_key_value(track, key, (rest * Quaternion.IDENTITY.slerp(motion, share)).normalized())


func _hips_track(clip: Animation) -> int:
	for track in clip.get_track_count():
		if clip.track_get_type(track) == Animation.TYPE_POSITION_3D and _bone_of(clip, track) == "Hips":
			return track
	return -1


func _scale_height(clip: Animation, share: float) -> void:
	var track := _hips_track(clip)
	var rest := _skeleton.get_bone_rest(_skeleton.find_bone("Hips")).origin
	for key in clip.track_get_key_count(track):
		var value: Vector3 = clip.track_get_key_value(track, key)
		clip.track_set_key_value(track, key, rest + (value - rest) * share)


func _shifted(source: Animation) -> Animation:
	var clip := Animation.new()
	clip.length = source.length
	var samples := 60
	for track in source.get_track_count():
		var copy := clip.add_track(source.track_get_type(track))
		clip.track_set_path(copy, source.track_get_path(track))
		for i in samples + 1:
			var t := float(i) / samples * clip.length
			var at := minf(source.length, (DROP_START + DROP_SPAN * t / clip.length) * source.length)
			if source.track_get_type(track) == Animation.TYPE_ROTATION_3D:
				clip.rotation_track_insert_key(copy, t, source.rotation_track_interpolate(track, at))
			elif source.track_get_type(track) == Animation.TYPE_POSITION_3D:
				clip.position_track_insert_key(copy, t, source.position_track_interpolate(track, at))
	return clip


func _foot_height(foot: Array) -> float:
	for bone_name: String in foot:
		var bone := _skeleton.find_bone(bone_name)
		if bone >= 0:
			return (_skeleton.global_transform * _skeleton.get_bone_global_pose(bone)).origin.y
	return INF


func _rest_foot_height(foot: Array) -> float:
	for bone_name: String in foot:
		var bone := _skeleton.find_bone(bone_name)
		if bone >= 0:
			return (_skeleton.global_transform * _skeleton.get_bone_global_rest(bone)).origin.y
	return INF


func _keep_feet_above_floor(clip: Animation, clip_name: String) -> int:
	var track := _hips_track(clip)
	if track < 0:
		return 0
	var floor_height := minf(_rest_foot_height(FEET[0]), _rest_foot_height(FEET[1]))
	var up := (_skeleton.global_transform.basis.inverse() * Vector3.UP)
	var library := _player.get_animation_library("")
	if library.has_animation("__probe"):
		library.remove_animation("__probe")
	library.add_animation("__probe", clip)
	_player.play("__probe")
	var raised := 0
	var corrections := []
	for key in clip.track_get_key_count(track):
		_player.seek(clip.track_get_key_time(track, key), true)
		var lowest := minf(_foot_height(FEET[0]), _foot_height(FEET[1]))
		corrections.append(maxf(0.0, floor_height - lowest))
	_player.stop()
	library.remove_animation("__probe")
	for key in corrections.size():
		if corrections[key] > 0.002:
			var value: Vector3 = clip.track_get_key_value(track, key)
			clip.track_set_key_value(track, key, value + up * corrections[key])
			raised += 1
	if raised > 0:
		print("  ", clip_name, " : ", raised, " images remontées (max ", snappedf(corrections.max(), 0.001), " m)")
	return raised
