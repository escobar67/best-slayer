extends GdUnitTestSuite
## Convoi Écrasé dans la vraie arène (GDD Événements aléatoires, R2 : « piller vite/risqué ou escorter long/mieux
## payé » ; R3 : l'ignorer ne coûte rien ; CA-04).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")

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


func _convoy_cfg() -> Dictionary:
	return GameData.get_domain("events")["events"]["convoi_ecrase"]


func _amount(id: String) -> int:
	return int((wm.get("server").call("wallet", 1) as RefCounted).call("amount", id))


func _convoy() -> Area3D:
	return arena.get_node_or_null("EventConvoy") as Area3D


## Le héros se tient à `distance` m du convoi, au sol.
func _place_hero(distance: float) -> void:
	var at := _convoy().global_position
	player.global_position = Vector3(at.x + distance, player.global_position.y, at.z)


func test_convoy_is_placed_with_its_wreck() -> void:
	# Act
	var started := bool(director.call("start_event", "convoi_ecrase"))
	# Assert
	assert_bool(started).is_true()
	assert_object(_convoy()).is_not_null()
	assert_object(_convoy().get_node_or_null("ConvoyWreck")).is_not_null()
	assert_str(str(director.get("active_kind"))).is_equal("convoy")


## Piller : butin versé tout de suite, embuscade annoncée autour du convoi, l'événement se termine.
func test_looting_pays_now_and_calls_an_ambush() -> void:
	# Arrange
	director.set("_wave", 6)
	director.call("start_event", "convoi_ecrase")
	var gold_before := _amount("gold")
	var ferrite_before := _amount("ferrite")
	var announced_before := (wm.get("_announced") as Array).size()
	var loot: Dictionary = _convoy_cfg()["loot_reward"]
	# Act
	var answer: Dictionary = director.call("request_loot", player)
	# Assert
	assert_bool(bool(answer["ok"])).is_true()
	assert_int(_amount("gold")).is_equal(gold_before + int(loot["gold"]))
	assert_int(_amount("ferrite")).is_equal(ferrite_before + int(loot["ferrite"]))
	assert_int((wm.get("_announced") as Array).size() - announced_before).is_equal(4)   # 3 + 6 ÷ 4
	assert_str(str(director.get("active_id"))).is_empty()


## Escorter : le convoi avance seulement avec un héros à portée, puis paie à l'arrivée et se retire.
func test_escorting_moves_the_convoy_and_pays_on_arrival() -> void:
	# Arrange
	director.call("start_event", "convoi_ecrase")
	var start := _convoy().position
	var gold_before := _amount("gold")
	var paid: Dictionary = _convoy_cfg()["escort_reward"]
	var escorted := []
	director.connect("convoy_escorted", func(slot: int, _g: Dictionary) -> void: escorted.append(slot))
	_place_hero(30.0)
	# Act : seul, il ne bouge pas
	director.call("_convoy_tick", 1.0)
	var alone_progress := float(director.get("convoy_progress"))
	# Act : escorté
	_place_hero(1.0)
	director.call("_convoy_tick", 15.0)
	var half := float(director.get("convoy_progress"))
	var moved := _convoy().position.distance_to(start)
	_place_hero(1.0)
	director.call("_convoy_tick", 15.0)
	# Assert
	assert_float(alone_progress).is_equal(0.0)
	assert_float(half).is_equal_approx(0.5, 0.001)
	assert_float(moved).is_equal_approx(7.0, 0.05)
	assert_array(escorted).contains_exactly([1])
	assert_int(_amount("gold")).is_equal(gold_before + int(paid["gold"]))
	assert_str(str(director.get("active_id"))).is_empty()


## Une escorte commencée puis abandonnée assez longtemps perd le convoi, sans rien verser.
func test_abandoned_escort_loses_the_convoy() -> void:
	# Arrange
	director.call("start_event", "convoi_ecrase")
	var gold_before := _amount("gold")
	_place_hero(1.0)
	director.call("_convoy_tick", 2.0)
	_place_hero(30.0)
	# Act
	director.call("_convoy_tick", float(_convoy_cfg()["abandon_seconds"]) - 0.5)
	var still := str(director.get("active_id"))
	director.call("_convoy_tick", 1.0)
	# Assert
	assert_str(still).is_equal("convoi_ecrase")
	assert_str(str(director.get("active_id"))).is_empty()
	assert_int(_amount("gold")).is_equal(gold_before)


## Une escorte en cours ne disparaît pas à la fin du délai du point d'intérêt ; un convoi ignoré, si (CA-04).
func test_escort_outlives_the_poi_timer_but_an_ignored_convoy_expires() -> void:
	# Arrange
	director.call("start_event", "convoi_ecrase")
	_place_hero(1.0)
	director.call("_convoy_tick", 1.0)
	# Act
	director.set("time_left", 0.0)
	director.call("_physics_process", 0.016)
	var escorting := str(director.get("active_id"))
	_place_hero(40.0)
	director.call("clear", "test")
	director.call("start_event", "convoi_ecrase")
	director.set("time_left", 0.01)
	director.call("_physics_process", 0.016)
	# Assert
	assert_str(escorting).is_equal("convoi_ecrase")
	assert_str(str(director.get("active_id"))).is_empty()
