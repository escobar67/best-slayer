extends GdUnitTestSuite
## Chaîne vivante du Contremaître, modèle robot Tripo (2026-12-09) : GLB corrigé (os de chaîne, doigts reportés sur
## les mains, taille) + simulation à ressorts (`src/gameplay/bosses/chaine_vivante.gd`,
## `bosses.json > contremaitre > chaine_vivante`). Pas fixe, aucun temps réel : résultat déterministe.

const MODEL := preload("res://assets/models/bosses/bos_contremaitre_robot.glb")
const ChaineVivante := preload("res://src/gameplay/bosses/chaine_vivante.gd")
const BONES := ["chaine_1", "chaine_2", "chaine_3", "chaine_4", "crochet"]
## Hauteur du modèle d'avant (bos_contremaitre_rig.glb), que le robot remplace à la même échelle de jeu (×2,1).
const OLD_HEIGHT := 2.988
const DT := 1.0 / 60.0

var _model: Node3D
var _sk: Skeleton3D
var _chain: Node
var _tip := Vector3.ZERO


func before_test() -> void:
	_model = MODEL.instantiate() as Node3D
	add_child(_model)
	_sk = _model.find_child("Skeleton3D", true, false) as Skeleton3D


func after_test() -> void:
	_model.queue_free()


func _cfg() -> Dictionary:
	var data: Dictionary = (load("res://src/core/game_data.gd") as GDScript).call("get_domain", "bosses")
	return (data.get("contremaitre", {}) as Dictionary).get("chaine_vivante", {})


func _install() -> void:
	_chain = ChaineVivante.install(_model, _cfg())
	_sk.modifier_callback_mode_process = Skeleton3D.MODIFIER_CALLBACK_MODE_PROCESS_MANUAL
	_chain.set_process(false)
	_sk.skeleton_updated.connect(_on_updated)


func _on_updated() -> void:
	var p: PackedVector3Array = _chain.call("joint_positions")
	_tip = p[p.size() - 1]


## Pose de repos de la tête de l'os `crochet` (dernière articulation simulée), dans le repère du modèle.
func _rest_tip_local() -> Vector3:
	return _sk.get_bone_global_rest(_sk.find_bone("crochet")).origin


## Avance de `seconds` à pas fixe, le modèle allant à `vel` (m/s, monde). Renvoie l'écart max du crochet à
## sa pose de repos (m) et le dernier écart.
func _run(seconds: float, vel: Vector3) -> Vector2:
	var worst := 0.0
	var last := 0.0
	for k in maxi(1, roundi(seconds / DT)):
		_model.global_position += vel * DT
		_chain.call("advance", DT)
		_sk.advance(DT)
		await get_tree().process_frame
		var rest := _model.global_transform * _rest_tip_local()
		assert_bool(is_nan(_tip.x)).is_false()
		last = _tip.distance_to(rest)
		worst = maxf(worst, last)
	return Vector2(worst, last)


func test_glb_has_the_chain_bones_under_the_left_hand() -> void:
	var parent := _sk.find_bone("mixamorig_LeftHand")
	assert_int(parent).is_greater_equal(0)
	for n: String in BONES:
		var b := _sk.find_bone(n)
		assert_int(b).override_failure_message(n).is_greater_equal(0)
		assert_int(_sk.get_bone_parent(b)).is_equal(parent)
		parent = b


func test_robot_is_as_tall_as_the_old_contremaitre_with_feet_on_the_ground() -> void:
	var box := AABB()
	var first := true
	for m: MeshInstance3D in _model.find_children("*", "MeshInstance3D", true, false):
		var b := m.global_transform * m.get_aabb()
		box = b if first else box.merge(b)
		first = false
	assert_bool(first).is_false()
	assert_float(box.size.y).is_equal_approx(OLD_HEIGHT, 0.02)
	assert_float(box.position.y).is_equal_approx(0.0, 0.02)


func test_install_builds_one_spring_chain_with_leg_collisions() -> void:
	_install()
	assert_object(_chain).is_not_null()
	var sim: SpringBoneSimulator3D = _chain.get("simulator")
	assert_int(sim.setting_count).is_equal(1)
	assert_int(sim.get_joint_count(0)).is_equal(BONES.size())
	assert_int(sim.get_child_count()).is_equal((_cfg().collisions as Array).size())


func test_disabled_or_missing_bones_leave_the_chain_frozen() -> void:
	var cfg := _cfg().duplicate()
	cfg.enabled = false
	assert_object(ChaineVivante.install(_model, cfg)).is_null()
	cfg.enabled = true
	cfg.root_bone = "inexistant"
	assert_object(ChaineVivante.install(_model, cfg)).is_null()


func test_chain_trails_when_the_boss_moves_then_hangs_back_down() -> void:
	_install()
	await _run(0.5, Vector3.ZERO)
	var moving := await _run(0.6, Vector3(6.0, 0.0, 0.0))   # course du boss de côté
	assert_float(moving.x).override_failure_message("la chaîne ne traîne pas : %.3f m" % moving.x).is_greater(0.15)
	var settle := await _run(4.0, Vector3.ZERO)
	assert_float(settle.y).override_failure_message("la chaîne ne retombe pas : %.3f m" % settle.y).is_less(0.08)


func test_teleport_resets_the_chain_instead_of_dragging_it() -> void:
	_install()
	await _run(0.3, Vector3.ZERO)
	_model.global_position += Vector3(30.0, 0.0, 0.0)
	var after := await _run(3.0 * DT, Vector3.ZERO)
	assert_float(after.x).is_less(0.3)
