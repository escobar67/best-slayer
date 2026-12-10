extends SceneTree
## Cuit les animations du Fantassin sur le squelette du modèle Tripo (2026-12-06, recalibrage des animations).
## Source : `chr_fantassin_anim.glb` (10 clips) + `fantassin_quaternius.res` + `fantassin_posture.res`. Chaque clip est
## échantillonné à FPS images/s, reciblé par `rig_retarget.gd` (orientation monde), puis écrit en clip natif du
## squelette Tripo (pistes de rotation de tous ses os + position de la hanche). Les pistes de l'épée (« Epee » sous
## l'attache de main droite) sont recalculées dans le repère de la main Tripo.
## Godot --headless --path . -s res://tools/art/cuire_animations_tripo.gd
## Sorties : assets/animations/fantassin_tripo{,_quaternius,_posture,_ual,_kit}.res
## `-- kit [ual…]` : ne cuit que les bibliothèques nommées (les autres fichiers restent intacts).

const RigRetarget := preload("res://src/gameplay/player/rig_retarget.gd")
const OLD := "res://assets/models/characters/chr_fantassin_anim.glb"
const NEW := "res://assets/models/characters/chr_fantassin_tripo.glb"
const FPS := 30.0
const LIBS := {
	"": "res://assets/animations/fantassin_tripo.res",
	"quaternius": "res://assets/animations/fantassin_tripo_quaternius.res",
	"posture": "res://assets/animations/fantassin_tripo_posture.res",
	"ual": "res://assets/animations/fantassin_tripo_ual.res",
	"kit": "res://assets/animations/fantassin_tripo_kit.res",
}
const SOURCES := {
	"quaternius": "res://assets/animations/fantassin_quaternius.res",
	"posture": "res://assets/animations/fantassin_posture.res",
	"ual": "res://assets/animations/fantassin_ual.res",
	## Clips dédiés aux pièces du kit et à la locomotion (audit AAA 2026-12-09, constat 9 ; UAL et UAL 2, CC0) :
	## `tools/art/recibler_ual_fantassin.gd` puis `tools/art/fabriquer_kit_fantassin.gd`.
	"kit": "res://assets/animations/fantassin_kit.res",
}
const HAND := "mixamorig_RightHand"
## Bibliothèques recalées au sol image par image : la hanche est déplacée pour que le pied le plus bas soit à la même
## hauteur, relative à son repos, que sur l'ancien modèle (les jambes Tripo n'ont pas les mêmes proportions ; sans ce
## recalage la posture flottait de 2,5 cm et l'ultime de 5 cm, mesuré par tools/qa/mesure_pieds_fantassin.gd).
const FOOT_ANCHOR := ["posture", "quaternius", "ual", "kit"]
## Bibliothèques posées au sol (pied le plus bas à sa hauteur de repos) : l'ultime Quaternius de l'ancien modèle n'a pas
## de piste de hanche et flottait déjà de 5 cm.
const FOOT_GROUND := ["quaternius"]
const FEET := ["mixamorig_LeftFoot", "mixamorig_RightFoot"]
## Clips où le corps ne doit jamais passer sous le sol (demande de Juan David, 2026-12-06 : le corps couché de la mort
## s'enfonçait d'environ 10 cm) : à chaque image, la hanche remonte si un sommet du maillage passe sous y = 0.
const NO_SINK := ["death", "Death01", "Jump_Loop", "hit_heavy", "land"]
## Un sommet sur SKIN_STEP suffit pour la mesure (72 000 sommets au total).
const SKIN_STEP := 4


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var old := (load(OLD) as PackedScene).instantiate() as Node3D
	var tripo := (load(NEW) as PackedScene).instantiate() as Node3D
	root.add_child(old)
	root.add_child(tripo)
	await process_frame
	var old_sk := old.find_child("Skeleton3D", true, false) as Skeleton3D
	var new_sk := tripo.find_child("Skeleton3D", true, false) as Skeleton3D
	var ap := old.find_child("AnimationPlayer", true, false) as AnimationPlayer
	var holder := ap.get_node(ap.root_node)
	for lib_name: String in SOURCES:
		ap.add_animation_library(lib_name, load(SOURCES[lib_name]) as AnimationLibrary)
	var old_sword := old.find_child("Epee", true, false) as Node3D
	var old_sword_path := str(holder.get_path_to(old_sword))
	var skel_path := str(tripo.get_path_to(new_sk))
	var new_sword_path := skel_path + "/" + HAND + "/Epee"
	var retarget := RigRetarget.new(old_sk, new_sk)
	# Prise de l'épée au repos, dans le repère de la main Tripo (valeur de départ pour l'attache de l'épée)
	old_sk.reset_bone_poses()
	retarget.apply()
	print("EPEE_REPOS ", _sword_in_new_hand(old_sk, new_sk, old_sword.transform))
	var only := OS.get_cmdline_user_args()
	for lib_name: String in LIBS:
		if not only.is_empty() and not (lib_name in only):
			continue
		var lib := AnimationLibrary.new()
		var src_lib := ap.get_animation_library(lib_name)
		for clip: StringName in src_lib.get_animation_list():
			var full := (lib_name + "/" + clip) if lib_name != "" else str(clip)
			var src := src_lib.get_animation(clip)
			var anim := Animation.new()
			anim.length = src.length
			anim.loop_mode = src.loop_mode
			anim.step = 1.0 / FPS
			for m: StringName in src.get_meta_list():   # moment de l'impact des clips du kit
				anim.set_meta(m, src.get_meta(m))
			var rot_tracks := PackedInt32Array()
			for b in new_sk.get_bone_count():
				var t := anim.add_track(Animation.TYPE_ROTATION_3D)
				anim.track_set_path(t, "%s:%s" % [skel_path, new_sk.get_bone_name(b)])
				rot_tracks.append(t)
			var hips_track := anim.add_track(Animation.TYPE_POSITION_3D)
			anim.track_set_path(hips_track, "%s:%s" % [skel_path, RigRetarget.HIPS])
			var has_sword := src.find_track(NodePath(old_sword_path), Animation.TYPE_ROTATION_3D) >= 0 \
				or src.find_track(NodePath(old_sword_path), Animation.TYPE_POSITION_3D) >= 0
			var sp := -1
			var sr := -1
			if has_sword:
				sp = anim.add_track(Animation.TYPE_POSITION_3D)
				anim.track_set_path(sp, new_sword_path)
				sr = anim.add_track(Animation.TYPE_ROTATION_3D)
				anim.track_set_path(sr, new_sword_path)
			var frames := int(ceil(src.length * FPS))
			ap.play(full)
			for f in frames + 1:
				var time := minf(f / FPS, src.length)
				ap.seek(time, true)
				ap.pause()
				retarget.apply()
				if lib_name in FOOT_ANCHOR:
					_anchor_feet(old_sk, new_sk, lib_name in FOOT_GROUND)
				if str(clip) in NO_SINK:
					_keep_above_ground(new_sk, tripo)
				for b in new_sk.get_bone_count():
					anim.rotation_track_insert_key(rot_tracks[b], time, new_sk.get_bone_pose_rotation(b))
				anim.position_track_insert_key(hips_track, time, new_sk.get_bone_pose_position(new_sk.find_bone(RigRetarget.HIPS)))
				if has_sword:
					var local := _sword_in_new_hand(old_sk, new_sk, old_sword.transform)
					anim.position_track_insert_key(sp, time, local.origin)
					anim.rotation_track_insert_key(sr, time, local.basis.get_rotation_quaternion())
			lib.add_animation(clip, anim)
			print("cuit ", full, " (", frames + 1, " images", ", épée" if has_sword else "", ")")
		var err := ResourceSaver.save(lib, LIBS[lib_name])
		print("écrit ", LIBS[lib_name], " err=", err)
	quit()


## Transform de l'épée dans le repère de la main droite Tripo, pour qu'elle soit au même endroit dans le monde que
## l'épée de l'ancien modèle (`sword_local` = transform de « Epee » sous l'attache de main de l'ancien squelette).
func _sword_in_new_hand(old_sk: Skeleton3D, new_sk: Skeleton3D, sword_local: Transform3D) -> Transform3D:
	var world := old_sk.global_transform * old_sk.get_bone_global_pose(old_sk.find_bone(HAND)) * sword_local
	var hand := new_sk.global_transform * new_sk.get_bone_global_pose(new_sk.find_bone(HAND))
	return (hand.affine_inverse() * world).orthonormalized()


## Hauteur du pied le plus bas au-dessus de sa hauteur de repos (m, monde).
func _foot_lift(sk: Skeleton3D) -> float:
	var lift := INF
	for f: String in FEET:
		var b := sk.find_bone(f)
		var now := (sk.global_transform * sk.get_bone_global_pose(b)).origin.y
		var rest := (sk.global_transform * sk.get_bone_global_rest(b)).origin.y
		lift = minf(lift, now - rest)
	return lift


## Monte ou descend la hanche Tripo pour que son pied le plus bas suive celui de l'ancien modèle.
## `ground` : pied le plus bas posé à sa hauteur de repos, quel que soit l'ancien modèle.
func _anchor_feet(old_sk: Skeleton3D, new_sk: Skeleton3D, ground: bool) -> void:
	var delta := (0.0 if ground else _foot_lift(old_sk)) - _foot_lift(new_sk)
	var hips := new_sk.find_bone(RigRetarget.HIPS)
	var local_up := new_sk.global_basis.inverse() * Vector3(0.0, delta, 0.0)
	new_sk.set_bone_pose_position(hips, new_sk.get_bone_pose_position(hips) + local_up)


var _skin_cache := {}


## Remonte la hanche si le point le plus bas du maillage skinné passe sous le sol (y = 0, pieds du modèle).
func _keep_above_ground(sk: Skeleton3D, model: Node3D) -> void:
	var low := _lowest_vertex(sk, model)
	if low >= 0.0:
		return
	var hips := sk.find_bone(RigRetarget.HIPS)
	var local_up := sk.global_basis.inverse() * Vector3(0.0, -low, 0.0)
	sk.set_bone_pose_position(hips, sk.get_bone_pose_position(hips) + local_up)


## Hauteur monde du sommet le plus bas des maillages skinnés de `model` (skinning linéaire calculé ici).
func _lowest_vertex(sk: Skeleton3D, model: Node3D) -> float:
	var low := INF
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if mi.skin == null or mi.mesh == null:
			continue
		if not _skin_cache.has(mi):
			var arr := mi.mesh.surface_get_arrays(0)
			_skin_cache[mi] = arr
		var arrays: Array = _skin_cache[mi]
		var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
		var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
		var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
		var per := bones.size() / verts.size()
		var mats: Array[Transform3D] = []
		for i in mi.skin.get_bind_count():
			var b := mi.skin.get_bind_bone(i)
			if b < 0:
				b = sk.find_bone(mi.skin.get_bind_name(i))
			mats.append(sk.global_transform * sk.get_bone_global_pose(b) * mi.skin.get_bind_pose(i))
		var v := 0
		while v < verts.size():
			var y := 0.0
			for k in per:
				var w := weights[v * per + k]
				if w > 0.0:
					y += w * (mats[bones[v * per + k]] * verts[v]).y
			low = minf(low, y)
			v += SKIN_STEP
	return low
