extends GdUnitTestSuite

const H := preload("res://src/ui/hud_model.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")


func test_group_items_sorted_by_rarity_then_count() -> void:
	var picked := [
		{"id": "a", "name": "A", "rarity": "commun"}, {"id": "a", "name": "A", "rarity": "commun"},
		{"id": "b", "name": "B", "rarity": "legendaire"}, {"id": "c", "name": "C", "rarity": "commun"},
		{"id": "d", "name": "D", "rarity": "rare"}]
	var g := H.group_items(picked)
	assert_array(g.map(func(x): return x["id"])).is_equal(["b", "d", "a", "c"])
	assert_int(g[2]["count"]).is_equal(2)


func test_edge_arrow_right_and_behind() -> void:
	var size := Vector2(1000, 600)
	var r := H.edge_arrow(Vector2(2000, 300), size, 40.0, false)
	assert_float(r["pos"].x).is_equal_approx(960.0, 0.5)
	assert_float(r["pos"].y).is_equal_approx(300.0, 0.5)
	var b := H.edge_arrow(Vector2(2000, 300), size, 40.0, true)  # derrière : inversé -> gauche
	assert_float(b["pos"].x).is_equal_approx(40.0, 0.5)


func test_edge_arrow_stays_inside_margin() -> void:
	var size := Vector2(1280, 720)
	for t in [Vector2(-500, -500), Vector2(3000, 2000), Vector2(640, -900)]:
		var r := H.edge_arrow(t, size, 30.0, false)
		assert_float(r["pos"].x).is_between(30.0 - 0.5, 1250.5)
		assert_float(r["pos"].y).is_between(30.0 - 0.5, 690.5)


func test_offscreen_and_alpha() -> void:
	assert_bool(H.is_offscreen(Vector2(10, 10), Vector2(100, 100), false)).is_false()
	assert_bool(H.is_offscreen(Vector2(10, 10), Vector2(100, 100), true)).is_true()
	assert_bool(H.is_offscreen(Vector2(-1, 10), Vector2(100, 100), false)).is_true()
	assert_float(H.danger_alpha(5.0, 6.0, 20.0)).is_equal(1.0)
	assert_float(H.danger_alpha(30.0, 6.0, 20.0)).is_equal(0.0)


func test_streak_text() -> void:
	assert_str(H.streak_text(0, 0.0)).is_empty()
	assert_str(H.streak_text(25, 0.02)).contains("+2 %")


func test_breakdown_and_rows_from_block() -> void:
	var block = StatCatalog.create_block({})
	block.add_modifier(&"damage_mult", "add", 0.15, "item:lame")
	block.add_modifier(&"damage_mult", "add", 0.03, "level:2")
	var rows := H.stat_rows(block, {"lame": "Lame Aiguisée"})
	var dmg: Dictionary = rows.filter(func(r): return r["key"] == "damage_mult")[0]
	assert_str(dmg["text"]).is_equal("×1.18")
	assert_str(dmg["lines"][0]["source"]).is_equal("Lame Aiguisée")
	assert_str(H.format_modifier("add", 0.15, "mult")).is_equal("+15 %")
	assert_str(H.format_value("armor", 100.0)).contains("50 %")


func test_item_preview_shows_before_after_without_mutation() -> void:
	var block = StatCatalog.create_block({})
	var item := {"id": "x", "name": "X", "stats": {"damage_mult": 0.15, "armor": 10}}
	var prev := H.item_preview(block, item, StatCatalog.apply_item)
	var dmg: Dictionary = prev.filter(func(r): return r["label"] == "Dégâts")[0]
	assert_str(dmg["before"]).is_equal("×1.00")
	assert_str(dmg["after"]).is_equal("×1.15")
	assert_bool(dmg["better"]).is_true()
	assert_float(block.get_stat(&"damage_mult")).is_equal(1.0)  # le bloc d'origine n'a pas bougé


func test_cooldown_decrease_is_better() -> void:
	var block = StatCatalog.create_block({})
	var prev := H.item_preview(block, {"id": "c", "stats": {"dash_cooldown_mult": -0.2}}, StatCatalog.apply_item)
	assert_array(prev).is_not_empty()
	assert_bool(prev[0]["better"]).is_true()


func test_input_delay() -> void:
	assert_bool(H.input_unlocked(1100, 1000, 0.3)).is_false()
	assert_bool(H.input_unlocked(1300, 1000, 0.3)).is_true()


## Verrou anti-clic : 0,5 s mini, puis 0,35 s sans appui, 1,5 s maxi.
func test_offer_lock_waits_for_click_spam_to_stop() -> void:
	assert_bool(H.offer_unlocked(400, 0, 0, 0.5, 0.35, 1.5)).is_false()      # trop tôt
	assert_bool(H.offer_unlocked(600, 0, 0, 0.5, 0.35, 1.5)).is_true()       # aucun clic depuis l'ouverture
	assert_bool(H.offer_unlocked(900, 0, 700, 0.5, 0.35, 1.5)).is_false()    # clique encore
	assert_bool(H.offer_unlocked(1100, 0, 700, 0.5, 0.35, 1.5)).is_true()    # a arrêté 0,4 s
	assert_bool(H.offer_unlocked(1500, 0, 1490, 0.5, 0.35, 1.5)).is_true()   # plafond 1,5 s
