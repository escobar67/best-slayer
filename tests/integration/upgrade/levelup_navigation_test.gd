# Intégration : cartes et navigation de l'écran d'amélioration (GDD CA-05, CA-07, CA-08 ; story ecran-d-amelioration-003).
extends GdUnitTestSuite

const HudForgeSkin := preload("res://src/ui/hud_forge_skin.gd")
const GameData := preload("res://src/core/game_data.gd")

const Arena := preload("res://src/levels/arena/arena.tscn")
const LevelupCard := preload("res://src/ui/levelup_card.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

var arena: Node
var ui: Node
var player: Node


func before_test() -> void:
	Settings.gameplay["offer_reserve"] = false   # ce test couvre l'ouverture immédiate du solo (la réserve est testée à part)
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	ui = arena.get_node("LevelUpUI")
	player = get_tree().get_first_node_in_group("player")


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _action(name: String) -> void:
	var ev := InputEventAction.new()
	ev.action = name
	ev.pressed = true
	ui.call("_input", ev)


func _find_label(root: Node, text_part: String) -> Label:
	for l: Label in root.find_children("*", "Label", true, false):
		if l.text.contains(text_part):
			return l
	return null


func test_gamepad_right_then_accept_picks_the_selected_card() -> void:
	player.emit_signal("leveled_up", 2)
	ui.set("_is_unlocked", true)
	var second: Dictionary = (ui.get("_choices") as Array)[1]
	_action("ui_right")
	assert_int(int((ui.get("model") as RefCounted).get("selected"))).is_equal(1)
	_action("ui_accept")
	assert_bool(bool(ui.get("_open"))).is_false()
	assert_int(int((player.get("inventory") as Dictionary).get(str(second["id"]), 0))).is_equal(1)


func test_accept_is_absorbed_while_locked() -> void:
	player.emit_signal("leveled_up", 2)
	_action("ui_accept")
	assert_bool(bool(ui.get("_open"))).is_true()
	assert_int((player.get("inventory") as Dictionary).size()).is_equal(0)


func test_card_shows_before_after_and_owned_copies() -> void:
	var item := {"id": "lame_aiguisee", "name": "Puissance brute", "rarity": "commun",
		"description": "+10 % de dégâts.", "stats": {"damage_mult": 0.1}}
	player.call("add_item", item)
	var card: Button = auto_free(LevelupCard.build(item, 0, player, func(_i: int) -> void: pass))
	assert_object(_find_label(card, "→")).is_not_null()
	assert_str((card.find_child("Owned", true, false) as Label).text).is_equal("×1 → ×2")
	assert_str((card.find_child("Tags", true, false) as Label).text).contains("Attaque")


func test_unique_card_has_its_own_frame_and_lists_every_effect() -> void:
	var unique := ItemDB.generate_unique("uniques:1", str(player.get("hero_id")))
	var card: Button = auto_free(LevelupCard.build(unique, 0, player, func(_i: int) -> void: pass))
	var frame: Control = card.find_child("Frame", false, false)
	assert_int(int(frame.get("rank"))).is_equal(5)
	var lines := str(unique["description"]).split("\n", false)
	if not HudForgeSkin.enabled(GameData.get_domain("hud")):
		assert_object(_find_label(card, "Objet généré")).is_not_null()
		var bullets := 0
		for l: Label in card.find_children("*", "Label", true, false):
			if l.text.begins_with("• "):
				bullets += 1
		assert_int(bullets).is_equal(lines.size())
		return
	# v3 : nom sur une seule ligne, chaque statistique en « avant → après », l'effet spécial en clair.
	var name_label := card.find_child("Name", true, false) as Label
	assert_int(name_label.autowrap_mode).is_equal(TextServer.AUTOWRAP_OFF)
	var arrows := 0
	for l: Label in card.find_children("*", "Label", true, false):
		if l.text.contains("→") and l.name != &"Owned":
			arrows += 1
	assert_int(arrows).is_greater_equal((unique["stats"] as Dictionary).size())
	if str(unique.get("special", "")) != "":
		assert_object(_find_label(card, lines[lines.size() - 1].strip_edges().trim_prefix("• "))).is_not_null()


func test_each_rarity_is_readable_without_color() -> void:
	var seen := {}
	for rank in 6:
		var pips := LevelupCard.rank_pips(rank)
		assert_int(pips.count("◆")).is_equal(rank + 1)
		seen[pips] = true
	assert_int(seen.size()).is_equal(6)
