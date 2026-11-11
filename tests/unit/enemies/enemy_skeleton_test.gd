extends GdUnitTestSuite
## Couvre : GDD IA ennemie — Apparition (0,3 s sans attaque), Étourdi, signal de phase, autorité serveur. Story ia-001.

const Rng := preload("res://src/core/rng.gd")
const EnemyPhases := preload("res://src/gameplay/enemies/enemy_phases.gd")
const P := EnemyPhases.Phase
const ROUILLARD := "res://src/gameplay/enemies/enemy.tscn"

var _changes: Array = []


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(42)
	_changes = []


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _spawn() -> Node3D:
	var e: Node3D = auto_free((load(ROUILLARD) as PackedScene).instantiate())
	add_child(e)
	e.connect("ai_phase_changed", func(p: int, tick: int) -> void: _changes.append([p, tick]))
	return e


func _ticks(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


func test_new_enemy_starts_in_spawn_phase() -> void:
	var e := _spawn()
	assert_int(e.get("ai_phase")).is_equal(P.SPAWN)


func test_spawn_phase_ends_after_spawn_time_into_move() -> void:
	var e := _spawn()
	await _ticks(10)
	assert_int(e.get("ai_phase")).is_equal(P.SPAWN)
	await _ticks(15)
	assert_int(e.get("ai_phase")).is_equal(P.MOVE)
	assert_int(_changes.size()).is_equal(1)
	assert_int(_changes[0][0]).is_equal(P.MOVE)
	assert_int(e.get("phase_start_tick")).is_equal(_changes[0][1])


func test_stun_freezes_then_returns_to_move() -> void:
	var e := _spawn()
	await _ticks(25)
	e.call("stun", 0.2)
	assert_int(e.get("ai_phase")).is_equal(P.STUNNED)
	await _ticks(6)
	assert_int(e.get("ai_phase")).is_equal(P.STUNNED)
	await _ticks(10)
	assert_int(e.get("ai_phase")).is_equal(P.MOVE)


func test_invalid_transition_is_refused() -> void:
	var e := _spawn()
	assert_bool(e.call("set_phase", P.ACTIVE)).is_false()
	assert_int(e.get("ai_phase")).is_equal(P.SPAWN)


func test_client_never_runs_ai() -> void:
	Rng.authority_override = 0
	var e := _spawn()
	await _ticks(25)
	assert_int(e.get("ai_phase")).is_equal(P.SPAWN)
	assert_int(e.get("ticks_alive")).is_equal(0)


func test_death_enters_dead_phase() -> void:
	var e := _spawn()
	e.call("_die", false)
	assert_int(e.get("ai_phase")).is_equal(P.DEAD)
	assert_bool(e.get("is_dead")).is_true()
