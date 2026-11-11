extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-11 — Élite Incendiaire (sol en feu marqué 0,3 s avant, 3 s) et Instable (foudre 0,8 s
## après le cercle bleu). Story ia-005.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

var arena: Node3D


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(31)
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	await arena.ticks(2)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _hazards() -> Array:
	return get_tree().get_nodes_in_group("hazard").filter(func(h: Node) -> bool: return arena.is_ancestor_of(h))


func test_incendiaire_attack_leaves_marked_fire_pool() -> void:
	var e: Node3D = arena.spawn("rouillard", Vector3(0, 0, -3.0), true, "incendiaire")
	var attacked := [false]
	e.connect("ai_phase_changed", func(p: int, _t: int) -> void:
		if p == P.RECOVER:
			attacked[0] = true)
	for i in 180:
		await arena.ticks(1)
		if attacked[0]:
			break
	assert_bool(attacked[0]).is_true()
	var pools := _hazards()
	assert_int(pools.size()).is_equal(1)
	var pool: Node = pools[0]
	assert_float(float(pool.get("warn_time"))).is_equal_approx(0.3, 0.001)
	assert_float(float(pool.get("duration"))).is_equal_approx(3.0, 0.001)
	assert_float(float(pool.get("radius"))).is_equal_approx(1.5, 0.001)
	assert_str(str(pool.get("damage_type"))).is_equal("feu")


func test_fire_pool_burns_only_after_warning() -> void:
	var pool := preload("res://src/gameplay/enemies/hazard.gd").new() as Node3D
	pool.set("radius", 1.5)
	pool.set("warn_time", 0.3)
	pool.set("duration", 3.0)
	pool.set("dps", 6.0)
	arena.add_child(pool)
	pool.global_position = Vector3(0, 0.05, 0)
	await arena.ticks(15)
	assert_int(arena.hero.hits.size()).is_equal(0)
	await arena.ticks(10)
	assert_int(arena.hero.hits.size()).is_equal(1)
	assert_int(int(arena.hero.hits[0]["amount"])).is_equal(3)  # 6 feu/s × 0,5 s


func test_instable_death_lightning_arrives_after_08_s() -> void:
	var e: Node3D = arena.spawn("bastion", Vector3(0, 0, -6.0), true, "instable")
	await arena.ticks(2)
	Combat.hit(e, 100000.0, e.global_position + Vector3(0, 0, -2), 0.0, {"team": "hero", "source": arena.hero, "area": true})
	# Le héros se place dans le cercle bleu (3,5 m) juste après la mort
	arena.hero.global_position = Vector3(0, 0, -4.0)
	await arena.ticks(45)
	var lightning: Array = arena.hero.hits.filter(func(h: Dictionary) -> bool: return h["type"] == "foudre")
	assert_int(lightning.size()).is_equal(0)
	await arena.ticks(6)
	lightning = arena.hero.hits.filter(func(h: Dictionary) -> bool: return h["type"] == "foudre")
	assert_int(lightning.size()).is_equal(1)
	assert_int(int(lightning[0]["amount"])).is_equal(25)
