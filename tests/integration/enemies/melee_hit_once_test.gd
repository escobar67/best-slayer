extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-02 (R3) — le bond du Rouillard touche 1 fois, 0 si le héros dashe. Story ia-004.

const Rng := preload("res://src/core/rng.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

var arena: Node3D


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(11)
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	await arena.ticks(2)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


## Fait bondir un Rouillard placé à 2,5 m et renvoie le nombre de coups reçus par le héros pendant ce bond.
func _one_lunge(dash: bool) -> int:
	var e: Node3D = arena.spawn("rouillard", Vector3(0, 0, -2.5))
	var lunges := [0]
	e.connect("ai_phase_changed", func(p: int, _t: int) -> void:
		if p == P.ACTIVE:
			lunges[0] += 1
			arena.hero.invulnerable = dash
		elif p == P.RECOVER:
			arena.hero.invulnerable = false)
	for i in 120:
		await arena.ticks(1)
		if lunges[0] > 0 and int(e.get("ai_phase")) == P.RECOVER:
			break
	assert_int(lunges[0]).is_equal(1)
	return arena.hero.hits.size()


func test_lunge_through_hero_hits_exactly_once() -> void:
	assert_int(await _one_lunge(false)).is_equal(1)
	assert_int(int(arena.hero.hits[0]["amount"])).is_equal(15)
	assert_str(str(arena.hero.hits[0]["type"])).is_equal("physique")


func test_dash_during_lunge_takes_no_hit() -> void:
	assert_int(await _one_lunge(true)).is_equal(0)
