extends GdUnitTestSuite
## Couvre : Fissureur (2026-12-11, GDD IA ennemie § Les types, rôle validé par Juan David) — il s'enfonce dans le
## sol, file sous terre intouchable et caché, ouvre ses fissures là où il va frapper (éruption feu une fois par
## zone, brûlure douce), puis ressort ; une plongée interrompue n'ouvre aucune zone.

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


## Le Fissureur à 6 m du héros, prêt à plonger tout de suite.
func _ready_to_dive(at: Vector3) -> Node3D:
	var e: Node3D = arena.spawn("fissureur", at)
	await arena.ticks(2)
	e.set("_cooldown", 0.0)
	return e


func _wait_phase(e: Node3D, phase: int, max_ticks: int) -> bool:
	for i in max_ticks:
		if int(e.get("ai_phase")) == phase:
			return true
		await arena.ticks(1)
	return false


func test_underground_he_is_hidden_untouchable_and_comes_closer() -> void:
	var e := await _ready_to_dive(Vector3(0, 0, -6.0))
	assert_bool(await _wait_phase(e, P.ACTIVE, 200)).is_true()
	var d0: float = (e.global_position - arena.hero.global_position).length()
	await arena.ticks(20)
	assert_bool(e.call("is_invulnerable_now")).is_true()
	assert_bool((e.get("body") as Node3D).visible).is_false()
	assert_int(int(e.get("collision_layer"))).is_equal(0)
	assert_float((e.global_position - arena.hero.global_position).length()).is_less(d0)


func test_zones_open_under_the_hero_with_fire_once_each() -> void:
	var e := await _ready_to_dive(Vector3(0, 0, -6.0))
	await arena.ticks(330)   # apparition, plongée 0,8 s, 3 zones sous terre ~2,7 s
	var hits := _eruptions()
	assert_int(hits.size()).is_between(1, int(e.get("zone_count")))
	for h: Dictionary in hits:
		assert_str(str(h["type"])).is_equal("feu")
		assert_int(int(h["amount"])).is_equal(int(e.get("damage")))


func test_he_resurfaces_visible_and_vulnerable() -> void:
	var e := await _ready_to_dive(Vector3(0, 0, -6.0))
	assert_bool(await _wait_phase(e, P.RECOVER, 400)).is_true()
	await arena.ticks(2)
	assert_bool(e.call("is_invulnerable_now")).is_false()
	assert_bool((e.get("body") as Node3D).visible).is_true()
	assert_int(int(e.get("collision_layer"))).is_not_equal(0)


func test_burn_after_eruption_is_soft_only() -> void:
	await _ready_to_dive(Vector3(0, 0, -6.0))
	await arena.ticks(400)
	var burns: Array = arena.hero.hits.filter(func(h: Dictionary) -> bool: return str(h["tag"]) == "fissure_burn")
	assert_int(burns.size()).is_greater(0)
	for b: Dictionary in burns:
		assert_int(int(b["amount"])).is_less(int(_eruptions()[0]["amount"]))


func test_interrupted_dive_opens_no_zone() -> void:
	var e := await _ready_to_dive(Vector3(0, 0, -6.0))
	assert_bool(await _wait_phase(e, P.WINDUP, 200)).is_true()
	e.call("set_phase", P.RECOVER)
	await arena.ticks(90)
	assert_int(arena.hero.hits.size()).is_equal(0)
	assert_bool((e.get("body") as Node3D).visible).is_true()
