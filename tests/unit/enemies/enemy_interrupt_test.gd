extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-03 (R7, Combat F7) — interruption d'une préparation. Story ia-002.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Telegraph := preload("res://src/gameplay/enemies/telegraph.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

## Recul des 3 coups du combo du Fantassin (assets/data/heroes : combo_knockback = [4, 4, 12])
const COMBO_KB := 4.0
const FINISHER_KB := 12.0

var _interrupted := 0


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(7)
	_interrupted = 0


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _in_windup(scene: String, elite := false) -> Node3D:
	var e: Node3D = auto_free((load(scene) as PackedScene).instantiate())
	e.set("is_elite", elite)
	add_child(e)
	e.connect("interrupted", func(_e: Node3D) -> void: _interrupted += 1)
	e.call("set_phase", P.MOVE)
	e.call("set_phase", P.WINDUP)
	return e


## Coup venant de derrière (+Z) : le bouclier frontal du Bastion ne l'absorbe pas (un coup absorbé n'interrompt rien).
func _hit(e: Node3D, kb: float) -> void:
	Combat.hit(e, 10.0, e.global_position + Vector3(0, 0, 2), kb, {"team": "hero"})


func test_finisher_interrupts_rouillard_windup_into_recover() -> void:
	var e := _in_windup("res://src/gameplay/enemies/enemy.tscn")
	_hit(e, FINISHER_KB)
	assert_int(e.get("ai_phase")).is_equal(P.RECOVER)
	assert_int(_interrupted).is_equal(1)


func test_combo_hit_one_or_two_does_not_interrupt() -> void:
	var e := _in_windup("res://src/gameplay/enemies/enemy.tscn")
	_hit(e, COMBO_KB)
	_hit(e, COMBO_KB)
	assert_int(e.get("ai_phase")).is_equal(P.WINDUP)
	assert_int(_interrupted).is_equal(0)


func test_elite_is_never_interrupted() -> void:
	var e := _in_windup("res://src/gameplay/enemies/enemy.tscn", true)
	_hit(e, 100.0)
	assert_int(e.get("ai_phase")).is_equal(P.WINDUP)


func test_bastion_resists_finisher_but_not_huge_knockback() -> void:
	# kr 0,5 : 12 × 0,5 = 6 < 10 ; 20 × 0,5 = 10 ≥ 10
	var e := _in_windup("res://src/gameplay/enemies/bastion.tscn")
	_hit(e, FINISHER_KB)
	assert_int(e.get("ai_phase")).is_equal(P.WINDUP)
	_hit(e, 20.0)
	assert_int(e.get("ai_phase")).is_equal(P.RECOVER)


func test_petard_fuse_is_not_interruptible() -> void:
	var e := _in_windup("res://src/gameplay/enemies/petard.tscn")
	e.set("health", 1000.0)
	_hit(e, 30.0)
	assert_int(e.get("ai_phase")).is_equal(P.WINDUP)


func test_hit_outside_windup_does_not_interrupt() -> void:
	assert_bool(Telegraph.interrupts(false, 50.0, 0.0, false, true, 10.0)).is_false()


func test_threshold_formula_boundary() -> void:
	assert_bool(Telegraph.interrupts(true, 10.0, 0.0, false, true, 10.0)).is_true()
	assert_bool(Telegraph.interrupts(true, 9.99, 0.0, false, true, 10.0)).is_false()
