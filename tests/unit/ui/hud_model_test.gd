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
	# Valeur réelle, rendements décroissants compris (F12, K = 3) : 0,18 / (1 + 0,06) = 0,17 → ×1,17
	assert_str(dmg["text"]).is_equal("×1,17")
	assert_str(dmg["lines"][0]["source"]).is_equal("Lame Aiguisée")
	assert_str(H.format_modifier("add", 0.15, "mult")).is_equal("+15 % de base")
	assert_str(H.format_value("armor", 100.0)).contains("50 %")


func test_item_preview_shows_before_after_without_mutation() -> void:
	var block = StatCatalog.create_block({})
	var item := {"id": "x", "name": "X", "stats": {"damage_mult": 0.15, "armor": 10}}
	var prev := H.item_preview(block, item, StatCatalog.apply_item)
	var dmg: Dictionary = prev.filter(func(r): return r["label"] == "Dégâts")[0]
	assert_str(dmg["before"]).is_equal("×1,00")
	# La carte montre la valeur réelle (F12, K = 3) : 0,15 / 1,05 = 0,143 → ×1,14
	assert_str(dmg["after"]).is_equal("×1,14")
	assert_bool(dmg["better"]).is_true()
	assert_float(block.get_stat(&"damage_mult")).is_equal(1.0)  # le bloc d'origine n'a pas bougé


func test_cooldown_decrease_is_better() -> void:
	var block = StatCatalog.create_block({})
	var prev := H.item_preview(block, {"id": "c", "stats": {"dash_cooldown_mult": -0.2}}, StatCatalog.apply_item)
	assert_array(prev).is_not_empty()
	assert_bool(prev[0]["better"]).is_true()


## Recharges en hâte (GDD Multijoueur PVE F12) : la carte montre la recharge résultante en secondes.
## 4,8 / (1 + 0,12) = 4,29 s, puis 4,8 / (1 + 0,42) = 3,38 s ; la couche mult du dash multiplie (0,8 × 0,8).
func test_item_preview_shows_hasted_skill_cooldowns_in_seconds() -> void:
	var block = StatCatalog.create_block({})
	StatCatalog.apply_item(block, {"id": "first", "stats": {"skill_cooldown_mult": -0.12}})
	var unique := {"id": "second", "stats": {"skill_cooldown_mult": -0.30, "dash_cooldown_mult_x": 0.8}}
	var prev := H.item_preview(block, unique, StatCatalog.apply_item, {
		"skill_cooldown_mult": [4.8, 0, "s"], "dash_cooldown_mult": [0.8, 0, "s"]})
	assert_str(prev[0]["before"]).is_equal("4,29 s")
	assert_str(prev[0]["after"]).is_equal("3,38 s")
	assert_str(prev[1]["after"]).is_equal("0,64 s")


func test_seal_and_pickup_previews_use_actual_units() -> void:
	var block = StatCatalog.create_block({})
	var item := {"id": "preview", "stats": {"braise_radius_mult": 0.16,
		"braise_interval_mult": -0.36, "pickup_radius_add": 2}}
	var prev := H.item_preview(block, item, StatCatalog.apply_item, {
		"braise_radius_mult": [2.5, 0, "m"], "braise_interval_mult": [0.35, 0, "s"],
		"pickup_radius_add": [1, 3, "m"]})
	assert_array(prev.map(func(row): return row["after"])).is_equal(["5,00 m", "2,90 m", "0,22 s"])


func test_repeated_multipliers_are_multiplied_in_the_breakdown() -> void:
	var block = StatCatalog.create_block({})
	for i in 2:
		block.add_modifier(&"skill_cooldown_mult", "mult", 0.8, "item:x")
	var lines := H.breakdown_lines(block.get_breakdown(&"skill_cooldown_mult"))
	assert_float(lines[0]["value"]).is_equal_approx(0.64, 0.001)


## Fiche du héros (GDD Multijoueur PVE F12) : les rendements décroissants apparaissent comme une ligne négative de la
## couche add, pour que la somme des lignes explique la valeur réelle (+2,0 d'objets → ×2,2, ligne −0,8).
func test_soft_cap_reduction_is_listed_in_the_breakdown() -> void:
	var block = StatCatalog.create_block({})
	block.add_modifier(&"damage_mult", "add", 2.0, "item:x")
	var lines := H.breakdown_lines(block.get_breakdown(&"damage_mult"))
	var soft := lines.filter(func(l: Dictionary) -> bool: return str(l["source"]) == H.SOFT_CAP_LABEL or str(l["source"]) == tr(H.SOFT_CAP_LABEL))
	assert_int(soft.size()).is_equal(1)
	assert_float(float(soft[0]["value"])).is_equal_approx(-0.8, 0.0001)
	assert_str(str(soft[0]["layer"])).is_equal("add")
	var plain := H.breakdown_lines(block.get_breakdown(&"move_speed_mult"))
	assert_bool(plain.any(func(l: Dictionary) -> bool: return str(l["source"]) == tr(H.SOFT_CAP_LABEL))).is_false()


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


## La fiche affiche la vraie recharge du dash : jamais sous le plancher absolu (4e valeur du contexte).
func test_format_stat_respects_absolute_floor() -> void:
	var ctx := {"dash_cooldown_mult": [0.5, 0.0, "s", 0.417]}
	assert_str(H.format_stat("dash_cooldown_mult", "mult", 0.3, ctx)).is_equal(H.format_value("s", 0.417))
	assert_str(H.format_stat("dash_cooldown_mult", "mult", 1.0, ctx)).is_equal(H.format_value("s", 0.5))
