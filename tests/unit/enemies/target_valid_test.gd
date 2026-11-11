extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-05 (R4) — cible plus ciblable, aucune cible → retour au centre sans attaquer. Story ia-003.

const TargetSelector := preload("res://src/gameplay/enemies/target_selector.gd")
const Rng := preload("res://src/core/rng.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

const A := 1
const B := 2


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func test_respawning_target_switches_immediately_despite_cooldown() -> void:
	var s := TargetSelector.new()
	s.pick([{"key": A, "slot": 0, "distance": 2.0, "targetable": true},
			{"key": B, "slot": 1, "distance": 9.0, "targetable": true}], 0.0)
	var picked := s.pick([{"key": A, "slot": 0, "distance": 2.0, "targetable": false},
			{"key": B, "slot": 1, "distance": 9.0, "targetable": true}], 0.1)
	assert_int(picked).is_equal(B)


func test_no_targetable_hero_gives_no_target() -> void:
	var s := TargetSelector.new()
	s.pick([{"key": A, "slot": 0, "distance": 2.0, "targetable": true}], 0.0)
	assert_int(s.pick([{"key": A, "slot": 0, "distance": 2.0, "targetable": false}], 0.5)).is_equal(-1)
	assert_int(s.current_key).is_equal(-1)


func test_enemy_without_target_walks_to_center_and_never_attacks() -> void:
	Rng.authority_override = 1
	Rng.begin_match(3)
	var e: Node3D = auto_free((load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate())
	add_child(e)
	e.global_position = Vector3(6.0, 0.0, 0.0)
	var phases: Array = []
	e.connect("ai_phase_changed", func(p: int, _t: int) -> void: phases.append(p))
	for i in 60:
		await get_tree().physics_frame
	assert_bool(e.call("has_target")).is_false()
	assert_float(e.global_position.x).is_less(6.0)
	assert_bool(phases.has(P.WINDUP)).is_false()


func test_windup_cancelled_when_target_disappears() -> void:
	Rng.authority_override = 1
	Rng.begin_match(3)
	var e: Node3D = auto_free((load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate())
	add_child(e)
	e.call("set_phase", P.MOVE)
	e.call("set_phase", P.WINDUP)
	await get_tree().physics_frame
	await get_tree().physics_frame
	assert_int(e.get("ai_phase")).is_equal(P.RECOVER)
