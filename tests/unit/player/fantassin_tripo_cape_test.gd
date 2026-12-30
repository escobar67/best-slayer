extends GdUnitTestSuite
## Cape du Fantassin Tripo séparée du bras (2026-12-24, 3e retour de Juan David : « au lieu d'être séparée, elle est
## collée au bras ») : `tools/art/cape_fantassin_tripo.py` ajoute un vrai bras gauche et 5 chaînes d'os de cape.

const MODEL := preload("res://assets/models/characters/chr_fantassin_tripo.tscn")
const CapeVivante := preload("res://src/gameplay/player/cape_vivante.gd")
const GameData := preload("res://src/core/game_data.gd")
const CHAINS := ["d", "m", "g", "e", "f"]
const ARM := ["mixamorig_LeftArm", "mixamorig_LeftForeArm", "mixamorig_LeftHand"]
const DT := 1.0 / 60.0
## Mesures du 2026-12-24 : 17 108 sommets de tissu ; bras gauche recopié du droit, environ 2 000 sommets.
const MIN_CLOTH := 15000
const MIN_ARM := 1000
const FOLLOWS := 0.01
const HALF := 0.5
const RUN_SPEED := 7.0
## La pointe de la cape traîne d'au moins 15 cm de plus derrière le héros à la course qu'à l'arrêt.
const MIN_TRAIL := 0.15

var _model: Node3D
var _sk: Skeleton3D


func before_test() -> void:
	_model = auto_free(MODEL.instantiate()) as Node3D
	add_child(_model)
	_sk = _model.find_child("Skeleton3D", true, false) as Skeleton3D


## Par sommet : [part portée par la cape, part portée par le bras gauche].
func _shares() -> Array[Vector2]:
	var mi: MeshInstance3D = null
	for node: MeshInstance3D in _model.find_children("*", "MeshInstance3D", true, false):
		if node.skin != null:
			mi = node
	var kind := {}
	for b in mi.skin.get_bind_count():
		var bone := String(mi.skin.get_bind_name(b))
		if bone == "":
			bone = _sk.get_bone_name(mi.skin.get_bind_bone(b))
		if bone.begins_with("cape_"):
			kind[b] = 0
		elif ARM.any(func(a: String) -> bool: return bone.begins_with(a)):
			kind[b] = 1
	var arrays := mi.mesh.surface_get_arrays(0)
	var bones := arrays[Mesh.ARRAY_BONES] as PackedInt32Array
	var weights := arrays[Mesh.ARRAY_WEIGHTS] as PackedFloat32Array
	var count := (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size()
	var per := bones.size() / count
	var out: Array[Vector2] = []
	for v in count:
		var s := Vector2.ZERO
		for k in per:
			var w := weights[v * per + k]
			if w > 0.0 and kind.has(bones[v * per + k]):
				s[kind[bones[v * per + k]]] += w
		out.append(s)
	return out


func test_no_cape_vertex_follows_the_left_arm_and_the_arm_has_its_own_skin() -> void:
	var cloth := 0
	var arm := 0
	var glued := 0
	for s in _shares():
		if s.x > FOLLOWS:
			cloth += 1
			if s.y > FOLLOWS:
				glued += 1
		elif s.y > HALF:
			arm += 1
	assert_int(glued).is_equal(0)
	assert_int(cloth).is_greater(MIN_CLOTH)
	assert_int(arm).is_greater(MIN_ARM)


func test_every_configured_chain_exists_on_the_tripo_skeleton() -> void:
	var cfg: Dictionary = GameData.get_domain("hero_fantassin").get("cape", {})
	assert_array(cfg.chains as Array).contains_exactly_in_any_order(CHAINS)
	for c: String in CHAINS:
		for k in range(1, int(cfg.bones_per_chain) + 1):
			assert_int(_sk.find_bone("cape_%s_%d" % [c, k])).override_failure_message("cape_%s_%d" % [c, k]).is_greater_equal(0)


func test_cape_trails_behind_the_running_hero_then_falls_back() -> void:
	# Arrange : pas fixe, phase de rafale fixée (déterministe)
	var cape := CapeVivante.install(_model, GameData.get_domain("hero_fantassin").get("cape", {}))
	assert_object(cape).is_not_null()
	cape.set_process(false)
	cape.set("_phase", 0.0)
	_sk.modifier_callback_mode_process = Skeleton3D.MODIFIER_CALLBACK_MODE_PROCESS_MANUAL
	# Act
	var rest := await _back_offset(cape, 1.0, 0.0)
	var run := await _back_offset(cape, 1.0, RUN_SPEED)
	var stop := await _back_offset(cape, 2.0, 0.0)
	# Assert
	assert_float(run - rest).is_greater(MIN_TRAIL)
	assert_float(absf(stop - rest)).is_less(MIN_TRAIL * 0.5)


## Avance de `seconds` à `speed` m/s et renvoie de combien le bas de la cape (chaîne m) est derrière le héros (m).
func _back_offset(cape: Node, seconds: float, speed: float) -> float:
	var tip := _sk.find_bone("cape_m_4")
	var seen := [0.0]
	var read := func() -> void:
		seen[0] = -(_model.global_transform.affine_inverse() * (_sk.global_transform * _sk.get_bone_global_pose(tip).origin)).z
	_sk.skeleton_updated.connect(read)
	for k in roundi(seconds / DT):
		_model.global_position += _model.global_basis.z * speed * DT
		cape.call("advance", DT)
		_sk.advance(DT)
		await get_tree().process_frame
	_sk.skeleton_updated.disconnect(read)
	assert_bool(is_nan(seen[0])).is_false()
	return seen[0]


func test_combo_blade_never_touches_the_left_arm() -> void:
	# Lame (axe de l'épée, demi-largeur 8 cm) et bras gauche (≈ 5 cm) dans la pose affichée, modificateurs compris.
	var ap := _model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	ap.add_animation_library("kit", load("res://assets/animations/fantassin_tripo_kit.res") as AnimationLibrary)
	var sk := _sk
	var sword := _model.find_child("Epee", true, false) as Node3D
	var nearest := [INF]
	sk.skeleton_updated.connect(func() -> void:
		if not ap.is_playing():
			return
		var at := func(bone: String) -> Transform3D:
			return sk.global_transform * sk.get_bone_global_pose(sk.find_bone("mixamorig_" + bone))
		var blade: Transform3D = at.call("RightHand") * sword.transform
		var elbow: Vector3 = at.call("LeftForeArm").origin
		for other: String in ["LeftArm", "LeftHand"]:
			var c := Geometry3D.get_closest_points_between_segments(blade * Vector3(0, 0.2, 0), blade * Vector3(0, 0.94, 0),
				elbow, at.call(other).origin)
			nearest[0] = minf(nearest[0], c[0].distance_to(c[1])))
	ap.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
	for clip: String in ["kit/combo_1", "kit/combo_2", "kit/combo_3"]:
		nearest[0] = INF
		ap.play(clip)
		for k in int(ap.get_animation(clip).length * 30.0) - 1:
			ap.advance(1.0 / 30.0)
			await get_tree().process_frame
		assert_float(nearest[0]).override_failure_message("%s : lame à %.3f m du bras gauche" % [clip, nearest[0]]) \
			.is_between(0.13, 5.0)


func test_cape_moves_with_the_wind_when_the_hero_stands_still() -> void:
	# Arrange : héros immobile, phase de rafale fixée, une seconde pour laisser la cape se poser
	var cape := CapeVivante.install(_model, GameData.get_domain("hero_fantassin").get("cape", {}))
	cape.set_process(false)
	cape.set("_phase", 0.0)
	_sk.modifier_callback_mode_process = Skeleton3D.MODIFIER_CALLBACK_MODE_PROCESS_MANUAL
	var low := await _back_offset(cape, 1.0, 0.0)
	var high := low
	# Act : 5 s d'attente, relevées tous les quarts de seconde
	for k in 20:
		var at := await _back_offset(cape, 0.25, 0.0)
		low = minf(low, at)
		high = maxf(high, at)
	# Assert : la cape vit, sans jamais flotter comme en course
	assert_float(high - low).override_failure_message("course du bas de cape au repos : %.3f m" % (high - low)).is_between(0.01, 0.4)
