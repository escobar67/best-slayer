extends "res://tools/art/fabriquer_kit_heros.gd"
## Course de Brèche (2026-12-30, « les pieds ne glissent plus »). Jusque-là elle avançait à 5,9 m/s sur `Walk_Loop`,
## une marche faite pour 1,1 m/s : même accélérée 1,65 fois, ses pieds glissaient d'environ 4 m/s. Ce script recible la
## foulée `Jog_Fwd_Loop` (UAL de Quaternius, CC0, déjà cuite sur le squelette Tripo du Fantassin) sur Brèche, la pose
## au sol image par image, puis refabrique la course en garde, le démarrage et l'arrêt de course à partir d'elle. Les autres clips de
## `breche_tripo_kit.res` ne sont pas touchés.
##   godot --headless --path . -s res://tools/art/fabriquer_course_breche.gd

const RigRetarget := preload("res://src/gameplay/player/rig_retarget.gd")
const DONOR_SCENE := "res://assets/models/characters/chr_fantassin_tripo.tscn"
const DONOR_LIB := "res://assets/animations/fantassin_tripo_ual.res"
const DONOR_CLIP := "Jog_Fwd_Loop"


func _run() -> void:
	_cfg = (HEROES["breche"] as Dictionary).duplicate(true)
	_model = (load(str(_cfg.scene)) as PackedScene).instantiate() as Node3D
	root.add_child(_model)
	await process_frame
	_sk = _model.find_child("Skeleton3D", true, false) as Skeleton3D
	_ap = _model.find_child("RosterMotion", true, false) as AnimationPlayer
	if _ap == null:
		_ap = _model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	_sk_path = str(_ap.get_node(_ap.root_node).get_path_to(_sk))
	_hips = _sk.find_bone("mixamorig_Hips")
	_up = (_sk.global_basis.orthonormalized().inverse() * Vector3.UP).normalized()
	var foot := _sk.get_bone_global_rest(_sk.find_bone("mixamorig_LeftFoot")).origin
	var toe := _sk.get_bone_global_rest(_sk.find_bone("mixamorig_LeftToeBase")).origin
	_fwd = (toe - foot - _up * (toe - foot).dot(_up)).normalized()
	var lib := load(str(_cfg.out)) as AnimationLibrary
	var run := await _retarget_run()
	for piece: String in ["run", "guard_run", "run_start", "run_stop"]:
		if lib.has_animation(piece):
			lib.remove_animation(piece)
	lib.add_animation("run", run)
	var tmp := AnimationLibrary.new()
	tmp.add_animation("run", run)
	_ap.add_animation_library("course", tmp)
	_cfg["run"] = "course/run"
	lib.add_animation("run_start", _run_start())
	lib.add_animation("run_stop", _run_stop())
	lib.add_animation("guard_run", _guard_run())
	var err := ResourceSaver.save(lib, str(_cfg.out))
	print("écrit ", _cfg.out, " err=", err)
	quit(err)


## Course en garde : jambes et bassin de la course, buste, tête et bras de `Idle_Shield_Loop` (les remparts restent levés).
## Remplace `Walk_Carry_Loop`, une marche à 0,7 m/s jouée à plus de 4 m/s.
func _guard_run() -> Animation:
	var length := _ap.get_animation("course/run").length
	var made := _new_anim(length)
	var frames := roundi(length * FPS)
	var guard := _sample("Idle_Shield_Loop", 0.0)
	for f in frames + 1:
		var pose := _sample("course/run", length * f / frames)
		for b in _sk.get_bone_count():
			var n := _sk.get_bone_name(b)
			if b != _hips and not (n.contains("Leg") or n.contains("Foot") or n.contains("Toe")):
				(pose[0] as Array)[b] = (guard[0] as Array)[b]
		_key(made, length * f / frames, pose)
	(made[0] as Animation).loop_mode = Animation.LOOP_LINEAR
	return made[0]


## Foulée du Fantassin rejouée os par os sur Brèche ; la hanche garde son rebond (à l'échelle de la jambe) et chaque
## image est remontée si la semelle passe sous le sol.
func _retarget_run() -> Animation:
	var donor := (load(DONOR_SCENE) as PackedScene).instantiate() as Node3D
	donor.position = Vector3(20.0, 0.0, 0.0)
	donor.basis = Basis.IDENTITY
	root.add_child(donor)
	await process_frame
	var d_sk := donor.find_child("Skeleton3D", true, false) as Skeleton3D
	var d_ap := donor.find_child("AnimationPlayer", true, false) as AnimationPlayer
	d_ap.add_animation_library("don", load(DONOR_LIB) as AnimationLibrary)
	# Même orientation pour les deux squelettes : on compare le sens cheville → orteils au repos
	donor.rotation.y = _facing(_sk) - _facing(d_sk)
	d_ap.stop()
	d_sk.reset_bone_poses()
	_ap.stop()
	_sk.reset_bone_poses()
	var retarget := RigRetarget.new(d_sk, _sk)
	var d_hips := d_sk.find_bone("mixamorig_Hips")
	var d_rest := (d_sk.global_transform * d_sk.get_bone_global_rest(d_hips)).origin
	var n_rest := (_sk.global_transform * _sk.get_bone_global_rest(_hips)).origin
	var ratio := n_rest.y / d_rest.y
	var src := d_ap.get_animation("don/" + DONOR_CLIP)
	var made := _new_anim(src.length)
	var frames := roundi(src.length * FPS)
	d_ap.play("don/" + DONOR_CLIP)
	for f in frames + 1:
		var t := src.length * f / frames
		d_ap.seek(fmod(t, src.length) if f < frames else 0.0, true)
		d_ap.pause()
		retarget.apply()
		var hip := (d_sk.global_transform * d_sk.get_bone_global_pose(d_hips)).origin
		var world := n_rest + (hip - d_rest) * ratio
		_sk.set_bone_pose_position(_hips, _sk.global_transform.affine_inverse() * world)
		var rots: Array[Quaternion] = []
		for b in _sk.get_bone_count():
			rots.append(_sk.get_bone_pose_rotation(b))
		_key(made, t, [rots, _sk.get_bone_pose_position(_hips)])
	(made[0] as Animation).loop_mode = Animation.LOOP_LINEAR
	print("course : %.3f s, %d images, jambe ×%.3f" % [src.length, frames + 1, ratio])
	donor.queue_free()
	return made[0]


static func _facing(sk: Skeleton3D) -> float:
	var a := (sk.global_transform * sk.get_bone_global_rest(sk.find_bone("mixamorig_LeftFoot"))).origin
	var b := (sk.global_transform * sk.get_bone_global_rest(sk.find_bone("mixamorig_LeftToeBase"))).origin
	return atan2(b.x - a.x, b.z - a.z)
