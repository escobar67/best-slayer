extends SceneTree
## Pose les semelles des héros animés par bibliothèque (Brèche, Demain-9) exactement sur le sol.
## godot --headless --path . -s res://tools/art/ancrer_pieds.gd -- <breche|demain_9>
##
## Retour de Juan David du 2026-11-15 (« les pieds s'enfoncent dans le sol ») : mesuré avec tools/qa/mesure_pieds.gd,
## Demain-9 avait les semelles 9 cm sous le sol au repos, Brèche 2 à 8 cm en marchant. Les corrections précédentes
## (fix_demain_motion.gd) mesuraient la hauteur des os du pied, pas celle des semelles, qui sont plus bas.
## Ici, à chaque clé du bassin, on calcule la position réelle des sommets des chaussures (maillage déformé par le
## squelette) et on déplace le bassin :
##  - clips « posés » (repos, marche, garde) : le point le plus bas est mis exactement à 0 (ni dans le sol, ni au-dessus) ;
##  - autres clips (sauts, coups, glissades) : le bassin remonte seulement si une semelle passe sous le sol.
## Se relance sans risque : un clip déjà posé ne bouge plus (corrections nulles).
## À lancer après bake_demain_9_motion.gd + fix_demain_motion.gd (Demain-9) ou fix_breche_motion.gd (Brèche).

const SETS := {
	"demain_9": {
		"scene": "res://assets/models/characters/chr_demain_9.tscn",
		"library": "res://assets/animations/demain_9_motion.res",
		"grounded": ["Idle_Loop", "Idle_FoldArms_Loop", "Crouch_Idle_Loop"],
	},
	"breche": {
		"scene": "res://assets/models/characters/chr_breche.tscn",
		"library": "res://assets/animations/breche_quaternius.res",
		"grounded": ["Idle_Shield_Loop", "Walk_Loop", "Walk_Carry_Loop"],
	},
}
## Sommets à moins de cette hauteur au repos : chaussures et bas des jambes (seuls examinés, pour aller vite)
const SOLE_ZONE := 0.35
const TOLERANCE := 0.002

var _skeleton: Skeleton3D
var _candidates: Array = []   # [MeshInstance3D, Skin, PackedVector3Array, PackedInt32Array, PackedFloat32Array, per]


func _initialize() -> void:
	call_deferred("_run")


func _run() -> void:
	var hero := OS.get_cmdline_user_args()[0] if OS.get_cmdline_user_args().size() > 0 else ""
	if not SETS.has(hero):
		push_error("héros attendu : %s" % ", ".join(SETS.keys()))
		quit(1)
		return
	var cfg: Dictionary = SETS[hero]
	var library := load(cfg["library"]) as AnimationLibrary
	var model := (load(cfg["scene"]) as PackedScene).instantiate() as Node3D
	root.add_child(model)
	_skeleton = model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var player := model.get_node("Rig/RosterMotion") as AnimationPlayer
	player.stop()
	_skeleton.reset_bone_poses()
	_collect_candidates(model)
	var moved := 0
	for clip_name in library.get_animation_list():
		moved += _ground(player, library, str(clip_name), str(clip_name) in cfg["grounded"])
	model.free()
	print("%s : %d clés du bassin déplacées" % [hero, moved])
	quit(ResourceSaver.save(library, cfg["library"]))


func _collect_candidates(model: Node3D) -> void:
	for node in model.find_children("*", "MeshInstance3D", true, false):
		var mi := node as MeshInstance3D
		if mi.mesh == null or mi.skin == null:
			continue
		var mats := _bone_matrices(mi.skin)
		for s in mi.mesh.get_surface_count():
			var arrays := mi.mesh.surface_get_arrays(s)
			var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
			var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
			var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
			if bones.is_empty():
				continue
			var per := bones.size() / verts.size()
			var keep_v := PackedVector3Array()
			var keep_b := PackedInt32Array()
			var keep_w := PackedFloat32Array()
			for v in verts.size():
				if _skinned(verts[v], bones, weights, v, per, mats).y < SOLE_ZONE:
					keep_v.append(verts[v])
					for k in per:
						keep_b.append(bones[v * per + k])
						keep_w.append(weights[v * per + k])
			if not keep_v.is_empty():
				_candidates.append([mi.skin, keep_v, keep_b, keep_w, per])


func _bone_matrices(skin: Skin) -> Array[Transform3D]:
	var mats: Array[Transform3D] = []
	for b in skin.get_bind_count():
		var bone := skin.get_bind_bone(b)
		if bone < 0:
			bone = _skeleton.find_bone(skin.get_bind_name(b))
		mats.append(_skeleton.global_transform * _skeleton.get_bone_global_pose(maxi(bone, 0)) * skin.get_bind_pose(b))
	return mats


static func _skinned(vert: Vector3, bones: PackedInt32Array, weights: PackedFloat32Array, v: int, per: int,
		mats: Array[Transform3D]) -> Vector3:
	var p := Vector3.ZERO
	for k in per:
		var w := weights[v * per + k]
		if w > 0.0:
			p += (mats[bones[v * per + k]] * vert) * w
	return p


func _lowest() -> float:
	var lowest := INF
	for c: Array in _candidates:
		var mats := _bone_matrices(c[0])
		var verts: PackedVector3Array = c[1]
		for v in verts.size():
			lowest = minf(lowest, _skinned(verts[v], c[2], c[3], v, c[4], mats).y)
	return lowest


func _ground(player: AnimationPlayer, library: AnimationLibrary, clip_name: String, grounded: bool) -> int:
	var clip := library.get_animation(clip_name)
	var track := -1
	for t in clip.get_track_count():
		if clip.track_get_type(t) == Animation.TYPE_POSITION_3D and str(clip.track_get_path(t).get_concatenated_subnames()) == "Hips":
			track = t
	if track < 0:
		return 0
	player.play(clip_name)
	var shifts: Array[float] = []
	for key in clip.track_get_key_count(track):
		player.seek(clip.track_get_key_time(track, key), true)
		var lowest := _lowest()
		shifts.append(-lowest if grounded else maxf(0.0, -lowest))
	player.stop()
	var up := _skeleton.global_basis.inverse() * Vector3.UP
	var moved := 0
	for key in shifts.size():
		if absf(shifts[key]) > TOLERANCE:
			clip.track_set_key_value(track, key, (clip.track_get_key_value(track, key) as Vector3) + up * shifts[key])
			moved += 1
	if moved > 0:
		print("  %s (%s) : %d clés, de %+.3f à %+.3f m" % [clip_name, "posé" if grounded else "remonté", moved,
			shifts.min(), shifts.max()])
	return moved
