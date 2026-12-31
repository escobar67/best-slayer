extends GdUnitTestSuite
## Intégration : butin au sol, crédité au ramassage seulement.
## Couvre : GDD Monnaies & matériaux (n° 20) règles 2, 3 et 7 ; cas limite « mort pendant le ramassage ».
## Story : production/epics/monnaies-et-materiaux/story-003-butin-au-sol.md

const Arena := preload("res://src/levels/arena/arena.tscn")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const LootPickup := preload("res://src/gameplay/economy/loot_pickup.gd")

const FAR := Vector3(14, 0, 14)

var arena: Node3D
var server: Node
var director: Node3D
var hero: Node3D


func before_test() -> void:
	var previous_mode := MatchSettings.mode
	MatchSettings.mode = "complete"
	arena = Arena.instantiate()
	add_child(arena)
	MatchSettings.mode = previous_mode
	server = arena.get_node("MatchServer")
	director = arena.get_node("WaveManager")
	hero = arena.get_node("Player")
	director.current_wave = 1
	director._enter(director.Phase.WAVE)


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func _pickups() -> Array:
	return get_tree().get_nodes_in_group(LootPickup.GROUP).filter(
		func(n: Node) -> bool: return not n.is_queued_for_deletion())


func _kill(entry: Dictionary, at: Vector3) -> void:
	director._spawn_enemy(entry, at)
	var enemy := director.get_child(director.get_child_count() - 1) as Node3D
	Combat.hit(enemy, 10000.0, hero.global_position, 0.0, {"team": "hero", "source": hero})


func test_elite_kill_leaves_gold_and_materials_on_the_ground_uncredited() -> void:
	_kill({"type": "faucheur", "elite": true, "affix": "incendiaire"}, FAR)
	var by_resource := {}
	for p: Node in _pickups():
		by_resource[str(p.get("resource"))] = int(p.get("value"))
	# F1 : ceil(12 × 1,04) = 13 or ; ferrite garantie ; Incendiaire → Cendre
	assert_dict(by_resource).is_equal({"gold": 13, "ferrite": 1, "ash": 1})
	assert_int(server.wallet(1).amount("gold")).is_equal(40)
	assert_int(server.wallet(1).amount("ash")).is_equal(0)


func test_collect_credits_the_wallet_exactly_once() -> void:
	var made := LootPickup.spawn(director, FAR, {"gold": 13, "sap": 2}, server)
	assert_int(made.size()).is_equal(2)
	for p: Node in made:
		p.call("collect")
		p.call("collect")
	assert_int(server.wallet(1).amount("gold")).is_equal(53)
	assert_int(server.wallet(1).amount("sap")).is_equal(2)
	await get_tree().process_frame
	assert_array(_pickups()).is_empty()


func test_nearby_gold_merges_into_one_lot_and_distant_gold_does_not() -> void:
	LootPickup.spawn(director, FAR, {"gold": 2}, server)
	LootPickup.spawn(director, FAR + Vector3(1, 0, 0), {"gold": 3}, server)
	LootPickup.spawn(director, -FAR, {"gold": 4}, server)
	var values: Array = _pickups().map(func(p: Node) -> int: return int(p.get("value")))
	values.sort()
	assert_array(values).is_equal([4, 5])


func test_ground_never_holds_more_than_the_configured_number_of_pickups() -> void:
	var limit := int(GameData.get_domain("currencies")["pickup"]["max_on_ground"])
	for i in limit + 25:
		LootPickup.spawn(director, Vector3(-22 + (i % 12) * 4.0, 0, -22 + (i / 12) * 4.0), {"gold": 1}, server)
	assert_int(_pickups().size()).is_less_equal(limit)
	var total := 0
	for p: Node in _pickups():
		total += int(p.get("value"))
	assert_int(total).is_equal(limit + 25)


func test_pickup_inside_the_pickup_radius_flies_to_the_hero_and_is_credited() -> void:
	var near := hero.global_position + Vector3(1.5, 0, 0)
	LootPickup.spawn(director, near, {"rift_dust": 1}, server)
	LootPickup.spawn(director, FAR, {"gold": 9}, server)
	for i in 40:
		await get_tree().physics_frame
	assert_int(server.wallet(1).amount("rift_dust")).is_equal(1)
	assert_int(server.wallet(1).amount("gold")).is_equal(40)
	assert_int(_pickups().size()).is_equal(1)


func test_end_of_wave_pulls_all_loot_to_the_hero() -> void:
	LootPickup.spawn(director, FAR, {"gold": 9}, server)
	director._enter(director.Phase.BREAK)
	assert_bool(_pickups()[0].get("magnetized")).is_true()
	for i in 120:
		await get_tree().physics_frame
	assert_int(server.wallet(1).amount("gold")).is_equal(49)


func test_dead_hero_keeps_loot_on_the_ground_until_respawn() -> void:
	LootPickup.spawn(director, hero.global_position + Vector3(1.0, 0, 0), {"gold": 9}, server)
	hero.set("_dead", true)
	for i in 30:
		await get_tree().physics_frame
	assert_int(_pickups().size()).is_equal(1)
	assert_int(server.wallet(1).amount("gold")).is_equal(40)
	hero.set("_dead", false)
	for i in 40:
		await get_tree().physics_frame
	assert_int(server.wallet(1).amount("gold")).is_equal(49)


func test_client_pickup_disappears_without_crediting() -> void:  # CA-05
	var made := LootPickup.spawn(director, FAR, {"gold": 13}, server)
	Rng.authority_override = 0
	made[0].call("collect")
	Rng.authority_override = -1
	assert_int(server.wallet(1).amount("gold")).is_equal(40)


func test_boss_reward_is_dropped_already_attracted() -> void:
	LootPickup.drop_for_boss(director, server, null, 10)
	var resources: Array = _pickups().map(func(p: Node) -> String: return str(p.get("resource")))
	assert_array(resources).contains(["gold", "ferrite", "bones", "rift_dust"])
	for p: Node in _pickups():
		assert_bool(p.get("magnetized")).is_true()
	assert_int(server.wallet(1).amount("rift_dust")).is_equal(0)


## Chaque ressource a sa forme : on la reconnaît au sol sans lire sa couleur (daltonisme).
func test_each_resource_has_its_own_shape_on_the_ground() -> void:
	var shapes := {}
	for id: String in ["gold", "ferrite", "ash", "sap", "bones", "rift_dust"]:
		var pickup := auto_free(LootPickup.new()) as Node3D
		pickup.set("resource", id)
		add_child(pickup)
		var mesh := (pickup.get("_mesh") as MeshInstance3D).mesh
		assert_int(mesh.get_faces().size() / 3).override_failure_message(id).is_between(8, 400)
		shapes[mesh] = id
	assert_int(shapes.size()).is_equal(6)


## Un ennemi tué sur une estrade : son butin se voit posé dessus, pas enterré dedans.
func test_loot_on_a_platform_is_shown_on_top_of_it() -> void:
	var slab := auto_free(StaticBody3D.new()) as StaticBody3D
	var cs := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(2.0, 0.6, 2.0)
	cs.shape = box
	slab.add_child(cs)
	slab.position = Vector3(300, 0.3, 300)
	add_child(slab)
	await get_tree().physics_frame
	await get_tree().physics_frame
	for script: GDScript in [LootPickup, preload("res://src/gameplay/progression/xp_gem.gd")]:
		var item := auto_free(script.new()) as Node3D
		item.position = Vector3(300, 0.5, 300)
		add_child(item)
		assert_float((item.get("_mesh") as MeshInstance3D).global_position.y).is_greater(0.6)
