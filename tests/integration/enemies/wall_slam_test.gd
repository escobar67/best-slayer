extends GdUnitTestSuite
## Couvre : projection contre le décor (idée retenue du 2026-12-02) en physique réelle — un Faucheur projeté par un
## finisher contre un mur est étourdi `ai.wall_slam.stun_s` s ; un coup de combo, l'absence de mur, un coup d'ennemi
## ou la mèche allumée d'un Pétard ne l'étourdissent pas. enemy_base.gd > _check_wall_slam.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase
const FAUCHEUR := "res://src/gameplay/enemies/enemy.tscn"
const PETARD := "res://src/gameplay/enemies/petard.tscn"

## Recul du finisher du Fantassin et d'un coup de combo (assets/data/heroes/fantassin.json > combo_knockback)
const FINISHER_KB := 14.0
const COMBO_KB := 4.0

var _hero: Node3D
var _slams: Array = []


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(11)
	_slams = []
	# Auteur du coup : un héros (groupe « player ») hors de l'arbre, pour qu'aucun ennemi ne le prenne pour cible
	_hero = auto_free(Node3D.new())
	_hero.add_to_group("player")
	_static_box(Vector3(0, -0.5, 0), Vector3(30, 1, 30))   # sol


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _static_box(pos: Vector3, size: Vector3) -> StaticBody3D:
	var body: StaticBody3D = auto_free(StaticBody3D.new())
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = size
	shape.shape = box
	body.add_child(shape)
	add_child(body)
	body.global_position = pos
	return body


## Mur dont la face regarde +X, à x = 0.
func _wall() -> void:
	_static_box(Vector3(-0.5, 1.5, 0), Vector3(1, 3, 10))


func _spawn(scene: String, x: float, elite := false) -> Node3D:
	var e: Node3D = auto_free((load(scene) as PackedScene).instantiate())
	e.set("is_elite", elite)
	add_child(e)
	e.global_position = Vector3(x, 0.05, 0)
	e.connect("wall_slammed", func(en: Node3D, at: Vector3, src: Node3D) -> void: _slams.append([en, at, src]))
	await _ticks(2)
	return e


## Coup venant de +X : le recul pousse l'ennemi vers −X (vers le mur).
func _hit(e: Node3D, kb: float, from_hero := true) -> void:
	var opts := {"team": "hero" if from_hero else "enemy"}
	if from_hero:
		opts["source"] = _hero
	e.set("health", 1000.0)
	Combat.hit(e, 1.0, e.global_position + Vector3(2, 0, 0), kb, opts)


func _ticks(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


func test_finisher_into_a_wall_stuns_for_stun_s() -> void:
	_wall()
	var e := await _spawn(FAUCHEUR, 1.0)
	_hit(e, FINISHER_KB)
	await _ticks(12)
	assert_int(e.get("ai_phase")).is_equal(P.STUNNED)
	assert_int(_slams.size()).is_equal(1)
	assert_object(_slams[0][2]).is_same(_hero)
	assert_float(float(e.get("_stun_left"))).is_greater(0.7)
	assert_object(e.get_node_or_null("StunMark")).is_not_null()


func test_stun_ends_and_mark_disappears() -> void:
	_wall()
	var e := await _spawn(FAUCHEUR, 1.0)
	_hit(e, FINISHER_KB)
	await _ticks(12)
	assert_int(e.get("ai_phase")).is_equal(P.STUNNED)
	await _ticks(70)
	assert_int(e.get("ai_phase")).is_not_equal(P.STUNNED)
	await _ticks(1)
	assert_object(e.get_node_or_null("StunMark")).is_null()


func test_elite_is_stunned_for_elite_stun_s_only() -> void:
	_wall()
	var e := await _spawn(FAUCHEUR, 1.0, true)
	# L'Élite résiste au recul (enemies.json > elite) : il faut un très gros coup (charge de Brèche, 32)
	_hit(e, 40.0)
	await _ticks(12)
	assert_int(e.get("ai_phase")).is_equal(P.STUNNED)
	assert_float(float(e.get("_stun_left"))).is_less_equal(0.5)


func test_combo_hit_into_a_wall_does_not_stun() -> void:
	_wall()
	var e := await _spawn(FAUCHEUR, 0.6)
	_hit(e, COMBO_KB)
	await _ticks(12)
	assert_int(e.get("ai_phase")).is_not_equal(P.STUNNED)
	assert_array(_slams).is_empty()


func test_finisher_without_wall_does_not_stun() -> void:
	var e := await _spawn(FAUCHEUR, 1.0)
	_hit(e, FINISHER_KB)
	await _ticks(20)
	assert_int(e.get("ai_phase")).is_not_equal(P.STUNNED)
	assert_array(_slams).is_empty()


func test_push_from_an_enemy_blast_does_not_stun() -> void:
	_wall()
	var e := await _spawn(FAUCHEUR, 1.0)
	_hit(e, FINISHER_KB, false)
	await _ticks(12)
	assert_int(e.get("ai_phase")).is_not_equal(P.STUNNED)


func test_wall_too_far_for_the_push_does_not_stun() -> void:
	# 14 m/s retombe de 30 m/s² : à 6 m du mur, le recul est éteint avant d'arriver
	_wall()
	var e := await _spawn(FAUCHEUR, 6.0)
	_hit(e, FINISHER_KB)
	await _ticks(30)
	assert_array(_slams).is_empty()


func test_petard_hit_with_lit_fuse_is_not_stunned() -> void:
	_wall()
	var e := await _spawn(PETARD, 1.0)
	e.call("set_phase", P.MOVE)
	e.set("_fuse", 5.0)
	e.call("set_phase", P.WINDUP)
	_hit(e, FINISHER_KB)
	await _ticks(12)
	# Sans cible (héros hors de l'arbre), le Pétard renonce à sa mèche ; il ne doit pas être étourdi pour autant
	assert_int(e.get("ai_phase")).is_not_equal(P.STUNNED)
	assert_array(_slams).is_empty()
