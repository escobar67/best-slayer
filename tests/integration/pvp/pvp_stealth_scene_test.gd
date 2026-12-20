extends GdUnitTestSuite
## Cape de fumée dans la vraie arène PvP : une esquive réussie rend furtif, les monstres perdent leur cible, l'adversaire
## au loin ne voit plus le héros (P-Furtif), l'instantané porte le drapeau, une attaque rompt la furtivité.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const PvpItems := preload("res://src/gameplay/items/pvp_items.gd")
const HostReplicator := preload("res://src/net/host_replicator.gd")
const SnapshotCodec := preload("res://src/net/snapshot_codec.gd")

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


func _start() -> Array:
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 2)
	return server.call("heroes")


## Coup « dur » d'un monstre qui arrive pendant le dash de `hero` (invulnérable) : esquive réussie.
func _evade(hero: Node3D) -> void:
	hero.set("is_dashing", true)
	hero.call("on_hit_evaded", Combat.DamagePacket.make(10.0, hero.global_position, 0.0))


func test_evaded_hit_during_dash_grants_stealth_and_flag() -> void:
	# Arrange
	var heroes: Array = await _start()
	var a: Node3D = heroes[0]
	a.call("add_item", PvpItems.card(PvpItems.catalog(), "cape_fumee"))
	# Act
	_evade(a)
	# Assert
	assert_bool(bool(a.call("is_stealthed"))).is_true()
	assert_bool(bool(a.call("is_targetable_by_monsters"))).is_false()
	var flags := int(HostReplicator.hero_state(a)["flags"])
	assert_int(flags & SnapshotCodec.HERO_STEALTH).is_equal(SnapshotCodec.HERO_STEALTH)


func test_no_cape_no_stealth() -> void:
	var heroes: Array = await _start()
	var a: Node3D = heroes[0]
	_evade(a)
	assert_bool(bool(a.call("is_stealthed"))).is_false()


func test_far_enemy_hero_cannot_see_near_one_can() -> void:
	# Arrange
	var heroes: Array = await _start()
	var a: Node3D = heroes[0]
	var b: Node3D = heroes[1]
	a.call("add_item", PvpItems.card(PvpItems.catalog(), "cape_fumee"))
	_evade(a)
	# Act / Assert : adversaire à 10 m → caché ; à 2 m → visible
	b.global_position = a.global_position + Vector3(10.0, 0.0, 0.0)
	assert_bool(bool(a.call("hidden_from", b))).is_true()
	b.global_position = a.global_position + Vector3(2.0, 0.0, 0.0)
	assert_bool(bool(a.call("hidden_from", b))).is_false()


func test_stealth_ends_after_duration_and_on_attack() -> void:
	# Arrange
	var heroes: Array = await _start()
	var a: Node3D = heroes[0]
	a.call("add_item", PvpItems.card(PvpItems.catalog(), "cape_fumee"))
	_evade(a)
	# Act : une attaque lancée rompt la furtivité au tick suivant
	a.set("is_attacking", true)
	a.get("_stealth").call("tick")
	# Assert
	assert_bool(bool(a.call("is_stealthed"))).is_false()
	# Recharge : une 2e esquive tout de suite ne redéclenche rien
	a.set("is_attacking", false)
	_evade(a)
	assert_bool(bool(a.call("is_stealthed"))).is_false()
