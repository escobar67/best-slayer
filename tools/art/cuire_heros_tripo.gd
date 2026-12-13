extends SceneTree
## Cuit les clips de Sévère, Demain-9 ou Brèche sur le squelette de leur modèle Tripo (2026-12-07, refonte Tripo des
## personnages ; procédure : design/art/pipeline-tripo.md). Généralise `cuire_animations_tripo.gd` (Fantassin).
##
## Source : l'ancienne scène du héros (`chr_<id>.tscn`, squelette de 15 ou 17 os sans préfixe) avec TOUS les clips que
## le jeu lui demande (bibliothèque du modèle, plus la banque de Sévère). Chaque clip est échantillonné à FPS images/s,
## reciblé os par os en orientation monde (`rig_retarget.gd`, préfixe « mixamorig_ » retiré), puis écrit en clip natif
## du squelette Tripo (rotation de chaque os + position de la hanche). Les os sans équivalent (doigts, orteils, Spine1,
## jambes de Sévère) gardent leur pose de repos relative au parent.
## Recalages : déplacement de la hanche mis à l'échelle de la jambe Tripo ; héros qui marchent : pied le plus bas à la
## même hauteur (par rapport au repos) que sur l'ancien modèle ; aucun clip ne passe sous le sol (sommets mesurés).
##
## 1) Mesure : Godot --headless --path . -s res://tools/art/cuire_heros_tripo.gd -- <hero> mesure
##    (affiche l'échelle d'import qui donne au modèle la hauteur de l'ancien : à écrire dans chr_<hero>_tripo.glb.import)
## 2) Cuisson : Godot --headless --path . -s res://tools/art/cuire_heros_tripo.gd -- <hero>
## Sorties : assets/animations/<hero>_tripo.res (+ <hero>_tripo_banque.res pour Sévère)

const RigRetarget := preload("res://src/gameplay/player/rig_retarget.gd")
const FPS := 30.0
const PREFIX := "mixamorig_"
const SKIN_STEP := 8
const HEROES := {
	"severe": {
		"old": "res://assets/models/characters/chr_severe.tscn",
		"new": "res://assets/models/characters/chr_severe_tripo.glb",
		"libs": {"": "res://assets/animations/severe_tripo.res", "banque": "res://assets/animations/severe_tripo_banque.res"},
		"extra": {"banque": "res://assets/animations/severe_banque.res"},
		"walks": false,
		# L'ancien modèle n'avait pas de jambes (robe) : jambes Tripo posées en lévitation, pieds joints et pointés,
		# genoux souples, gauche un peu devant. [os, axe (repère du bassin : x droite, y haut, z arrière), degrés]
		"pose": [
			["LeftUpLeg", Vector3.RIGHT, 7.0], ["LeftUpLeg", Vector3.BACK, -2.5], ["LeftLeg", Vector3.RIGHT, -16.0],
			["LeftFoot", Vector3.RIGHT, -30.0],
			["RightUpLeg", Vector3.RIGHT, -3.0], ["RightUpLeg", Vector3.BACK, 2.5], ["RightLeg", Vector3.RIGHT, -24.0],
			["RightFoot", Vector3.RIGHT, -34.0],
		],
		# Morts : l'ancien modèle sans jambes tombait robe en l'air ; reciblées depuis le Death01 UAL du Fantassin Tripo
		# (corps entier, même squelette Mixamo Tripo) : vraie chute, jambes au sol.
		"overrides": {"Death01": "Death01", "banque/Death01": "Death01"},
	},
	"demain_9": {
		"old": "res://assets/models/characters/chr_demain_9.tscn",
		"new": "res://assets/models/characters/chr_demain_9_tripo.glb",
		"libs": {"": "res://assets/animations/demain_9_tripo.res"},
		"extra": {},
		"walks": true,
		# Course (2026-12-07, « Demain-9 ne touche pas le sol ») : l'ancien sprint flottait jusqu'à 16 cm (phase de vol
		# exagérée, les deux pieds en l'air la plupart du temps) ; chaque image pose le pied le plus bas au sol.
		"planted": ["Sprint_Loop"],
		# Pieds à plat (2026-12-10, « toujours sur la pointe des pieds ») : le pied de l'ancien modèle est pointé de
		# 31° de plus qu'au repos dans son Idle ; reporté tel quel, le pied Tripo restait sur la pointe dans TOUS les
		# clips. Ce décalage, mesuré sur la première image de ce clip, est retiré de chaque image de chaque clip.
		"flat_feet": "Idle_Loop",
	},
	"breche": {
		"old": "res://assets/models/characters/chr_breche.tscn",
		"new": "res://assets/models/characters/chr_breche_tripo.glb",
		"libs": {"": "res://assets/animations/breche_tripo.res"},
		"extra": {},
		"walks": true,
	},
}
const FEET := ["LeftFoot", "RightFoot"]
## Source des clips remplacés (`overrides`) : clips UAL déjà cuits sur le squelette Tripo du Fantassin.
const OVERRIDE_SCENE := "res://assets/models/characters/chr_fantassin_tripo.tscn"
const OVERRIDE_LIB := "res://assets/animations/fantassin_tripo_ual.res"

var _skin_cache := {}


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var hero := args[0] if args.size() > 0 else ""
	if not HEROES.has(hero):
		push_error("héros inconnu : %s (%s)" % [hero, HEROES.keys()])
		quit(1)
		return
	var cfg: Dictionary = HEROES[hero]
	var old := (load(cfg.old) as PackedScene).instantiate() as Node3D
	root.add_child(old)
	# Modèle Tripo dans le même montage que l'ancien : nœud « Rig » tourné d'un demi-tour (face vers −Z)
	var holder := Node3D.new()
	holder.name = "Tripo"
	root.add_child(holder)
	var rig := (load(cfg.new) as PackedScene).instantiate() as Node3D
	rig.name = "Rig"
	rig.rotation.y = PI
	holder.add_child(rig)
	await process_frame
	var old_rig := old.get_node("Rig") as Node3D
	var old_sk := old_rig.find_child("Skeleton3D", true, false) as Skeleton3D
	var new_sk := rig.find_child("Skeleton3D", true, false) as Skeleton3D
	var ap := old_rig.get_node_or_null("RosterMotion") as AnimationPlayer
	if ap == null:
		ap = old_rig.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for lib_name: String in cfg.extra:
		if not ap.has_animation_library(lib_name):
			ap.add_animation_library(lib_name, load(cfg.extra[lib_name]) as AnimationLibrary)
	ap.stop()
	old_sk.reset_bone_poses()
	new_sk.reset_bone_poses()
	var old_top := _skin_extreme(old_sk, old_rig, true)
	var new_top := _skin_extreme(new_sk, rig, true)
	print("hauteur au repos : ancien %.3f m, Tripo %.3f m -> échelle d'import x%.6f" % [old_top, new_top,
		old_top / new_top])
	if args.size() > 1 and args[1] == "mesure":
		quit()
		return
	var retarget := RigRetarget.new(old_sk, new_sk, PREFIX)
	var old_hips := old_sk.find_bone("Hips")
	var new_hips := new_sk.find_bone(PREFIX + "Hips")
	var old_hip_rest := (old_sk.global_transform * old_sk.get_bone_global_rest(old_hips)).origin
	var new_hip_rest := (new_sk.global_transform * new_sk.get_bone_global_rest(new_hips)).origin
	# Le déplacement de la hanche suit la longueur de jambe : hauteur de hanche Tripo / ancienne
	var hip_ratio := new_hip_rest.y / maxf(old_hip_rest.y, 0.01)
	print("hanche au repos : ancien %.3f m, Tripo %.3f m (rapport %.3f)" % [old_hip_rest.y, new_hip_rest.y, hip_ratio])
	var skel_path := str(rig.get_path_to(new_sk))
	var foot_fix := {}
	if cfg.has("flat_feet"):
		foot_fix = _flat_feet_fix(ap, retarget, new_sk, str(cfg.flat_feet))
	var over: Dictionary = cfg.get("overrides", {})
	var o_sk: Skeleton3D
	var o_ap: AnimationPlayer
	var o_retarget: RefCounted
	var o_hips := -1
	var o_hip_rest := Vector3.ZERO
	var o_ratio := 1.0
	if not over.is_empty():
		var o_holder := Node3D.new()
		root.add_child(o_holder)
		var o_model := (load(OVERRIDE_SCENE) as PackedScene).instantiate() as Node3D
		o_model.rotation.y = PI
		o_holder.add_child(o_model)
		await process_frame
		o_sk = o_model.find_child("Skeleton3D", true, false) as Skeleton3D
		o_ap = o_model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		o_ap.add_animation_library("ual_src", load(OVERRIDE_LIB) as AnimationLibrary)
		o_ap.stop()
		o_sk.reset_bone_poses()
		o_retarget = RigRetarget.new(o_sk, new_sk)
		o_hips = o_sk.find_bone(PREFIX + "Hips")
		o_hip_rest = (o_sk.global_transform * o_sk.get_bone_global_rest(o_hips)).origin
		o_ratio = new_hip_rest.y / maxf(o_hip_rest.y, 0.01)
	for lib_name: String in cfg.libs:
		var lib := AnimationLibrary.new()
		var src_lib := ap.get_animation_library(lib_name)
		for clip: StringName in src_lib.get_animation_list():
			var full := (lib_name + "/" + clip) if lib_name != "" else str(clip)
			var src := src_lib.get_animation(clip)
			var from_over := over.has(full)
			if from_over:
				src = o_ap.get_animation("ual_src/" + str(over[full]))
			var anim := Animation.new()
			anim.length = src.length
			anim.loop_mode = src.loop_mode
			anim.step = 1.0 / FPS
			var rot_tracks := PackedInt32Array()
			for b in new_sk.get_bone_count():
				var t := anim.add_track(Animation.TYPE_ROTATION_3D)
				anim.track_set_path(t, "%s:%s" % [skel_path, new_sk.get_bone_name(b)])
				rot_tracks.append(t)
			var hips_track := anim.add_track(Animation.TYPE_POSITION_3D)
			anim.track_set_path(hips_track, "%s:%s" % [skel_path, PREFIX + "Hips"])
			var frames := int(ceil(src.length * FPS))
			var lowest := INF
			if from_over:
				o_ap.play("ual_src/" + str(over[full]))
			else:
				ap.play(full)
			for f in frames + 1:
				var time := minf(f / FPS, src.length)
				if from_over:
					o_ap.seek(time, true)
					o_ap.pause()
					o_retarget.apply()
					var o_hip := (o_sk.global_transform * o_sk.get_bone_global_pose(o_hips)).origin
					_set_hips_world(new_sk, new_hips, new_hip_rest + (o_hip - o_hip_rest) * o_ratio)
					# Couchée, la robe (peinte sur les cuisses) pend sous le corps : c'est le dos, pas l'ourlet, qui
					# touche le sol (le tissu passe sous le sol, caché).
					lowest = minf(lowest, _keep_torso_above_ground(new_sk, new_hips))
					for b in new_sk.get_bone_count():
						anim.rotation_track_insert_key(rot_tracks[b], time, new_sk.get_bone_pose_rotation(b))
					anim.position_track_insert_key(hips_track, time, new_sk.get_bone_pose_position(new_hips))
					continue
				ap.seek(time, true)
				ap.pause()
				retarget.apply()
				_apply_foot_fix(new_sk, foot_fix)
				var old_hip := (old_sk.global_transform * old_sk.get_bone_global_pose(old_hips)).origin
				_set_hips_world(new_sk, new_hips, new_hip_rest + (old_hip - old_hip_rest) * hip_ratio)
				for op: Array in cfg.get("pose", []):
					_turn(new_sk, new_hips, PREFIX + str(op[0]), op[1], float(op[2]))
				if cfg.walks:
					_match_lowest(old_sk, old_rig, new_sk, rig, new_hips)
				if String(clip) in cfg.get("planted", []):
					_plant(new_sk, rig, new_hips)
				lowest = minf(lowest, _keep_above_ground(new_sk, rig, new_hips))
				for b in new_sk.get_bone_count():
					anim.rotation_track_insert_key(rot_tracks[b], time, new_sk.get_bone_pose_rotation(b))
				anim.position_track_insert_key(hips_track, time, new_sk.get_bone_pose_position(new_hips))
			lib.add_animation(clip, anim)

			print("cuit %s%s (%d images, sommet le plus bas avant recalage %.3f m)" % [full,
				" <- UAL " + str(over[full]) if from_over else "", frames + 1, lowest])
		var err := ResourceSaver.save(lib, cfg.libs[lib_name])
		print("écrit ", cfg.libs[lib_name], " err=", err)
	quit()


## Place la hanche Tripo à la position monde `world`.
func _set_hips_world(sk: Skeleton3D, hips: int, world: Vector3) -> void:
	var local := sk.global_transform.affine_inverse() * world
	var parent := sk.get_bone_parent(hips)
	if parent >= 0:
		local = sk.get_bone_global_pose(parent).affine_inverse() * local
	sk.set_bone_pose_position(hips, local)


## Tourne l'os `bone` de `deg` degrés autour de `axis`, exprimé dans le repère de repos du bassin et suivant le bassin
## en mouvement (la pose reste la même par rapport au corps, debout ou couché). Les os enfants suivent.
func _turn(sk: Skeleton3D, hips: int, bone: String, axis: Vector3, deg: float) -> void:
	var b := sk.find_bone(bone)
	var hips_now := sk.get_bone_global_pose(hips).basis.get_rotation_quaternion()
	var hips_rest := sk.get_bone_global_rest(hips).basis.get_rotation_quaternion()
	# Axe du corps (repère monde du modèle au repos) -> repère du squelette, puis suivi du bassin
	var axis_sk := (sk.global_basis.orthonormalized().inverse() * axis).normalized()
	axis_sk = (hips_now * hips_rest.inverse()) * axis_sk
	var turn := Quaternion(axis_sk.normalized(), deg_to_rad(deg))
	var parent := sk.get_bone_parent(b)
	var parent_rot := sk.get_bone_global_pose(parent).basis.get_rotation_quaternion() if parent >= 0 else Quaternion.IDENTITY
	var global := turn * sk.get_bone_global_pose(b).basis.get_rotation_quaternion()
	sk.set_bone_pose_rotation(b, (parent_rot.inverse() * global).normalized())


## Angle (degrés) de l'axe cheville → base des orteils sous l'horizontale (positif = pointe vers le bas), monde.
func _foot_pitch(sk: Skeleton3D, side: String) -> float:
	var foot := (sk.global_transform * sk.get_bone_global_pose(sk.find_bone(PREFIX + side + "Foot"))).origin
	var toe := (sk.global_transform * sk.get_bone_global_pose(sk.find_bone(PREFIX + side + "ToeBase"))).origin
	var d := toe - foot
	return rad_to_deg(atan2(-d.y, Vector2(d.x, d.z).length()))


## Correction des pieds (`flat_feet`) : pour chaque pied, axe de flexion (repère local de l'os, latéral du modèle au
## repos) et angle qui ramène son inclinaison, sur la première image du clip `clip`, à celle du repos. Mesurée après
## reciblage ; le signe est vérifié en appliquant la correction. {"LeftFoot": [axe, radians], …}
func _flat_feet_fix(ap: AnimationPlayer, retarget: RefCounted, sk: Skeleton3D, clip: String) -> Dictionary:
	var out := {}
	var rest_pitch := {}
	sk.reset_bone_poses()
	for side in ["Left", "Right"]:
		rest_pitch[side] = _foot_pitch(sk, side)
	ap.play(clip)
	ap.seek(0.0, true)
	ap.pause()
	retarget.apply()
	var lateral := sk.global_basis.orthonormalized().inverse() * Vector3.RIGHT
	for side in ["Left", "Right"]:
		var b := sk.find_bone(PREFIX + side + "Foot")
		var axis := (sk.get_bone_global_rest(b).basis.orthonormalized().inverse() * lateral).normalized()
		var err := deg_to_rad(_foot_pitch(sk, side) - float(rest_pitch[side]))
		var base := sk.get_bone_pose_rotation(b)
		var best := 0.0
		var best_gap := INF
		for sign in [1.0, -1.0]:
			sk.set_bone_pose_rotation(b, base * Quaternion(axis, sign * err))
			var gap := absf(_foot_pitch(sk, side) - float(rest_pitch[side]))
			if gap < best_gap:
				best_gap = gap
				best = sign * err
		sk.set_bone_pose_rotation(b, base)
		out[PREFIX + side + "Foot"] = [axis, best]
		print("pieds à plat : %s %.1f° (repos %.1f°, reste %.1f°)" % [side, rad_to_deg(best), rest_pitch[side], best_gap])
	ap.stop()
	sk.reset_bone_poses()
	return out


## Applique la correction `_flat_feet_fix` à la pose courante (rotation propre à chaque pied, les orteils suivent).
func _apply_foot_fix(sk: Skeleton3D, fix: Dictionary) -> void:
	for bone: String in fix:
		var b := sk.find_bone(bone)
		sk.set_bone_pose_rotation(b, sk.get_bone_pose_rotation(b) * Quaternion(fix[bone][0], fix[bone][1]))


## Hauteur du pied le plus bas au-dessus de sa hauteur de repos (m, monde).
func _foot_lift(sk: Skeleton3D, prefix: String) -> float:
	var lift := INF
	for f: String in FEET:
		var b := sk.find_bone(prefix + f)
		var now := (sk.global_transform * sk.get_bone_global_pose(b)).origin.y
		var rest := (sk.global_transform * sk.get_bone_global_rest(b)).origin.y
		lift = minf(lift, now - rest)
	return lift


## Monte ou descend la hanche Tripo pour que son pied le plus bas suive celui de l'ancien modèle.
func _anchor_feet(old_sk: Skeleton3D, new_sk: Skeleton3D, hips: int) -> void:
	var delta := _foot_lift(old_sk, "") - _foot_lift(new_sk, PREFIX)
	var local_up := new_sk.global_basis.inverse() * Vector3(0.0, delta, 0.0)
	new_sk.set_bone_pose_position(hips, new_sk.get_bone_pose_position(hips) + local_up)


## Héros qui marchent : la hanche Tripo monte ou descend pour que son sommet le plus bas soit à la hauteur de celui de
## l'ancien modèle (contact au sol identique : le pied de repos des deux squelettes n'est pas à la même hauteur de la
## semelle, le recalage par l'os du pied laissait Demain-9 flotter de 6 cm).
func _match_lowest(old_sk: Skeleton3D, old_model: Node3D, new_sk: Skeleton3D, model: Node3D, hips: int) -> void:
	var delta := _skin_extreme(old_sk, old_model, false) - _skin_extreme(new_sk, model, false)
	var local_up := new_sk.global_basis.inverse() * Vector3(0.0, delta, 0.0)
	new_sk.set_bone_pose_position(hips, new_sk.get_bone_pose_position(hips) + local_up)


## Remonte la hanche si un sommet du maillage passe sous le sol (y = 0). Renvoie la hauteur du sommet le plus bas avant
## recalage (m).
## Pose le point le plus bas du maillage exactement au sol (clips de course plantés).
func _plant(sk: Skeleton3D, model: Node3D, hips: int) -> void:
	var low := _skin_extreme(sk, model, false)
	var local_up := sk.global_basis.inverse() * Vector3(0.0, -low, 0.0)
	sk.set_bone_pose_position(hips, sk.get_bone_pose_position(hips) + local_up)


func _keep_above_ground(sk: Skeleton3D, model: Node3D, hips: int) -> float:
	var low := _skin_extreme(sk, model, false)
	if low < 0.0:
		var local_up := sk.global_basis.inverse() * Vector3(0.0, -low, 0.0)
		sk.set_bone_pose_position(hips, sk.get_bone_pose_position(hips) + local_up)
	return low


## Épaisseur du corps couché : bassin, buste et tête au moins à cette hauteur (m).
const TORSO_FLOOR := 0.12


## Remonte la hanche si le bassin, le buste ou la tête descendent sous `TORSO_FLOOR`. Renvoie la marge avant recalage.
func _keep_torso_above_ground(sk: Skeleton3D, hips: int) -> float:
	var low := INF
	for bone: String in ["Hips", "Spine2", "Head"]:
		low = minf(low, (sk.global_transform * sk.get_bone_global_pose(sk.find_bone(PREFIX + bone))).origin.y)
	if low < TORSO_FLOOR:
		var local_up := sk.global_basis.inverse() * Vector3(0.0, TORSO_FLOOR - low, 0.0)
		sk.set_bone_pose_position(hips, sk.get_bone_pose_position(hips) + local_up)
	return low - TORSO_FLOOR


## Hauteur monde du sommet le plus haut (`top`) ou le plus bas des maillages skinnés de `model` (skinning linéaire).
func _skin_extreme(sk: Skeleton3D, model: Node3D, top: bool) -> float:
	var best := -INF if top else INF
	for mi: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if mi.skin == null or mi.mesh == null:
			continue
		if not _skin_cache.has(mi):
			# Toutes les surfaces : les anciens modèles en ont plusieurs (baskets, cheveux…), la première ne suffit pas
			var all := []
			for surf in mi.mesh.get_surface_count():
				all.append(mi.mesh.surface_get_arrays(surf))
			_skin_cache[mi] = all
		var mats: Array[Transform3D] = []
		for i in mi.skin.get_bind_count():
			var b := mi.skin.get_bind_bone(i)
			if b < 0:
				b = sk.find_bone(mi.skin.get_bind_name(i))
			mats.append(sk.global_transform * sk.get_bone_global_pose(b) * mi.skin.get_bind_pose(i))
		for arrays: Array in _skin_cache[mi]:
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
				v += SKIN_STEP
	return best
