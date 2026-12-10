extends SceneTree
## Recible des clips de la Universal Animation Library de Quaternius (CC0, squelette « mannequin » : pelvis,
## spine_01…, upperarm_r…) sur le squelette Mixamo du Fantassin v22 (2026-11-27, chantier « idle avec prestance »).
## Même méthode que `recibler_ultime_fantassin.gd` : par os, repère du modèle, G_cible = D * A * G_repos_cible avec
## D = G_source * G_repos_source^-1 et A = arc entre les directions de l'os au repos (source / cible). Doigts et main
## droite fermée : non animés (la main v22 est fermée au repos). Bassin : hauteur et écart mis à l'échelle des jambes.
## godot --headless --path . -s tools/art/recibler_ual_fantassin.gd -- <UAL.glb ou .gltf> <sortie.res> <clip> [<clip>…]
## Le fichier téléchargé n'est que LU (glTF : données, aucun code).
## Un clip peut s'écrire `source=nom` (renommé dans la bibliothèque de sortie). Les clips sont rendus sur place : le
## déplacement horizontal de l'os `root` (« root motion » des coups de la UAL 2 : la racine avance jusqu'à 3,7 m ; un
## clip qui ne l'anime pas garde la valeur du clip précédent) est retiré du bassin, le jeu déplace déjà le héros
## (audit AAA 2026-12-09, constat 9).
## `--cible=<scène>` (premier argument, facultatif) : autre squelette Mixamo cible, par exemple le modèle Tripo d'un
## héros du roster (`res://assets/models/characters/chr_breche_tripo.tscn`, os préfixés « mixamorig_ ») ; les pistes
## sont écrites par rapport à la racine de son lecteur (`Rig/RosterMotion`). Défaut : ancien squelette du Fantassin.
##   godot --headless --path . -s tools/art/recibler_ual_fantassin.gd -- --cible=res://…/chr_breche_tripo.tscn \
##     <UAL.glb> <sortie.res> Push_Loop Melee_Hook

const TARGET := "res://assets/models/characters/chr_fantassin_anim.glb"
const MAP := {
	"pelvis": "Hips", "spine_01": "Spine", "spine_02": "Spine1", "spine_03": "Spine2", "neck_01": "Neck", "Head": "Head",
	"clavicle_l": "LeftShoulder", "upperarm_l": "LeftArm", "lowerarm_l": "LeftForeArm", "hand_l": "LeftHand",
	"clavicle_r": "RightShoulder", "upperarm_r": "RightArm", "lowerarm_r": "RightForeArm", "hand_r": "RightHand",
	"thigh_l": "LeftUpLeg", "calf_l": "LeftLeg", "foot_l": "LeftFoot", "ball_l": "LeftToeBase",
	"thigh_r": "RightUpLeg", "calf_r": "RightLeg", "foot_r": "RightFoot", "ball_r": "RightToeBase",
}
## Enfant qui donne la direction de l'os (source, cible)
const AIM := {"pelvis": ["spine_01", "Spine"], "spine_01": ["spine_02", "Spine1"], "spine_02": ["spine_03", "Spine2"],
	"spine_03": ["neck_01", "Neck"], "neck_01": ["Head", "Head"], "clavicle_l": ["upperarm_l", "LeftArm"],
	"upperarm_l": ["lowerarm_l", "LeftForeArm"], "lowerarm_l": ["hand_l", "LeftHand"],
	"clavicle_r": ["upperarm_r", "RightArm"], "upperarm_r": ["lowerarm_r", "RightForeArm"],
	"lowerarm_r": ["hand_r", "RightHand"], "thigh_l": ["calf_l", "LeftLeg"], "calf_l": ["foot_l", "LeftFoot"],
	"foot_l": ["ball_l", "LeftToeBase"], "thigh_r": ["calf_r", "RightLeg"], "calf_r": ["foot_r", "RightFoot"],
	"foot_r": ["ball_r", "RightToeBase"]}
const FPS := 30.0
## Copie glTF « Godot Standard » de la UAL (2026-12-07) : os Rigify (DEF-hips, DEF-spine.001…) au lieu du mannequin.
const RIGIFY := {"pelvis": "DEF-hips", "spine_01": "DEF-spine.001", "spine_02": "DEF-spine.002",
	"spine_03": "DEF-spine.003", "neck_01": "DEF-neck", "Head": "DEF-head", "clavicle_l": "DEF-shoulder.L",
	"upperarm_l": "DEF-upper_arm.L", "lowerarm_l": "DEF-forearm.L", "hand_l": "DEF-hand.L",
	"clavicle_r": "DEF-shoulder.R", "upperarm_r": "DEF-upper_arm.R", "lowerarm_r": "DEF-forearm.R",
	"hand_r": "DEF-hand.R", "thigh_l": "DEF-thigh.L", "calf_l": "DEF-shin.L", "foot_l": "DEF-foot.L",
	"ball_l": "DEF-toe.L", "thigh_r": "DEF-thigh.R", "calf_r": "DEF-shin.R", "foot_r": "DEF-foot.R",
	"ball_r": "DEF-toe.R"}
## Noms de la source : mannequin (vide) ou Rigify (RIGIFY), choisi à la lecture.
var _alias := {}


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var target := TARGET
	if not args.is_empty() and args[0].begins_with("--cible="):
		target = args[0].trim_prefix("--cible=")
		args = args.slice(1)
	if args.size() < 3:
		push_error("usage : -- <UAL.glb> <sortie.res> <clip>…")
		quit(1)
		return
	var state := GLTFState.new()
	var doc := GLTFDocument.new()
	if doc.append_from_file(args[0], state) != OK:
		quit(1)
		return
	var src_root := doc.generate_scene(state) as Node3D
	root.add_child(src_root)
	var src := src_root.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	if src.find_bone("pelvis") < 0 and src.find_bone("DEF-hips") >= 0:
		_alias = RIGIFY
	var src_player := src_root.find_children("*", "AnimationPlayer", true, false)[0] as AnimationPlayer
	var tgt_root := (load(target) as PackedScene).instantiate() as Node3D
	root.add_child(tgt_root)
	var tgt := tgt_root.find_child("Skeleton3D", true, false) as Skeleton3D
	var tgt_player := tgt_root.find_child("RosterMotion", true, false) as AnimationPlayer
	if tgt_player == null:
		tgt_player = tgt_root.find_child("AnimationPlayer", true, false) as AnimationPlayer
	var sk_path := str(tgt_player.get_node(tgt_player.root_node).get_path_to(tgt))
	var out := AnimationLibrary.new()
	if ResourceLoader.exists(args[1]):
		out = (load(args[1]) as AnimationLibrary).duplicate(true)
	for i in range(2, args.size()):
		var spec := args[i].split("=")
		var clip := spec[0]
		var dst := spec[1] if spec.size() > 1 else clip
		if not src_player.has_animation(clip):
			print("absent : ", clip)
			continue
		out.add_animation(dst, _retarget(src, src_player, clip, tgt, sk_path))
		print("reciblé : ", clip, " -> ", dst)
	var err := ResourceSaver.save(out, args[1])
	print("-> ", args[1], " err=", err)
	quit(err)


## Os de la source sous son nom mannequin (traduit en Rigify si besoin).
func _sb(sk: Skeleton3D, bone: String) -> int:
	return sk.find_bone(str(_alias.get(bone, bone)))


func _gq(sk: Skeleton3D, b: int, rest: bool) -> Quaternion:
	var t := sk.global_transform * (sk.get_bone_global_rest(b) if rest else sk.get_bone_global_pose(b))
	return t.basis.orthonormalized().get_rotation_quaternion()


func _gp(sk: Skeleton3D, b: int, rest: bool) -> Vector3:
	return sk.global_transform * (sk.get_bone_global_rest(b) if rest else sk.get_bone_global_pose(b)).origin


func _forward(sk: Skeleton3D, foot: String, toe: String) -> Vector3:
	var d := _gp(sk, sk.find_bone(toe), true) - _gp(sk, sk.find_bone(foot), true)
	d.y = 0.0
	return d.normalized()


func _retarget(src: Skeleton3D, sp: AnimationPlayer, clip: String, tgt: Skeleton3D, sk_path: String) -> Animation:
	var a := sp.get_animation(clip)
	# Orientation : la source peut regarder ailleurs que la cible
	var src_fwd := _forward(src, str(_alias.get("foot_l", "foot_l")), str(_alias.get("ball_l", "ball_l")))
	var tgt_fwd := _forward(tgt, "mixamorig_LeftFoot", "mixamorig_LeftToeBase")
	var face := Quaternion(src_fwd, tgt_fwd)
	if src_fwd.dot(tgt_fwd) < -0.999:
		# Sens opposés : l'arc entre deux vecteurs opposés n'a pas d'axe défini (le modèle se retrouvait la tête en
		# bas, Demain-9) ; demi-tour autour de la verticale
		face = Quaternion(Vector3.UP, PI)
	var tb := {}
	var align := {}
	for s: String in MAP:
		var t := tgt.find_bone("mixamorig_" + str(MAP[s]))
		var sb := _sb(src, s)
		if t < 0 or sb < 0:
			continue
		tb[s] = t
		if AIM.has(s):
			var vs := face * (_gp(src, _sb(src, AIM[s][0]), true) - _gp(src, sb, true)).normalized()
			var vt := (_gp(tgt, tgt.find_bone("mixamorig_" + str(AIM[s][1])), true) - _gp(tgt, t, true)).normalized()
			align[s] = Quaternion(vt, vs)
		else:
			align[s] = Quaternion.IDENTITY
	var leg_s := _gp(src, _sb(src, "pelvis"), true).y - _gp(src, _sb(src, "foot_l"), true).y
	var leg_t := _gp(tgt, tgt.find_bone("mixamorig_Hips"), true).y - _gp(tgt, tgt.find_bone("mixamorig_LeftFoot"), true).y
	var scale := leg_t / leg_s
	var anim := Animation.new()
	anim.length = a.length
	anim.loop_mode = Animation.LOOP_LINEAR if clip.ends_with("_Loop") else Animation.LOOP_NONE
	var hips := tgt.find_bone("mixamorig_Hips")
	var pos_track := anim.add_track(Animation.TYPE_POSITION_3D)
	anim.track_set_path(pos_track, NodePath(sk_path + ":mixamorig_Hips"))
	var rot_tracks := {}
	for b in tgt.get_bone_count():
		var rt := anim.add_track(Animation.TYPE_ROTATION_3D)
		anim.track_set_path(rt, NodePath(sk_path + ":" + tgt.get_bone_name(b)))
		rot_tracks[b] = rt
	var tgt_inv := tgt.global_transform.basis.orthonormalized().get_rotation_quaternion().inverse()
	var tgt_xf_inv := tgt.global_transform.affine_inverse()
	var pelvis := _sb(src, "pelvis")
	var rest_pelvis := _gp(src, pelvis, true)
	var src_root := src.find_bone("root")
	var frames := maxi(1, roundi(a.length * FPS))
	sp.play(clip)
	for f in frames + 1:
		var time := a.length * float(f) / frames
		sp.seek(time, true)
		var g := {}
		for s: String in tb:
			var sb := _sb(src, s)
			var d := face * _gq(src, sb, false) * _gq(src, sb, true).inverse() * face.inverse()
			g[tb[s]] = d * align[s] * _gq(tgt, tb[s], true)
		# Globales de la cible : os mappés imposés, les autres suivent leur parent au repos
		var gl := {}
		for b in tgt.get_bone_count():
			var p := tgt.get_bone_parent(b)
			var gp: Quaternion = gl[p] if p >= 0 else tgt.global_transform.basis.orthonormalized().get_rotation_quaternion()
			var local: Quaternion
			if g.has(b):   # doigts, orteils, cape, épaulière : repos
				local = (gp.inverse() * (g[b] as Quaternion)).normalized()
			else:
				local = tgt.get_bone_rest(b).basis.get_rotation_quaternion()
			gl[b] = (gp * local).normalized()
			anim.rotation_track_insert_key(rot_tracks[b], time, local)
		var off := face * (_gp(src, pelvis, false) - rest_pelvis) * scale
		if src_root >= 0:   # sur place : la racine qui avance n'entraîne plus le bassin
			var drift := face * (_gp(src, src_root, false) - _gp(src, src_root, true)) * scale
			off -= Vector3(drift.x, 0.0, drift.z)
		var hp := tgt.global_transform * tgt.get_bone_global_rest(hips).origin + off
		var parent_xf := tgt.global_transform   # les hanches sont la racine du squelette
		anim.position_track_insert_key(pos_track, time, parent_xf.affine_inverse() * hp)
	return anim
