extends GdUnitTestSuite
## Événements aléatoires dans l'arène (GDD Événements aléatoires : R1, R3, R4, F2, F4 ; CA-01, CA-02, CA-04, CA-05).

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
	_dir = "user://test_events_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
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
	Engine.time_scale = 1.0
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	ProfileService.dir = _saved_dir
	ProfileService.profile = _saved_profile
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func test_director_is_created_in_the_arena() -> void:
	assert_object(director).is_not_null()
	assert_object(arena.get_node_or_null("EventDirector")).is_same(director)


## R1 : une fenêtre après la vague 3 tire un événement ; pas après la vague 4.
func test_window_after_wave_three_starts_one_event() -> void:
	# Act
	var none := str(director.call("on_wave_cleared", 4, false))
	var id := str(director.call("on_wave_cleared", 3, false))
	# Assert
	assert_str(none).is_empty()
	assert_str(id).is_not_empty()
	assert_str(str(director.get("active_id"))).is_equal(id)


## La fin de vague du directeur de vagues ouvre bien la fenêtre (branchement réel).
func test_wave_three_end_opens_a_window() -> void:
	# Arrange
	wm.set("current_wave", 3)
	# Act
	wm.call("_end_wave")
	# Assert
	assert_str(str(director.get("active_id"))).is_not_empty()


## R4 / CA-02 : pas de fenêtre quand un boss suit la pause, et un boss retire l'événement en cours.
func test_no_event_with_a_boss() -> void:
	# Act / Assert : boss juste après
	assert_str(str(director.call("on_wave_cleared", 3, true))).is_empty()
	# Arrange : un autel en place
	director.call("start_event", "autel_pacte")
	await get_tree().process_frame
	# Act : un boss apparaît
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0)
	await get_tree().process_frame
	# Assert
	assert_str(str(director.get("active_id"))).is_empty()
	assert_int(get_tree().get_nodes_in_group("event_poi").filter(func(n: Node) -> bool:
		return not n.is_queued_for_deletion()).size()).is_equal(0)


## CA-01 : même graine ⇒ même événement et même emplacement de l'autel.
func test_same_seed_gives_same_event_and_altar_position() -> void:
	# Arrange
	var seed_value := 777001
	Rng.begin_match(seed_value)
	var first_id := str(director.call("on_wave_cleared", 3, false))
	director.call("clear", "test")
	director.call("start_event", "autel_pacte")
	var first_pos: Vector3 = (director.call("altar") as Node3D).position
	director.call("clear", "test")
	# Act
	Rng.begin_match(seed_value)
	var second_id := str(director.call("on_wave_cleared", 3, false))
	director.call("clear", "test")
	director.call("start_event", "autel_pacte")
	var second_pos: Vector3 = (director.call("altar") as Node3D).position
	# Assert
	assert_str(second_id).is_equal(first_id)
	assert_vector(second_pos).is_equal(first_pos)


## F2 : le pacte retire 10 % des PV max et ouvre l'offre épique du joueur.
func test_pact_lowers_max_health_and_opens_an_epic_offer() -> void:
	# Arrange
	director.call("start_event", "autel_pacte")
	var before := float(player.get("max_health"))
	var made := []
	director.connect("pact_made", func(slot: int, n: int) -> void: made.append([slot, n]))
	# Act
	var answer: Dictionary = director.call("request_pact", player)
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert
	assert_bool(bool(answer["ok"])).is_true()
	assert_float(float(player.get("max_health"))).is_equal_approx(before * 0.9, 0.01)
	assert_array(made).contains_exactly([[1, 1]])
	var offers: Node = arena.get_node("LevelUpUI")
	assert_bool(bool(offers.get("_open")) or int(offers.call("pending_count")) > 0).is_true()


## CA-05 : au plancher de PV max, le pacte est refusé et rien ne change.
func test_pact_refused_at_the_health_floor() -> void:
	# Arrange : trois pactes déjà conclus (il reste 50,4 % des PV max)
	director.call("start_event", "autel_pacte")
	(director.get("pacts") as Dictionary)[1] = 3
	var before := float(player.get("max_health"))
	# Act
	var answer: Dictionary = director.call("request_pact", player)
	# Assert
	assert_bool(bool(answer["ok"])).is_false()
	assert_str(str(answer["reason"])).is_equal("floor")
	assert_float(float(player.get("max_health"))).is_equal(before)


## R3 / CA-04 : un autel ignoré disparaît à la fin de son temps, sans aucun coût.
func test_ignored_altar_expires_without_cost() -> void:
	# Arrange
	director.call("start_event", "autel_pacte")
	var before := float(player.get("max_health"))
	var altar_node: Node = director.call("altar")
	director.set("time_left", 0.01)
	# Act
	await get_tree().physics_frame
	await get_tree().physics_frame
	await get_tree().process_frame
	# Assert
	assert_str(str(director.get("active_id"))).is_empty()
	assert_bool(is_instance_valid(altar_node) and not altar_node.is_queued_for_deletion()).is_false()
	assert_float(float(player.get("max_health"))).is_equal(before)


## F4 : l'anomalie pose sa règle sur le héros pendant sa durée, puis la retire entièrement.
func test_anomaly_applies_then_removes_its_rule() -> void:
	# Arrange
	var base := float(player.call("stat", "damage_mult"))
	# Act
	director.call("start_event", "anomalie_rage")
	# Assert
	assert_float(float(player.call("stat", "damage_mult"))).is_equal_approx(base + 0.4, 0.0001)
	director.call("clear", "expired")
	assert_float(float(player.call("stat", "damage_mult"))).is_equal_approx(base, 0.0001)


## Suspension : les pactes sont reposés à la reprise (sinon suspendre rendrait les PV max sacrifiés).
func test_pacts_survive_suspension() -> void:
	# Arrange
	director.call("start_event", "autel_pacte")
	var before := float(player.get("max_health"))
	director.call("request_pact", player)
	var saved: Dictionary = director.call("snapshot")
	(player.get("stat_block") as RefCounted).call("remove_source", "event:autel_pacte:0")
	assert_float(float(player.get("max_health"))).is_equal_approx(before, 0.01)
	# Act
	director.call("restore", saved)
	# Assert
	assert_float(float(player.get("max_health"))).is_equal_approx(before * 0.9, 0.01)
	assert_int(int((director.get("pacts") as Dictionary)[1])).is_equal(1)


## Un événement remplacé pendant le délai d'annonce n'est pas annoncé : seul le bandeau du dernier s'affiche.
func test_banner_announces_only_the_event_still_active() -> void:
	# Arrange
	var banner := arena.get_node("HUD").get("banner") as Label
	var delay := float(GameData.get_domain("events")["announce_delay"])
	banner.text = ""
	# Act : un autel, remplacé par une anomalie au milieu de son délai d'annonce
	director.call("start_event", "autel_pacte")
	await get_tree().create_timer(delay * 0.5).timeout
	director.call("start_event", "anomalie_rage")
	await get_tree().create_timer(delay * 0.5 + 0.15).timeout   # l'annonce de l'autel serait tombée ici
	# Assert
	assert_str(banner.text).is_not_equal("Autel du Pacte")
	await get_tree().create_timer(delay * 0.5).timeout
	assert_str(banner.text).is_equal("Anomalie : Rage du Sang")
