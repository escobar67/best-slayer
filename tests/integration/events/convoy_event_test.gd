extends GdUnitTestSuite
## Convoi Écrasé dans la vraie arène (GDD Événements aléatoires, R2, R3 ; CA-04) : piller paie et déclenche une
## embuscade ; escorter fait avancer le convoi et paie plus, avec une offre ; ignoré, il disparaît sans coût.

const Rng := preload("res://src/core/rng.gd")
const EventRules := preload("res://src/gameplay/events/event_rules.gd")

var arena: Node
var wm: Node
var director: Node
var player: Node3D
var _saved_dir := ""
var _saved_profile := {}
var _dir := ""


## Le profil réel n'est jamais touché : dossier de test et profil neuf.
func before_test() -> void:
	_saved_dir = ProfileService.dir
	_saved_profile = ProfileService.profile
	_dir = "user://test_convoy_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	ProfileService.dir = _dir
	ProfileService.profile = ProfileService.new_profile()
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	director = wm.get("events")
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	ProfileService.dir = _saved_dir
	ProfileService.profile = _saved_profile
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func _gold() -> int:
	return int((wm.get("server").call("wallet", 1) as RefCounted).call("amount", "gold"))


func _convoy_cfg() -> Dictionary:
	return (director.get("cfg")["events"] as Dictionary)["convoi_ecrase"]


func _wave_enemies() -> int:
	return get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool: return arena.is_ancestor_of(e)).size()


## Le convoi se pose comme point d'intérêt, avec son épave et sans socle.
func test_convoy_spawns_a_wreck_point_of_interest() -> void:
	# Act
	assert_bool(bool(director.call("start_event", "convoi_ecrase"))).is_true()
	var time_left := float(director.get("time_left"))
	await get_tree().process_frame
	# Assert
	var node: Node = director.call("convoy")
	assert_object(node).is_not_null()
	assert_str(str(node.name)).is_equal("EventConvoy")
	assert_object(node.get_node_or_null("ConvoyWreck")).is_not_null()
	assert_float(time_left).is_equal(float(_convoy_cfg()["seconds"]))


## Piller : l'or du pillage tout de suite, le convoi disparaît, l'embuscade s'annonce puis surgit (pendant la pause).
func test_looting_pays_now_and_triggers_an_ambush() -> void:
	# Arrange : pause après la vague 3
	wm.set("current_wave", 3)
	wm.call("_enter", 2)   # Phase.BREAK
	director.set("event_wave", 3)
	director.call("start_event", "convoi_ecrase")
	var gold_before := _gold()
	var enemies_before := _wave_enemies()
	var looted := []
	director.connect("convoy_looted", func(slot: int, gold: int) -> void: looted.append([slot, gold]))
	# Act
	var answer: Dictionary = director.call("request_loot", player)
	# Assert : payé, parti
	var expected := EventRules.convoy_loot_gold(3, _convoy_cfg())
	assert_bool(bool(answer["ok"])).is_true()
	assert_int(_gold()).is_equal(gold_before + expected)
	assert_array(looted).contains_exactly([[1, expected]])
	assert_str(str(director.get("active_id"))).is_empty()
	# Assert : les anneaux d'arrivée, puis les ennemis
	var count := EventRules.convoy_ambush_count(3, _convoy_cfg())
	assert_int((wm.get("_announced") as Array).size()).is_equal(count)
	for i in 60:
		await get_tree().physics_frame
	assert_int(_wave_enemies()).is_equal(enemies_before + count)


## Un second pillage est refusé : le convoi n'est plus là.
func test_convoy_cannot_be_looted_twice() -> void:
	# Arrange
	director.call("start_event", "convoi_ecrase")
	director.call("request_loot", player)
	var gold_before := _gold()
	# Act
	var second: Dictionary = director.call("request_loot", player)
	# Assert
	assert_bool(bool(second["ok"])).is_false()
	assert_str(str(second["reason"])).is_equal("no_convoy")
	assert_int(_gold()).is_equal(gold_before)


## Escorter : héros à côté, le convoi avance ; loin, il s'arrête.
func test_convoy_moves_only_while_escorted() -> void:
	# Arrange
	director.call("start_event", "convoi_ecrase")
	var node := director.call("convoy") as Node3D
	var start := node.global_position
	player.global_position = start + Vector3(1.5, 0.0, 0.0)
	# Act
	for i in 20:
		await get_tree().physics_frame
	var progress := float(director.get("convoy_progress"))
	player.global_position = start + Vector3(40.0, 0.0, 40.0)
	await get_tree().physics_frame
	var held := float(director.get("convoy_progress"))
	for i in 20:
		await get_tree().physics_frame
	# Assert
	assert_float(progress).is_greater(0.0)
	assert_float(node.global_position.distance_to(start)).is_greater(0.0)
	assert_float(float(director.get("convoy_progress"))).is_equal_approx(held, 0.0001)


## Escorte menée à bout : l'or de l'escorte (plus que le pillage), une offre d'objets, et pas d'embuscade.
func test_escort_to_the_end_pays_more_and_opens_an_offer() -> void:
	# Arrange : le convoi est presque arrivé, le héros à côté
	director.set("event_wave", 3)
	director.call("start_event", "convoi_ecrase")
	var node := director.call("convoy") as Node3D
	var gold_before := _gold()
	var escorted := []
	director.connect("convoy_escorted", func(slot: int, gold: int) -> void: escorted.append([slot, gold]))
	director.set("convoy_progress", float(_convoy_cfg()["escort_distance"]) - 0.001)
	player.global_position = node.global_position + Vector3(1.0, 0.0, 0.0)
	# Act
	for i in 4:
		await get_tree().physics_frame
	await get_tree().process_frame
	# Assert
	var expected := EventRules.convoy_escort_gold(3, _convoy_cfg())
	assert_array(escorted).contains_exactly([[1, expected]])
	assert_int(_gold()).is_equal(gold_before + expected)
	assert_str(str(director.get("active_id"))).is_empty()
	assert_int((wm.get("_announced") as Array).size()).is_equal(0)
	var offers: Node = arena.get_node("LevelUpUI")
	assert_bool(bool(offers.get("_open")) or int(offers.call("pending_count")) > 0).is_true()


## R3 / CA-04 : un convoi ignoré disparaît à la fin de son temps, sans or ni embuscade.
func test_ignored_convoy_expires_without_cost() -> void:
	# Arrange
	director.call("start_event", "convoi_ecrase")
	var node: Node = director.call("convoy")
	player.global_position = (node as Node3D).global_position + Vector3(30.0, 0.0, 30.0)
	var gold_before := _gold()
	director.set("time_left", 0.01)
	# Act
	await get_tree().physics_frame
	await get_tree().physics_frame
	await get_tree().process_frame
	# Assert
	assert_str(str(director.get("active_id"))).is_empty()
	assert_bool(is_instance_valid(node) and not node.is_queued_for_deletion()).is_false()
	assert_int(_gold()).is_equal(gold_before)
	assert_int((wm.get("_announced") as Array).size()).is_equal(0)
