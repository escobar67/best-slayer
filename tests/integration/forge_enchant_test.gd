extends GdUnitTestSuite
## Enchantement d'objets chez le Forgeron, dans la vraie arène (GDD Artisanat d'objets n° 19, R3, R7, R8, CA-04).

const Arena := preload("res://src/levels/arena/arena.tscn")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Enchantments := preload("res://src/gameplay/items/enchantments.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")

var arena: Node3D
var server: Node
var director: Node3D
var hero: Node3D


func before_test() -> void:
	_start_arena()


func _start_arena() -> void:
	var previous_mode := MatchSettings.mode
	var previous_hero := MatchSettings.hero
	MatchSettings.mode = "complete"
	MatchSettings.hero = "fantassin"
	arena = Arena.instantiate()
	add_child(arena)
	MatchSettings.mode = previous_mode
	MatchSettings.hero = previous_hero
	server = arena.get_node("MatchServer")
	director = arena.get_node("WaveManager")
	hero = arena.get_node("Player")


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func _item(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if str(item["id"]) == id:
			return item.duplicate(true)
	return {}


## Valeur de la stat touchée par l'enchantement `enchant_id` (première clé de ses stats).
func _stat_of(enchant_id: String) -> StringName:
	var key: String = (Enchantments.catalog()[enchant_id]["stats"] as Dictionary).keys()[0]
	return StringName(str(StatCatalog.item_target(key)["stat"]))


func test_enchanting_an_owned_item_in_the_shop_pays_sap_and_raises_the_stat() -> void:
	hero.call("add_item", _item("bottes_legeres"))
	server.grant(1, {"sap": 1})
	var shop := arena.get_node("HUD/ForgeShop")
	shop.call("open")
	var section: Control = shop.get("_enchant_section")
	assert_bool(section.is_visible_in_tree()).is_false()   # onglet « Arme » d'abord
	(shop.get("_tab_items") as Button).pressed.emit()
	assert_bool(section.is_visible_in_tree()).is_true()
	assert_bool((shop.get("_tracks_row") as Control).is_visible_in_tree()).is_false()
	assert_object(get_viewport().gui_get_focus_owner()).is_same((shop.get("_enchant_buttons") as Array)[0])
	var ids: Array = shop.get("_enchant_ids")
	assert_int(ids.size()).is_equal(3)
	assert_str(shop.get("_enchant_item_id")).is_equal("bottes_legeres")
	var button: Button = (shop.get("_enchant_buttons") as Array)[0]
	assert_bool(button.disabled).is_false()
	assert_str(button.text).contains("1 sève")
	var enchant_id := str(ids[0])
	var stat := _stat_of(enchant_id)
	var before: float = hero.stat_block.get_stat(stat)
	var gold: int = server.wallet(1).amount("gold")
	button.pressed.emit()
	assert_int(server.wallet(1).amount("sap")).is_equal(0)
	assert_int(server.wallet(1).amount("gold")).is_equal(gold)   # 1 sève seulement : l'or reste pour l'arme
	assert_bool(absf(hero.stat_block.get_stat(stat) - before) > 0.00001).is_true()
	assert_dict(server.forge_state()["enchants"]).is_equal({"bottes_legeres": {"id": enchant_id, "rarity": "commun"}})
	# l'objet montre son enchantement (une carte sans bouton), plus de propositions
	assert_bool((shop.get("_enchant_done") as Control).visible).is_true()
	assert_bool((shop.get("_enchant_cards") as Array)[1].visible).is_false()
	assert_bool(button.visible).is_false()
	assert_array(shop.get("_enchant_ids")).is_empty()
	shop.call("_close")


func test_without_sap_the_choice_is_greyed_with_the_exact_shortfall() -> void:
	hero.call("add_item", _item("lame_aiguisee"))
	var shop := arena.get_node("HUD/ForgeShop")
	shop.call("open")
	(shop.get("_tab_items") as Button).pressed.emit()
	var button: Button = (shop.get("_enchant_buttons") as Array)[0]
	assert_bool(button.disabled).is_true()
	var note: Label = (shop.get("_reasons") as Dictionary)[button]
	assert_str(note.text).contains("Il manque")
	assert_str(note.text).contains("sève")
	shop.call("_close")


func test_no_item_means_a_sentence_and_no_cards() -> void:
	var shop := arena.get_node("HUD/ForgeShop")
	shop.call("open")
	(shop.get("_tab_items") as Button).pressed.emit()
	assert_str((shop.get("_enchant_hint") as Label).text).is_equal(tr("forge.enchant_none"))
	assert_bool((shop.get("_enchant_row") as Control).visible).is_false()
	shop.call("_close")


func test_enchant_is_refused_during_a_wave_and_for_an_item_not_owned() -> void:
	hero.call("add_item", _item("coeur_robuste"))
	server.grant(1, {"sap": 2})
	var ids: Array = server.enchant_choices(1, "coeur_robuste").map(func(c: Dictionary) -> String: return c["id"])
	assert_str(server.buy_enchant(1, "bottes_legeres", str(ids[0]))).is_equal(Enchantments.REFUSAL_NOT_OWNED)
	director.current_wave = 1
	director._enter(director.Phase.WAVE)
	assert_str(server.buy_enchant(1, "coeur_robuste", str(ids[0]))).is_equal("forge.unavailable")
	assert_int(server.wallet(1).amount("sap")).is_equal(2)


func test_choices_follow_the_power_family_with_the_same_strength_at_any_rarity() -> void:
	hero.call("add_item", _item("lame_aiguisee"))          # famille puissance, commun
	hero.call("add_item", _item("puissance_legendaire"))   # famille puissance, légendaire
	var family: Array = (Enchantments.config()["families"] as Dictionary)["puissance"]
	var low: Array = server.enchant_choices(1, "lame_aiguisee")
	var high: Array = server.enchant_choices(1, "puissance_legendaire")
	assert_array(low.map(func(c: Dictionary) -> String: return c["id"])).is_equal(family)
	assert_array(high.map(func(c: Dictionary) -> String: return c["id"])).is_equal(family)
	for i in low.size():
		var raw: Dictionary = Enchantments.catalog()[low[i]["id"]]["stats"]
		var key: String = raw.keys()[0]
		assert_float(float(low[i]["stats"][key])).is_equal_approx(float(raw[key]), 0.0001)
		assert_float(float(high[i]["stats"][key])).is_equal_approx(float(raw[key]), 0.0001)


func test_suspended_match_keeps_the_enchant_and_its_stat() -> void:
	hero.call("add_item", _item("bottes_legeres"))
	server.grant(1, {"sap": 1})
	var id := str(server.enchant_choices(1, "bottes_legeres")[0]["id"])
	assert_str(server.buy_enchant(1, "bottes_legeres", id)).is_empty()
	var stat := _stat_of(id)
	var expected: float = hero.stat_block.get_stat(stat)
	assert_bool(director.suspend()).is_true()
	var saved: Dictionary = ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	assert_dict(saved).is_not_empty()
	if saved.is_empty():
		return
	arena.queue_free()
	await get_tree().process_frame
	MatchSettings.resume = saved
	_start_arena()
	await get_tree().process_frame
	assert_dict(server.forge_state()["enchants"]).is_equal({"bottes_legeres": {"id": id, "rarity": "commun"}})
	assert_float(hero.stat_block.get_stat(stat)).is_equal_approx(expected, 0.00001)


## Relecture du 2026-12-03 : un achat à la forge ne doit pas rendre de PV par un enchantement de PV max (F5).
func test_buying_at_the_forge_does_not_heal_through_a_max_health_enchant() -> void:
	hero.call("add_item", _item("bottes_legeres"))
	server.grant(1, {"sap": 1})
	var forge: RefCounted = server.call("_forge_for", 1)
	forge.enchant_offers["bottes_legeres"] = ["seve_vive"]
	assert_str(server.buy_enchant(1, "bottes_legeres", "seve_vive")).is_empty()
	hero.set("health", 50.0)
	server.restore({"forge": {"gold": 999, "ferrite": 99, "enchants": {"bottes_legeres": {"id": "seve_vive", "rarity": "commun"}}}})
	var health: float = float(hero.get("health"))
	assert_str(server.buy_at_forge("track:rallonge")).is_empty()
	assert_float(float(hero.get("health"))).is_equal_approx(health, 0.001)


## Les propositions ne sont tirées qu'en regardant l'onglet « Objets » (même graine, mêmes actions ⇒ mêmes tirages).
func test_opening_the_weapon_tab_draws_nothing() -> void:
	hero.call("add_item", _item("bottes_legeres"))
	var shop := arena.get_node("HUD/ForgeShop")
	shop.call("open")
	var forge: RefCounted = server.call("_forge_for", 1)
	assert_dict(forge.enchant_offers).is_empty()
	(shop.get("_tab_items") as Button).pressed.emit()
	assert_int((forge.enchant_offers.get("bottes_legeres", []) as Array).size()).is_equal(3)
	shop.call("_close")
