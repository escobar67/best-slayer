extends GdUnitTestSuite
## Couvre : Fissureur (2026-12-11, GDD IA ennemie § Les types) — la fissure s'ouvre devant lui vers le héros, le front
## touche chaque héros une seule fois (éruption, feu), la brûlure ne fait que des dégâts doux, un héros décalé hors
## de la ligne n'est pas touché, une préparation interrompue n'ouvre aucune fissure.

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


func _eruptions() -> Array:
	return arena.hero.hits.filter(func(h: Dictionary) -> bool: return str(h["tag"]) == "fissure")


## Le Fissureur à 6 m, face au héros, attaque tout de suite.
func _ready_to_strike(at: Vector3) -> Node3D:
	var e: Node3D = arena.spawn("fissureur", at)
	await arena.ticks(2)
	e.set("_cooldown", 0.0)
	return e


func test_fissure_hits_the_hero_in_line_once_with_fire() -> void:
	var e := await _ready_to_strike(Vector3(0, 0, -6.0))
	await arena.ticks(150)   # apparition, préparation ~0,9 s, course du front 0,3 s
	var hits := _eruptions()
	assert_int(hits.size()).is_equal(1)
	assert_str(str(hits[0]["type"])).is_equal("feu")
	assert_int(int(hits[0]["amount"])).is_equal(int(e.get("damage")))


func test_burn_after_eruption_is_soft_only() -> void:
	await _ready_to_strike(Vector3(0, 0, -6.0))
	await arena.ticks(200)
	var burns: Array = arena.hero.hits.filter(func(h: Dictionary) -> bool: return str(h["tag"]) == "fissure_burn")
	assert_int(burns.size()).is_greater(0)
	for b: Dictionary in burns:
		assert_int(int(b["amount"])).is_less(int(_eruptions()[0]["amount"]))


func test_hero_beside_the_line_is_not_hit() -> void:
	var e := await _ready_to_strike(Vector3(0, 0, -6.0))
	# La ligne se fige après turn_lock_fraction de la préparation : le héros se décale ensuite de 2,5 m
	await arena.ticks(60)
	assert_int(int(e.get("ai_phase"))).is_equal(P.WINDUP)
	e.set("turn_lock_fraction", 0.0)
	arena.hero.global_position = Vector3(2.5, 0, 0)
	await arena.ticks(60)
	assert_int(_eruptions().size()).is_equal(0)


func test_interrupted_windup_opens_no_fissure() -> void:
	var e := await _ready_to_strike(Vector3(0, 0, -6.0))
	await arena.ticks(40)
	assert_int(int(e.get("ai_phase"))).is_equal(P.WINDUP)
	e.call("set_phase", P.RECOVER)
	await arena.ticks(90)
	assert_int(arena.hero.hits.size()).is_equal(0)
