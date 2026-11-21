extends GdUnitTestSuite
## Plan multijoueur E03c : gemmes d'XP attirées par le héros vivant le plus proche (GDD XP & niveaux R2, R3), butin
## individuel servi à l'emplacement de son propriétaire, orbe renvoyé crédité au héros qui l'a renvoyé.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const XpGemScript := preload("res://src/gameplay/progression/xp_gem.gd")
const LootPickup := preload("res://src/gameplay/economy/loot_pickup.gd")
const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")

## Deux héros à 24 m l'un de l'autre : au-delà de la distance de partage (15 m), chacun garde ses gemmes.
const LEFT := Vector3(-12.0, 0.1, 0.0)
const RIGHT := Vector3(12.0, 0.1, 0.0)

var fixture: RefCounted
var arena: Node
var server: Node
var local: Node3D
var other: Node3D


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", Fixture.party(1, 1, false), "coop")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 2)
	local = server.call("hero_in_slot", 1) as Node3D
	other = server.call("hero_in_slot", 2) as Node3D
	local.global_position = LEFT
	other.global_position = RIGHT
	await get_tree().physics_frame


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _drop_gem_at(pos: Vector3) -> Node3D:
	var gem := XpGemScript.new() as Node3D
	gem.set("value", 1)
	gem.position = Vector3(pos.x, 0.6, pos.z)
	arena.add_child(gem)
	return gem


func test_gem_next_to_second_hero_gives_xp_to_second_hero() -> void:
	# Arrange
	var xp_local := int(local.get("xp"))
	var xp_other := int(other.get("xp"))
	# Act : la gemme tombe à côté du héros 2 (loin du héros local, premier du groupe)
	_drop_gem_at(other.global_position + Vector3(0.5, 0.0, 0.0))
	for i in 60:
		await get_tree().physics_frame
	# Assert
	assert_int(get_tree().get_nodes_in_group("xp_gem").size()).is_equal(0)
	assert_int(int(other.get("xp"))).is_equal(xp_other + 1)
	assert_int(int(local.get("xp"))).is_equal(xp_local)


func test_gem_ignores_dead_local_hero_when_an_ally_is_alive() -> void:
	# Arrange : le héros local (premier du groupe) tombe vraiment sous les coups ; la gemme est à côté de lui,
	# le héros 2 est vivant mais loin
	Combat.hit(local, 100000.0, local.global_position + Vector3(0.0, 0.0, 1.0), 0.0, {"team": "enemy", "type": "physique"})
	assert_bool(bool(local.get("_dead"))).is_true()
	var gem := _drop_gem_at(local.global_position + Vector3(0.5, 0.0, 0.0))
	var xp_other := int(other.get("xp"))
	# Act
	for i in 10:
		await get_tree().physics_frame
	# Assert : elle ne vole pas vers le héros mort et attend au sol (hors du rayon du héros vivant)
	assert_bool(is_instance_valid(gem)).is_true()
	assert_bool(bool(gem.get("magnetized"))).is_false()
	assert_int(int(other.get("xp"))).is_equal(xp_other)


func test_gems_share_one_hero_lookup_per_tick() -> void:
	# Arrange : beaucoup de gemmes au sol, loin des héros
	for i in 100:
		_drop_gem_at(Vector3(-20.0 + 0.4 * float(i % 10), 0.0, -20.0 + 0.4 * float(i / 10)))
	await get_tree().physics_frame
	var before := int(XpGemScript.cache_refreshes)
	# Act
	for i in 10:
		await get_tree().physics_frame
	# Assert : la liste des héros est relue une fois par tick, pas une fois par gemme et par tick
	assert_int(int(XpGemScript.cache_refreshes) - before).is_less_equal(10)


func test_loot_of_an_empty_slot_stays_on_the_ground() -> void:
	# Arrange : un lot d'or pour l'emplacement 3 (aucun joueur) juste à côté du héros local
	var gold_1 := int((server.call("wallet", 1) as RefCounted).call("amount", "gold"))
	var gold_3 := int((server.call("wallet", 3) as RefCounted).call("amount", "gold"))
	var made: Array = LootPickup.spawn(arena, local.global_position + Vector3(0.5, 0.5, 0.0), {"gold": 5}, server, 3)
	# Act
	for i in 30:
		await get_tree().physics_frame
	# Assert : personne ne le ramasse (il n'appartient pas au héros local)
	assert_int(int((server.call("wallet", 1) as RefCounted).call("amount", "gold"))).is_equal(gold_1)
	assert_int(int((server.call("wallet", 3) as RefCounted).call("amount", "gold"))).is_equal(gold_3)
	var still_there := is_instance_valid(made[0])
	assert_bool(still_there).is_true()
	if still_there:
		assert_object(made[0].call("_owner_hero")).is_null()


func test_loot_is_dropped_for_each_registered_slot() -> void:
	# Arrange / Act
	var slots: Array[int] = LootPickup.player_slots(server)
	var made: Array = LootPickup.spawn(arena, RIGHT + Vector3(0.5, 0.5, 0.0), {"gold": 5}, server, 2)
	await get_tree().physics_frame
	# Assert : un butin par emplacement inscrit ; celui de l'emplacement 2 appartient au héros 2
	assert_array(slots).is_equal([1, 2])
	assert_int(made.size()).is_greater(0)
	assert_object(made[0].call("_owner_hero")).is_same(other)


func test_reflected_orb_credits_the_hero_who_reflected_it() -> void:
	# Arrange
	var orb := ProjectileScript.new() as Node3D
	orb.position = RIGHT + Vector3(0.0, 1.0, 1.0)
	arena.add_child(orb)
	await get_tree().physics_frame
	# Act : le héros 2 renvoie l'orbe
	orb.call("reflect", Vector3.FORWARD, other)
	# Assert
	assert_bool(bool(orb.get("reflected"))).is_true()
	assert_object(orb.get("_player")).is_same(other)
