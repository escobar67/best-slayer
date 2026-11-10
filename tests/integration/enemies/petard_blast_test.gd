extends GdUnitTestSuite
## Couvre : GDD IA ennemie CA-09 (F5) — Pétard tué avant / pendant sa mèche, explosion héros + ennemis, crédit.
## Story ia-004.

const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const EnemyTestArena := preload("res://tests/integration/enemies/fixtures/enemy_test_arena.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase

var arena: Node3D


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(9)
	arena = auto_free(EnemyTestArena.new())
	add_child(arena)
	await arena.ticks(2)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _kill(e: Node3D) -> void:
	Combat.hit(e, 1000.0, arena.hero.global_position, 0.0, {"team": "hero", "source": arena.hero})


func test_killed_before_fuse_does_not_explode() -> void:
	var petard: Node3D = arena.spawn("petard", Vector3(0, 0, -2.0))
	await arena.ticks(2)
	_kill(petard)
	await arena.ticks(5)
	assert_int(arena.hero.hits.size()).is_equal(0)


func test_killed_during_fuse_explodes_on_heroes_and_enemies_with_credit() -> void:
	var petard: Node3D = arena.spawn("petard", Vector3(0, 0, -2.0))
	var neighbour: Node3D = arena.spawn("bastion", Vector3(1.5, 0, -2.0))
	await arena.ticks(2)
	petard.call("set_phase", P.MOVE)
	petard.call("set_phase", P.WINDUP)
	petard.set("_fuse", 5.0)
	var hp_before: float = neighbour.get("health")
	_kill(petard)
	await arena.ticks(3)
	assert_int(arena.hero.hits.size()).is_equal(1)
	assert_int(int(arena.hero.hits[0]["amount"])).is_equal(30)
	assert_str(str(arena.hero.hits[0]["type"])).is_equal("feu")
	# Bastion : dégât de zone (le bouclier ne compte pas), feu non réduit par l'armure → 30
	assert_float(hp_before - float(neighbour.get("health"))).is_equal_approx(30.0, 0.01)
	assert_object(neighbour.get("killer")).is_same(arena.hero)


func test_fuse_runs_out_and_petard_dies_exploding_without_credit() -> void:
	var petard: Node3D = arena.spawn("petard", Vector3(0, 0, -2.0))
	var neighbour: Node3D = arena.spawn("bastion", Vector3(1.5, 0, -2.0))
	await arena.ticks(60)  # apparition 0,3 s puis mèche ~1 s
	await arena.ticks(60)
	assert_bool(not is_instance_valid(petard) or bool(petard.get("is_dead"))).is_true()
	# Le Bastion voisin peut aussi frapper le héros (physique) : on ne compte que l'explosion
	var fire_hits: Array = arena.hero.hits.filter(func(h: Dictionary) -> bool: return h["type"] == "feu")
	assert_int(fire_hits.size()).is_equal(1)
	assert_object(neighbour.get("killer")).is_null()
