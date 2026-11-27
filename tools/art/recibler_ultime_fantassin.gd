extends SceneTree
## Recible les clips de `assets/animations/fantassin_quaternius.res` (ultime « Tempête de ferraille », cuit par
## `bake_roster_motion.gd` sur l'ANCIEN squelette du Fantassin) vers le squelette v22 (2026-11-27). Même méthode que
## `tools/art/fantassin_glb_jeu.py` : par os, repère du squelette, G_nouveau = D * A * G_repos_nouveau avec
## D = G_ancien * G_repos_ancien^-1 et A = arc entre les directions de l'os au repos (ancien / nouveau).
## À lancer UNE fois après l'installation du GLB v22 (l'ancien GLB est lu dans `legacy/`) :
## godot --headless --path . -s tools/art/recibler_ultime_fantassin.gd

const LIB := "res://assets/animations/fantassin_quaternius.res"
const OLD := "res://assets/models/characters/legacy/chr_fantassin_anim.glb"
const NEW := "res://assets/models/characters/chr_fantassin_anim.glb"
const AIM := {"Hips": "Spine", "Spine": "Spine1", "Spine1": "Spine2", "Spine2": "Neck", "Neck": "Head",
	"Head": "HeadTop_End", "LeftShoulder": "LeftArm", "LeftArm": "LeftForeArm", "LeftForeArm": "LeftHand",
	"LeftHand": "LeftHandIndex1", "RightShoulder": "RightArm", "RightArm": "RightForeArm",
	"RightForeArm": "RightHand", "RightHand": "RightHandIndex1", "LeftUpLeg": "LeftLeg", "LeftLeg": "LeftFoot",
	"LeftFoot": "LeftToeBase", "LeftToeBase": "LeftToe_End", "RightUpLeg": "RightLeg", "RightLeg": "RightFoot",
	"RightFoot": "RightToeBase", "RightToeBase": "RightToe_End"}


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var state := GLTFState.new()
	var doc := GLTFDocument.new()
	if doc.append_from_file(ProjectSettings.globalize_path(OLD), state) != OK:
		push_error("ancien GLB introuvable : " + OLD)
		quit(1)
		return
	var old_root := doc.generate_scene(state)
	root.add_child(old_root)
	var old := old_root.find_child("Skeleton3D", true, false) as Skeleton3D
	var new_root := (load(NEW) as PackedScene).instantiate()
	root.add_child(new_root)
	var nsk := new_root.find_child("Skeleton3D", true, false) as Skeleton3D
	var lib := load(LIB) as AnimationLibrary
	var out := AnimationLibrary.new()
	for clip_name in lib.get_animation_list():
		out.add_animation(clip_name, _retarget(lib.get_animation(clip_name), old, nsk))
	var err := ResourceSaver.save(out, LIB)
	print("reciblé : ", lib.get_animation_list(), " -> ", LIB, " err=", err)
	quit(err)


func _align(old: Skeleton3D, nsk: Skeleton3D, bone: String) -> Quaternion:
	var short := bone.trim_prefix("mixamorig_")
	if not AIM.has(short):
		return Quaternion.IDENTITY
	var child := "mixamorig_" + str(AIM[short])
	var vo := (old.get_bone_global_rest(old.find_bone(child)).origin - old.get_bone_global_rest(old.find_bone(bone)).origin).normalized()
	var vn := (nsk.get_bone_global_rest(nsk.find_bone(child)).origin - nsk.get_bone_global_rest(nsk.find_bone(bone)).origin).normalized()
	return Quaternion(vn, vo)


## Même correction que `fantassin_glb_jeu.py` : rotation constante (repère de la main) qui ramène l'axe de la lame
## v22 (+Y du nœud `Epee`) sur la direction de l'ancienne lame.
func _hand_fix(old: Skeleton3D, nsk: Skeleton3D, old_rest: Array[Quaternion], new_rest: Array[Quaternion],
		a: Quaternion) -> Quaternion:
	var ob := old.find_bone("mixamorig_RightHand")
	var nb := nsk.find_bone("mixamorig_RightHand")
	var c := old_rest[ob].inverse() * a * new_rest[nb]
	var e_old := (old.find_child("Epee", true, false) as Node3D).quaternion
	var e_new := (nsk.find_child("Epee", true, false) as Node3D).quaternion
	return Quaternion(e_new * Vector3.UP, c.inverse() * e_old * Vector3.UP)


func _globals(sk: Skeleton3D, locals: Array[Quaternion]) -> Array[Quaternion]:
	var g: Array[Quaternion] = []
	g.resize(sk.get_bone_count())
	var done: Array[bool] = []
	done.resize(sk.get_bone_count())
	for b in sk.get_bone_count():
		_global(sk, locals, b, g, done)
	return g


func _global(sk: Skeleton3D, locals: Array[Quaternion], b: int, g: Array[Quaternion], done: Array[bool]) -> Quaternion:
	if done[b]:
		return g[b]
	var p := sk.get_bone_parent(b)
	g[b] = (_global(sk, locals, p, g, done) * locals[b] if p >= 0 else locals[b]).normalized()
	done[b] = true
	return g[b]


func _rest_locals(sk: Skeleton3D) -> Array[Quaternion]:
	var l: Array[Quaternion] = []
	for b in sk.get_bone_count():
		l.append(sk.get_bone_rest(b).basis.get_rotation_quaternion())
	return l


func _retarget(src: Animation, old: Skeleton3D, nsk: Skeleton3D) -> Animation:
	var anim := src.duplicate(true) as Animation
	var old_rest := _globals(old, _rest_locals(old))
	var new_rest_l := _rest_locals(nsk)
	var new_rest := _globals(nsk, new_rest_l)
	# os suivis : nom -> piste
	var tracks := {}
	for t in src.get_track_count():
		if src.track_get_type(t) == Animation.TYPE_ROTATION_3D:
			tracks[str(src.track_get_path(t)).get_slice(":", 1)] = t
	var align := {}
	for bone: String in tracks:
		align[bone] = _align(old, nsk, bone)
	var k_hand := _hand_fix(old, nsk, old_rest, new_rest, align.get("mixamorig_RightHand", Quaternion.IDENTITY))
	var t0: int = tracks.values()[0]
	for k in src.track_get_key_count(t0):
		var time := src.track_get_key_time(t0, k)
		var ol := _rest_locals(old)
		for bone: String in tracks:
			ol[old.find_bone(bone)] = src.rotation_track_interpolate(tracks[bone], time)
		var og := _globals(old, ol)
		var nl := new_rest_l.duplicate()
		var ng: Array[Quaternion] = []
		ng.resize(nsk.get_bone_count())
		var done: Array[bool] = []
		done.resize(nsk.get_bone_count())
		for b in nsk.get_bone_count():   # parents d'abord (ordre glTF de Godot), sinon on recalcule
			var bone := nsk.get_bone_name(b)
			var p := nsk.get_bone_parent(b)
			var gp := _global(nsk, nl, p, ng, done) if p >= 0 else Quaternion.IDENTITY
			if tracks.has(bone):
				var ob := old.find_bone(bone)
				var g: Quaternion = og[ob] * old_rest[ob].inverse() * align[bone] * new_rest[b]
				if bone == "mixamorig_RightHand":
					g = g * k_hand
				nl[b] = (gp.inverse() * g).normalized()
				anim.track_set_key_value(tracks[bone], k, nl[b])
			ng[b] = (gp * nl[b]).normalized()
			done[b] = true
	return anim
