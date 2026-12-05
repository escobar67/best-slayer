extends SceneTree
## Recible des clips de la Universal Animation Library de Quaternius (CC0, squelette Rigify « DEF-* » de la copie
## glTF `AnimationLibrary_Godot_Standard.gltf`) sur le squelette de Sévère (15 os, T-pose, os sans rotation de repos).
## Prototype « banque d'animations pro » du 2026-12-03 : remplace les clips écrits à la main (`severe_motion.py`) pour
## le haut du corps. Même méthode que `recibler_ual_fantassin.gd` : par os, repère du modèle,
## G_cible = D * A * G_repos_cible, D = G_source * G_repos_source^-1, A = arc entre les directions de l'os au repos.
## Sévère n'a pas de jambes (robe) : cuisses, tibias et pieds de la source sont ignorés, `Robe1`/`Robe2` restent au
## repos. Le bassin ne se déplace que pour les clips de `MOVE_PELVIS` (la lévitation est placée par `roster_animator`).
## godot --headless --path . -s tools/art/recibler_ual_severe.gd -- <UAL.gltf> <sortie.res> <clip> [<clip>…]
## Un clip peut s'écrire `source:mode:nom` (2026-12-05, retours de Juan David) :
## - `mirror` : clip en miroir, la main gauche fait ce que faisait la droite (lancers alternés gauche, droite) ;
## - `burst` (`burst_left`) : clip rendu symétrique, les deux bras font le geste du bras droit (gauche), buste et
##   bassin face à l'avant (explosion finale du combo) ;
## Le buste n'est penché qu'à `SPINE_PITCH` de la source, et cou et tête restent droits (`UPRIGHT`) : sur Sévère (cou
## long, col haut) la pose de la source avançait le visage devant le col.
## Le fichier téléchargé n'est que LU (glTF : données, aucun code). Il reste hors dépôt.

const TARGET := "res://assets/models/characters/chr_severe_rig.glb"
const MAP := {
	"DEF-hips": "Hips", "DEF-spine.001": "Spine", "DEF-spine.003": "Spine2", "DEF-neck": "Neck", "DEF-head": "Head",
	"DEF-shoulder.L": "LeftShoulder", "DEF-upper_arm.L": "LeftArm", "DEF-forearm.L": "LeftForeArm",
	"DEF-hand.L": "LeftHand",
	"DEF-shoulder.R": "RightShoulder", "DEF-upper_arm.R": "RightArm", "DEF-forearm.R": "RightForeArm",
	"DEF-hand.R": "RightHand",
}
## Enfant qui donne la direction de l'os au repos (source, cible). Bassin, buste, cou et tête sont droits dans les
## deux squelettes : pas d'alignement. La main reprend l'alignement de l'avant-bras (Sévère n'a pas de doigts).
const AIM := {
	"DEF-shoulder.L": ["DEF-upper_arm.L", "LeftArm"], "DEF-upper_arm.L": ["DEF-forearm.L", "LeftForeArm"],
	"DEF-forearm.L": ["DEF-hand.L", "LeftHand"],
	"DEF-shoulder.R": ["DEF-upper_arm.R", "RightArm"], "DEF-upper_arm.R": ["DEF-forearm.R", "RightForeArm"],
	"DEF-forearm.R": ["DEF-hand.R", "RightHand"],
}
const HAND_FROM := {"DEF-hand.L": "DEF-forearm.L", "DEF-hand.R": "DEF-forearm.R"}
## Clips dont le déplacement du bassin est gardé (chute de la mort). Les autres : bassin fixe, rotation seule.
const MOVE_PELVIS := ["Death01"]
const FPS := 30.0
## Part de l'inclinaison avant / arrière de la source gardée sur `Spine2` (le regard de la tête reste celui de la source).
const SPINE_PITCH := 0.35
## Cou et tête (2026-12-05, retour de Juan David « le visage est avancé ») : orientation monde de la source, mais
## inclinaison avant / arrière et de côté réduite à cette part (0 = droit). Le regard (lacet) reste celui de la source.
const UPRIGHT := {"Neck": 0.0, "Head": 0.25}


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() < 3:
		push_error("usage : -- <UAL.gltf> <sortie.res> <clip>…")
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
	var src_player := src_root.find_children("*", "AnimationPlayer", true, false)[0] as AnimationPlayer
	var tgt_root := (load(TARGET) as PackedScene).instantiate() as Node3D
	root.add_child(tgt_root)
	var tgt := tgt_root.find_child("Skeleton3D", true, false) as Skeleton3D
	var tgt_player := tgt_root.find_child("AnimationPlayer", true, false) as AnimationPlayer
	var sk_path := str(tgt_player.get_node(tgt_player.root_node).get_path_to(tgt))
	var out := AnimationLibrary.new()
	if ResourceLoader.exists(args[1]):
		out = (load(args[1]) as AnimationLibrary).duplicate(true)
	for i in range(2, args.size()):
		var spec := args[i].split(":")
		var clip := spec[0]
		var mode := spec[1] if spec.size() > 1 else ""
		var out_name := spec[2] if spec.size() > 2 else clip
		if not src_player.has_animation(clip):
			print("absent : ", clip)
			continue
		out.add_animation(out_name, _retarget(src, src_player, clip, tgt, sk_path, mode))
		print("reciblé : ", clip, " -> ", out_name)
	out.set_meta("source", "Quaternius Universal Animation Library (Standard), CC0 1.0")
	var err := ResourceSaver.save(out, args[1])
	print("-> ", args[1], " err=", err)
	quit(err)


func _gq(sk: Skeleton3D, b: int, rest: bool) -> Quaternion:
	var t := sk.global_transform * (sk.get_bone_global_rest(b) if rest else sk.get_bone_global_pose(b))
	return t.basis.orthonormalized().get_rotation_quaternion()


func _gp(sk: Skeleton3D, b: int, rest: bool) -> Vector3:
	return (sk.global_transform * (sk.get_bone_global_rest(b) if rest else sk.get_bone_global_pose(b))).origin


func _dir(sk: Skeleton3D, from: String, to: String) -> Vector3:
	return (_gp(sk, sk.find_bone(to), true) - _gp(sk, sk.find_bone(from), true)).normalized()


## Miroir par le plan x = 0 (bras gauche de Sévère en +X) : R' = M R M, M = diag(-1, 1, 1).
func _mirror(q: Quaternion) -> Quaternion:
	return Quaternion(q.x, -q.y, -q.z, q.w)


func _other_side(tgt: Skeleton3D, b: int) -> int:
	var n := tgt.get_bone_name(b)
	if n.begins_with("Left"):
		return tgt.find_bone("Right" + n.substr(4))
	if n.begins_with("Right"):
		return tgt.find_bone("Left" + n.substr(5))
	return b


func _apply_mode(tgt: Skeleton3D, g: Dictionary, mode: String) -> Dictionary:
	if mode == "":
		return g
	var out := {}
	for b: int in g:
		var o := _other_side(tgt, b)
		var n := tgt.get_bone_name(b)
		match mode:
			"mirror":
				if g.has(o):
					out[b] = _mirror(g[o])
			"burst", "burst_left":
				var copy := "Left" if mode == "burst" else "Right"
				if n.begins_with(copy) and g.has(o):
					out[b] = _mirror(g[o])
				elif n.begins_with("Left") or n.begins_with("Right"):
					out[b] = g[b]
				else:
					out[b] = (g[b] as Quaternion).slerp(_mirror(g[b]), 0.5)
			_:
				out[b] = g[b]
	return out


func _retarget(src: Skeleton3D, sp: AnimationPlayer, clip: String, tgt: Skeleton3D, sk_path: String, mode := "") -> Animation:
	var a := sp.get_animation(clip)
	# Les deux squelettes regardent +Z (orteils de la source en +Z, bras gauche de Sévère en +X).
	var tb := {}
	var align := {}
	for s: String in MAP:
		var t := tgt.find_bone(str(MAP[s]))
		if t < 0 or src.find_bone(s) < 0:
			continue
		tb[s] = t
		var key: String = HAND_FROM.get(s, s)
		if AIM.has(key):
			align[s] = Quaternion(_dir(tgt, str(MAP[key]), str(AIM[key][1])), _dir(src, key, str(AIM[key][0])))
		else:
			align[s] = Quaternion.IDENTITY
	var pelvis := src.find_bone("DEF-hips")
	var hips := tgt.find_bone("Hips")
	var scale := _gp(tgt, hips, true).y / _gp(src, pelvis, true).y
	var rest_pelvis := _gp(src, pelvis, true)
	var anim := Animation.new()
	anim.length = a.length
	anim.loop_mode = Animation.LOOP_LINEAR if clip.ends_with("_Loop") else Animation.LOOP_NONE
	var pos_track := anim.add_track(Animation.TYPE_POSITION_3D)
	anim.track_set_path(pos_track, NodePath(sk_path + ":Hips"))
	var rot_tracks := {}
	for b in tgt.get_bone_count():
		var rt := anim.add_track(Animation.TYPE_ROTATION_3D)
		anim.track_set_path(rt, NodePath(sk_path + ":" + tgt.get_bone_name(b)))
		rot_tracks[b] = rt
	var frames := maxi(1, roundi(a.length * FPS))
	sp.play(clip)
	for f in frames + 1:
		var time := a.length * float(f) / frames
		sp.seek(time, true)
		var g := {}
		for s: String in tb:
			var sb := src.find_bone(s)
			var d := _gq(src, sb, false) * _gq(src, sb, true).inverse()
			g[tb[s]] = d * align[s] * _gq(tgt, tb[s], true)
		g = _apply_mode(tgt, g, mode)
		for b: String in UPRIGHT:   # cou et tête droits : la source les penche en avant, le visage sortait du col
			var ib := tgt.find_bone(b)
			if g.has(ib):
				var e := Basis(g[ib] as Quaternion).get_euler()
				g[ib] = Basis.from_euler(Vector3(e.x * float(UPRIGHT[b]), e.y, e.z * float(UPRIGHT[b]))).get_rotation_quaternion()
		var gl := {}
		for b in tgt.get_bone_count():
			var p := tgt.get_bone_parent(b)
			var gp: Quaternion = gl[p] if p >= 0 else tgt.global_transform.basis.orthonormalized().get_rotation_quaternion()
			var local: Quaternion
			if g.has(b):
				local = (gp.inverse() * (g[b] as Quaternion)).normalized()
				if tgt.get_bone_name(b) == "Spine2":
					var e := Basis(local).get_euler()
					e.x *= SPINE_PITCH
					local = Basis.from_euler(e).get_rotation_quaternion()
			else:   # robe : repos
				local = tgt.get_bone_rest(b).basis.get_rotation_quaternion()
			gl[b] = (gp * local).normalized()
			anim.rotation_track_insert_key(rot_tracks[b], time, local)
		var off := Vector3.ZERO
		if clip in MOVE_PELVIS:
			off = (_gp(src, pelvis, false) - rest_pelvis) * scale
			if mode == "mirror":
				off.x = -off.x
		var hp := tgt.global_transform * tgt.get_bone_global_rest(hips).origin + off
		anim.position_track_insert_key(pos_track, time, tgt.global_transform.affine_inverse() * hp)
	return anim
