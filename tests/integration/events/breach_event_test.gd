extends GdUnitTestSuite
## Faille Instable dans la vraie arène (GDD Événements aléatoires, R2 : portail vers un butin chronométré ; F3 :
## 25 s, 3 + vague/5 coffres, danger = moitié d'une vague ; R3 / CA-04 : l'ignorer ne coûte rien).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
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
	_dir = "user://test_breach_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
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


func _breach_cfg() -> Dictionary:
	return GameData.get_domain("events")["events"]["faille_instable"]


func _gold() -> int:
	return int((wm.get("server").call("wallet", 1) as RefCounted).call("amount", "gold"))


func _open_at_wave(wave: int) -> Dictionary:
	director.set("event_wave", wave)
	director.call("start_event", "faille_instable")
	return director.call("open_breach", player)


func test_portal_is_placed_and_not_open_yet() -> void:
	# Act
	var started := bool(director.call("start_event", "faille_instable"))
	# Assert
	assert_bool(started).is_true()
	var portal := arena.get_node_or_null("EventBreach")
	assert_object(portal).is_not_null()
	assert_object(portal.get_node_or_null("Voile")).is_not_null()
	assert_bool(bool(director.get("breach_open"))).is_false()
	assert_int((director.get("breach_chests") as Array).size()).is_equal(0)


## Ouvrir : F3 (3 + vague/5 coffres, 25 s) et le danger annoncé autour du portail ; une 2e ouverture est refusée.
func test_opening_drops_chests_starts_the_clock_and_calls_the_danger() -> void:
	# Arrange
	var announced_before := (wm.get("_announced") as Array).size()
	# Act
	var answer := _open_at_wave(10)
	var again: Dictionary = director.call("open_breach", player)
	# Assert
	assert_bool(bool(answer["ok"])).is_true()
	assert_str(str(again["reason"])).is_equal("already_open")
	assert_int((director.get("breach_chests") as Array).size()).is_equal(5)
	assert_float(float(director.get("time_left"))).is_equal_approx(float(_breach_cfg()["loot_seconds"]), 0.001)
	assert_int((wm.get("_announced") as Array).size()).is_greater(announced_before)


## Un coffre ouvert paie l'or de la source « chest » au héros et disparaît ; le dernier ferme la Faille.
func test_chests_pay_and_the_last_one_closes_the_breach() -> void:
	# Arrange
	_open_at_wave(3)
	var chests: Array = (director.get("breach_chests") as Array).duplicate()
	var gold_before := _gold()
	# Act
	var first: Dictionary = director.call("open_chest", chests[0], player)
	var twice: Dictionary = director.call("open_chest", chests[0], player)
	for i in range(1, chests.size()):
		director.call("open_chest", chests[i], player)
	# Assert
	assert_int(int(first.get("gold", 0))).is_greater(0)
	assert_dict(twice).is_empty()
	assert_int(_gold()).is_greater_equal(gold_before + int(first["gold"]) * 1)
	assert_str(str(director.get("active_id"))).is_empty()
	assert_int((director.get("breach_chests") as Array).size()).is_equal(0)


## Le chrono écoulé referme la Faille : les coffres restants disparaissent.
func test_time_out_removes_the_remaining_chests() -> void:
	# Arrange
	_open_at_wave(6)
	var chests: Array = (director.get("breach_chests") as Array).duplicate()
	director.set("time_left", 0.01)
	var ended := []
	director.connect("event_ended", func(_id: String, why: String) -> void: ended.append(why))
	# Act
	director.call("_physics_process", 0.05)
	await get_tree().process_frame
	# Assert
	assert_array(ended).contains_exactly(["closed"])
	for chest: Variant in chests:
		assert_bool(is_instance_valid(chest)).is_false()


## R2 : on rafle en courant — le contact du héros suffit à ouvrir un coffre (vraie physique).
func test_running_into_a_chest_opens_it() -> void:
	# Arrange
	_open_at_wave(3)
	var chests: Array = director.get("breach_chests")
	var target := chests[0] as Node3D
	# Les coffres sont tirés au hasard sur l'anneau : deux voisins peuvent se toucher presque. On écarte les autres
	# pour que le contact n'en ouvre qu'un (le test d'avant échouait ainsi de temps en temps, 2026-12-05).
	for i in range(1, chests.size()):
		(chests[i] as Node3D).global_position = target.global_position + Vector3(20.0 + 5.0 * i, 0.0, 0.0)
	var gold_before := _gold()
	# Act
	player.global_position = Vector3(target.global_position.x, player.global_position.y, target.global_position.z)
	for i in 6:
		await get_tree().physics_frame
	# Assert
	assert_int((director.get("breach_chests") as Array).size()).is_equal(EventRules.breach_chest_count(3, _breach_cfg()) - 1)
	assert_int(_gold()).is_greater(gold_before)


## CA-04 : un portail ignoré se referme sans rien coûter ni poser de coffre.
func test_ignored_portal_expires_without_chests() -> void:
	# Arrange
	director.call("start_event", "faille_instable")
	director.set("time_left", 0.01)
	var gold_before := _gold()
	# Act
	director.call("_physics_process", 0.05)
	# Assert
	assert_str(str(director.get("active_id"))).is_empty()
	assert_int(_gold()).is_equal(gold_before)
	assert_int((director.get("breach_chests") as Array).size()).is_equal(0)
