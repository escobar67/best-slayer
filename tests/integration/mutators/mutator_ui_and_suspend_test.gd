extends GdUnitTestSuite
## Story mutateurs-de-partie/story-005 — bandeau, fiche Tab, suspension et historique.
## GDD Mutateurs de partie R7, R8 ; Edge Case « reprise après suspension ».

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const MutatorSet := preload("res://src/gameplay/mutators/mutator_set.gd")

var arena: Node
var server: Node
var waves: Node
var player: Node3D


func _open(mutators: String, seed_value: int = 0) -> void:
	MatchSettings.mutators = mutators
	MatchSettings.seed = seed_value
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")
	waves = arena.get_node("WaveManager")
	player = get_tree().get_first_node_in_group("player") as Node3D


func _close() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func after_test() -> void:
	MatchSettings.mutators = "off"
	MatchSettings.seed = 0
	MatchSettings.resume = {}
	Input.action_release("sheet")
	Rng.authority_override = -1
	get_tree().paused = false
	await _close()
	if ProfileService.has_suspend():
		ProfileService.take_suspend(-1, "")


func _mutator_sources(stat: StringName) -> int:
	var count := 0
	for m: Dictionary in (player.get("stat_block") as RefCounted).get_breakdown(stat)["modifiers"]:
		if str(m["source"]).begins_with(MutatorSet.SOURCE_PREFIX):
			count += 1
	return count


func test_banner_announces_each_mutator_at_match_start() -> void:
	await _open("sang_chaud,gravite_lunaire")
	var banner := arena.find_child("MutatorBanner", true, false)
	assert_object(banner).is_not_null()
	banner.call("show_lines", server.mutators.lines())
	await get_tree().process_frame
	var panel := banner.get_node("Panel") as Control
	assert_bool(panel.visible).is_true()
	var texts: Array = []
	for label in panel.get_child(0).get_children():
		if not label.is_queued_for_deletion():
			texts.append((label as Label).text)
	assert_int(texts.size()).is_equal(2)
	assert_str(texts[0]).contains("Sang Chaud")
	assert_str(texts[1]).contains("Gravité Lunaire")


func test_banner_stays_hidden_without_mutator() -> void:
	await _open("off")
	var banner := arena.find_child("MutatorBanner", true, false)
	banner.call("show_lines", server.mutators.lines())
	assert_bool((banner.get_node("Panel") as Control).visible).is_false()


func test_tab_sheet_lists_mutators() -> void:
	await _open("cadence_folle")
	var sheet := arena.find_child("MutatorsLabel", true, false) as Label
	Input.action_press("sheet")
	await get_tree().process_frame
	await get_tree().process_frame
	assert_str(sheet.text).contains("Cadence Folle")


func test_stat_breakdown_names_the_mutator() -> void:
	var names := {"mutator:cadence_folle": "Cadence Folle"}
	assert_str(HudModel.source_label("mutator:cadence_folle", names)).is_equal("Cadence Folle")
	assert_str(HudModel.source_label("mutator:inconnu", names)).is_equal("inconnu")


func test_mutator_line_formats_name_and_description() -> void:
	var line := {"label": "Sang Chaud", "desc": "Soin au kill."}
	assert_str(HudModel.mutator_line("Mutateur : %s — %s", line)).is_equal("Mutateur : Sang Chaud — Soin au kill.")


func test_server_snapshot_carries_mutators() -> void:
	await _open("nuit_neon,cadence_folle")
	assert_array(server.snapshot()["mutators"]).is_equal(["nuit_neon", "cadence_folle"])


func test_restore_reapplies_saved_mutators_without_stacking() -> void:
	await _open("gravite_lunaire")
	server.restore({"mutators": ["cadence_folle"]})
	assert_array(server.mutators.ids).is_equal(["cadence_folle"])
	assert_float(player.call("stat", "gravity_mult")).is_equal(1.0)   # l'ancien mutateur est retiré
	assert_float(player.call("stat", "dash_cooldown_mult")).is_equal_approx(0.6, 0.0001)
	server.restore({"mutators": ["cadence_folle"]})
	assert_int(_mutator_sources(&"dash_cooldown_mult")).is_equal(1)


func test_resume_restores_mutators_instead_of_redrawing() -> void:  # Edge Case : reprise après suspension
	await _open("sang_chaud,gravite_lunaire", 424242)
	waves.current_wave = 2
	waves._enter(waves.Phase.BREAK)
	assert_bool(waves.suspend()).is_true()
	var saved: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	assert_array(saved["mutators"]).is_equal(["sang_chaud", "gravite_lunaire"])
	await _close()
	# À la reprise, même un réglage qui tirerait d'autres mutateurs ne change rien : ceux du fichier gagnent
	MatchSettings.resume = saved
	await _open("auto", 424242)
	await get_tree().physics_frame
	assert_array(server.mutators.ids).is_equal(["sang_chaud", "gravite_lunaire"])
	assert_float(player.call("stat", "damage_taken_mult")).is_equal_approx(1.5, 0.0001)
	assert_int(_mutator_sources(&"damage_taken_mult")).is_equal(1)


func test_resume_without_mutators_stays_without() -> void:
	await _open("off", 424242)
	waves.current_wave = 2
	waves._enter(waves.Phase.BREAK)
	assert_bool(waves.suspend()).is_true()
	var saved: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	await _close()
	MatchSettings.resume = saved
	await _open("auto", 424242)
	await get_tree().physics_frame
	assert_array(server.mutators.ids).is_empty()


func test_match_history_keeps_the_mutator_list() -> void:  # R8
	await _open("double_boss,gravite_lunaire")
	server.lose("test")
	var history: Array = ProfileService.profile["history"]
	assert_array(history[0]["mutators"]).is_equal(["double_boss", "gravite_lunaire"])
