extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-06 (R5) — le Cracheur ne tire qu'avec une ligne de vue ; CA-07 — orbe renvoyé.
## Story ia-004.

const Rng := preload("res://src/core/rng.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

var arena: Node3D


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(5)
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	await arena.ticks(2)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _count_windups(e: Node3D) -> Array:
	var n := [0]
	e.connect("ai_phase_changed", func(p: int, _t: int) -> void:
		if p == P.WINDUP:
			n[0] += 1)
	return n


func test_with_line_of_sight_it_fires() -> void:
	var e: Node3D = arena.spawn("cracheur", Vector3(0, 0, -9))
	var windups := _count_windups(e)
	await arena.ticks(200)  # premier tir entre 1 et 2 s, préparation ~0,6 s
	assert_int(windups[0]).is_greater(0)


func test_without_line_of_sight_it_holds_fire_and_repositions() -> void:
	arena.add_box(Vector3(0, 2, -4.5), Vector3(30, 4, 0.6))  # mur entre le Cracheur et le héros
	var e: Node3D = arena.spawn("cracheur", Vector3(0, 0, -9))
	var windups := _count_windups(e)
	await arena.ticks(200)
	assert_int(windups[0]).is_equal(0)
	var start: float = (e.global_position - arena.hero.global_position).length()
	await arena.ticks(150)  # bloqué depuis plus de 3 s : il se rapproche
	assert_int(windups[0]).is_equal(0)
	var later: float = (e.global_position - arena.hero.global_position).length()
	assert_float(later).is_less(start - 1.0)


func _orb_towards_hero(reflected: bool) -> Node3D:
	var orb := ProjectileScript.new() as Node3D
	orb.set("direction", Vector3(0, 0, 1))
	orb.set("speed", 11.0)
	orb.set("damage", 10.0)
	arena.add_child(orb)
	orb.global_position = Vector3(0, 1.0, -2.0)
	if reflected:
		orb.call("reflect", Vector3(0, 0, 1))
	return orb


func test_orb_hits_hero_with_rift_damage() -> void:
	_orb_towards_hero(false)
	await arena.ticks(20)
	assert_int(arena.hero.hits.size()).is_equal(1)
	assert_str(str(arena.hero.hits[0]["type"])).is_equal("faille")


func test_reflected_orb_never_hits_a_hero() -> void:
	var orb := _orb_towards_hero(true)
	assert_float(float(orb.get("speed"))).is_equal_approx(11.0 * 1.8, 0.001)
	assert_float(float(orb.get("damage"))).is_equal_approx(20.0, 0.001)
	assert_bool(orb.is_in_group("enemy_projectile")).is_false()
	await arena.ticks(20)
	assert_int(arena.hero.hits.size()).is_equal(0)


func test_reflected_orb_deals_double_damage_to_enemy() -> void:
	var target: Node3D = arena.spawn("rouillard", Vector3(0, 0, 3))
	await arena.ticks(2)
	var before: float = target.get("health")
	_orb_towards_hero(true)
	await arena.ticks(40)
	# 10 × 2 = 20 faille, Rouillard sans résistance à la faille
	assert_float(before - float(target.get("health"))).is_equal_approx(20.0, 0.01)
