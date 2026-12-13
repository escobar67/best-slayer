extends GdUnitTestSuite
## Duel du Débordement dans la vraie arène (prototype local) : deux héros d'équipes de PvP différentes, un coup énorme est
## amorti (au plus 30 % des PV), et un coup entre coéquipiers ne fait rien.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")

var fixture: RefCounted
var arena: Node
var server: Node


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", Fixture.party(1, 1, false), "pvp")


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")
	HitQuery.pvp_active = false


func test_two_pvp_heroes_hit_each_other_with_the_cap() -> void:
	# Arrange
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 2)
	var heroes: Array = server.call("heroes")
	var a: Node3D = heroes[0]
	var b: Node3D = heroes[1]
	assert_bool(HitQuery.pvp_active).is_true()
	assert_str(str(a.get("pvp_team"))).is_not_equal(str(b.get("pvp_team")))
	b.set("health", float(b.get("max_health")))
	# Act : un coup énorme de a vers b
	var dealt := Combat.hit(b, 5000.0, a.global_position, 0.0, {"source": a, "team": "hero", "tag": "test"})
	# Assert : amorti à 30 % des PV au plus
	assert_int(dealt).is_greater(0)
	assert_float(float(b.get("health"))).is_greater_equal(float(b.get("max_health")) * 0.7 - 1.0)
	# Un coéquipier (même équipe) n'est pas touché
	b.set("pvp_team", a.get("pvp_team"))
	var friendly := Combat.hit(b, 5000.0, a.global_position, 0.0, {"source": a, "team": "hero", "tag": "test2"})
	assert_int(friendly).is_equal(0)
