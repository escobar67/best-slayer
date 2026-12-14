extends GdUnitTestSuite

const Arena := preload("res://src/levels/arena/arena.tscn")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const RunForge := preload("res://src/gameplay/match/run_forge.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const StatBlock := preload("res://src/gameplay/stats/stat_block.gd")

var arena: Node3D
var server: Node
var director: Node3D
var hero: Node3D


func before_test() -> void:
	_start_arena()


func _start_arena(hero_id := "fantassin", mode := "complete") -> void:
	var previous_mode := MatchSettings.mode
	var previous_hero := MatchSettings.hero
	MatchSettings.mode = mode
	MatchSettings.hero = hero_id
	arena = Arena.instantiate()
	add_child(arena)
	MatchSettings.mode = previous_mode
	MatchSettings.hero = previous_hero
	server = arena.get_node("MatchServer")
	director = arena.get_node("WaveManager")
	hero = arena.get_node("Player")


## Texte de l'effet affiché sur la carte d'une voie : « libellé : avant → après » (une ligne par stat touchée).
func _effect_text(shop: Node, track_id: String) -> String:
	var box := shop.get("_track_previews")[track_id] as VBoxContainer
	var lines: Array[String] = []
	var label := ""
	for child in box.get_children():
		if child is Label and child.name != "Detail":
			label = (child as Label).text
		elif child is RichTextLabel:
			var values := (child as RichTextLabel).get_parsed_text().strip_edges()
			while values.contains("  "):
				values = values.replace("  ", " ")
			lines.append("%s : %s" % [label, values])
	return "\n".join(lines)


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func test_shop_can_be_used_in_prep_and_buys_a_rank_in_a_hero_track() -> void:
	var shop := arena.get_node("HUD/ForgeShop")
	var reach: float = hero.call("stat", "sword_reach_mult")
	assert_int(server.forge_state()["gold"]).is_equal(40)
	shop.call("open")
	assert_bool(get_tree().paused).is_true()
	var buttons: Dictionary = shop.get("_track_buttons")
	assert_array(buttons.keys()).contains_exactly(["rallonge", "lame", "rappel"])
	var rallonge: Button = buttons["rallonge"]
	assert_bool(rallonge.disabled).is_false()
	# Onglet Arme v3 (`hud.json > forged_hud`) : le focus va à la ligne de la voie dans la fiche ; sinon au bouton
	var sheet: Control = shop.get("sheet")
	var focus_target: Control = rallonge if sheet == null else sheet.find_child("Row_rallonge", true, false)
	assert_object(get_viewport().gui_get_focus_owner()).is_same(focus_target)
	# chaque voie dit ce qu'elle change, en unités du jeu
	assert_str(_effect_text(shop, "rallonge")).contains("Portée du combo d’épée : 2,8 m → 3,08 m")
	rallonge.pressed.emit()
	assert_int(server.forge_state()["gold"]).is_equal(0)
	assert_int(server.forge_state()["ferrite"]).is_equal(0)
	assert_int(server.forge_state()["rank"]).is_equal(1)
	assert_dict(server.forge_state()["tracks"]).is_equal({"rallonge": 1})
	assert_float(hero.call("stat", "sword_reach_mult")).is_equal_approx(reach + 0.1, 0.001)
	assert_bool(rallonge.disabled).is_true()
	assert_str(server.forge_refusal("track:lame")).is_equal("forge.refusal.cost")
	assert_str(server.forge_text(server.forge_refusal("track:lame"), "track:lame")).is_equal("Il manque 56 or et 2 ferrite")
	shop.call("_close")
	assert_bool(get_tree().paused).is_false()


func test_forge_no_longer_sells_raw_damage() -> void:
	var damage: float = hero.call("stat", "damage_mult")
	server.restore({"forge": {"gold": 999, "ferrite": 99}})
	for track in ["rallonge", "lame", "rappel"]:
		assert_str(server.buy_at_forge("track:" + track)).is_empty()
	assert_float(hero.call("stat", "damage_mult")).is_equal_approx(damage, 0.001)
	assert_str(server.buy_at_forge("upgrade")).is_equal("forge.refusal.unknown")
	assert_str(server.forge_text("forge.refusal.unknown", "upgrade")).is_equal("Service inconnu")


func test_track_and_weapon_rank_caps() -> void:
	server.restore({"forge": {"gold": 9999, "ferrite": 99}})
	for i in 3:
		assert_str(server.buy_at_forge("track:rallonge")).is_empty()
	assert_str(server.buy_at_forge("track:rallonge")).is_equal("forge.refusal.track_max")
	for i in 3:
		assert_str(server.buy_at_forge("track:lame")).is_empty()
	assert_str(server.buy_at_forge("track:rappel")).is_empty()
	assert_int(server.forge_state()["rank"]).is_equal(7)
	assert_str(server.buy_at_forge("track:rappel")).is_equal("forge.refusal.max_rank")
	assert_str(server.buy_at_forge("track:inconnue")).is_equal("forge.refusal.unknown")


func test_each_hero_has_three_tracks_with_a_visible_effect() -> void:
	for hero_id: String in ["fantassin", "breche", "severe", "demain_9"]:
		var forge: Dictionary = RunForge.hero_forge(hero_id)
		assert_str(str(forge.get("weapon", ""))).is_not_empty()
		var tracks: Array = forge.get("tracks", [])
		assert_int(tracks.size()).is_equal(3)
		for track: Dictionary in tracks:
			for key: String in track["stats"]:
				assert_bool(StatCatalog.item_target(key).is_empty()).override_failure_message(
					"%s / %s : clé %s inconnue" % [hero_id, track["id"], key]).is_false()
				assert_bool(key in ["damage_mult", "damage_mult_x"]).is_false()


func test_forge_uses_interact_instead_of_the_ultimate_button() -> void:
	var ultimate := InputEventJoypadButton.new()
	ultimate.button_index = JOY_BUTTON_Y
	ultimate.pressed = true
	get_viewport().push_input(ultimate)
	assert_bool(get_tree().paused).is_false()

	var interact := InputEventJoypadButton.new()
	interact.button_index = JOY_BUTTON_X
	interact.pressed = true
	get_viewport().push_input(interact)
	assert_bool(get_tree().paused).is_true()
	get_viewport().push_input(interact)
	assert_bool(get_tree().paused).is_false()


func test_elite_reward_guarantees_ferrite_and_wallet_survives_a_restore() -> void:
	# GDD Monnaies & matériaux : l'Élite garantit sa ferrite (table `elite`), l'ennemi normal donne de l'or (F1)
	server.reward_forge(3, false)
	assert_int(server.forge_state()["gold"]).is_equal(42)
	var saved: Dictionary = server.snapshot()
	# L'ennemi normal lâche parfois une ferrite (4,2 %, selon la graine) : on compare à la ferrite détenue avant l'Élite
	var ferrite_before := int(server.forge_state()["ferrite"])
	server.reward_forge(3, true)
	assert_int(server.forge_state()["ferrite"]).is_equal(ferrite_before + 1)
	assert_int(server.forge_state()["gold"]).is_equal(56)
	server.restore(saved)
	assert_int(server.forge_state()["ferrite"]).is_greater_equal(1)
	assert_int(server.forge_state()["gold"]).is_equal(42)


func test_combat_kill_credits_gold_once_and_wave_blocks_purchases() -> void:
	director.current_wave = 1
	director._enter(director.Phase.WAVE)
	var entry := {"type": "faucheur", "elite": true, "affix": ""}
	director._spawn_enemy(entry, Vector3(10, 0, 10))
	var enemy := director.get_child(director.get_child_count() - 1) as Node3D
	var attack := {"team": "hero", "source": hero}
	Combat.hit(enemy, 10000.0, hero.global_position, 0.0, attack)
	Combat.hit(enemy, 10000.0, hero.global_position, 0.0, attack)
	# Le butin tombe au sol : rien n'est crédité avant le ramassage (GDD Monnaies & matériaux, règle 3)
	assert_int(server.forge_state()["gold"]).is_equal(40)
	for pickup in get_tree().get_nodes_in_group("loot_pickup"):
		pickup.call("collect")
		pickup.call("collect")
	assert_int(server.forge_state()["gold"]).is_equal(53)
	assert_int(server.forge_state()["ferrite"]).is_equal(2)
	assert_str(server.buy_at_forge("track:rallonge")).is_not_empty()
	assert_int(server.forge_state()["rank"]).is_equal(0)
	director._enter(director.Phase.BREAK)
	Rng.authority_override = 0
	assert_str(server.buy_at_forge("track:rallonge")).is_not_empty()
	assert_int(server.forge_state()["gold"]).is_equal(53)


func test_second_mutation_unlocks_at_rank_four_and_survives_restore() -> void:
	assert_str(server.buy_at_forge("resonance")).is_not_empty()
	var prepared := {"gold": 250, "ferrite": 4, "bones": 1, "tracks": {"rallonge": 2}}
	server.restore({"forge": prepared})
	var cooldown: float = hero.call("stat", "skill_cooldown_mult")
	assert_str(server.buy_at_forge("resonance")).is_empty()
	assert_str(server.buy_at_forge("tranchant")).is_not_empty()
	assert_int(server.forge_state()["gold"]).is_equal(175)
	assert_int(server.forge_state()["bones"]).is_equal(0)
	assert_float(hero.call("stat", "skill_cooldown_mult")).is_equal_approx(cooldown * 0.8, 0.001)
	var saved: Dictionary = server.snapshot()
	server.restore({"forge": prepared})
	server.restore(saved)
	server.restore(saved)
	assert_array(server.forge_state()["mutations"]).is_equal(["resonance"])
	assert_float(hero.call("stat", "skill_cooldown_mult")).is_equal_approx(cooldown * 0.8, 0.001)
	assert_float(hero.call("stat", "sword_reach_mult")).is_equal_approx(1.2, 0.001)
	server.restore({"forge": {"gold": 180, "ferrite": 4, "bones": 1, "tracks": {"rallonge": 2, "lame": 2},
		"mutation": "resonance"}})
	assert_str(server.buy_at_forge("tranchant")).is_empty()
	assert_str(server.buy_at_forge("tranchant")).is_not_empty()
	assert_array(server.forge_state()["mutations"]).is_equal(["resonance", "tranchant"])
	# Tranchant +0,2 de vitesse d'attaque, rendements décroissants compris (GDD Multijoueur PVE F12, K = 1,5) : ×1,176
	var k := float(GameData.get_domain("stats")["stats"]["attack_speed_mult"].get("soft_cap", 0.0))
	assert_float(hero.call("stat", "attack_speed_mult")).is_equal_approx(1.0 + StatBlock.soft_capped(0.2, k), 0.001)


## Pas de limite à 4 croissants, mais le plafond des effets empilables (GDD Multijoueur PVE, recommandation 6, 2026-11-22) :
## au plus `crescent_count_add.max` (6) croissants en plus des 2 de base, quelles que soient les sources.
func test_severe_crescent_track_goes_past_four_and_stops_at_the_stack_cap() -> void:
	arena.queue_free()
	await get_tree().process_frame
	_start_arena("severe")
	server.restore({"forge": {"gold": 9999, "ferrite": 99}})
	for i in 5:
		assert_str(server.buy_at_forge("track:croissant")).is_empty()
	assert_str(hero.call("crescent_prompt")).contains("7 / 7")
	var items := ItemDB.items_for_hero(ItemDB.data(), "severe")
	var shard: Dictionary = items.filter(func(item): return item["id"] == "crescent_count_epique")[0]
	hero.call("add_item", shard)
	hero.call("add_item", shard)
	hero.call("add_item", shard)
	var cap := 2 + int(GameData.get_domain("stats")["stats"]["crescent_count_add"]["max"])
	assert_str(hero.call("crescent_prompt")).contains("%d / %d" % [cap, cap])


func test_each_hero_buys_their_own_tracks_in_the_shop() -> void:
	var cases := {
		"breche": ["blindage", "armor", 10.0],
		"severe": ["braise", "braise_detonation_mult", 0.25],
		"demain_9": ["appui", "runner_dash_refund", 0.15],
	}
	for hero_id: String in cases:
		arena.queue_free()
		await get_tree().process_frame
		_start_arena(hero_id)
		server.restore({"forge": {"gold": 250, "ferrite": 8}})
		var case: Array = cases[hero_id]
		var before: float = hero.call("stat", case[1])
		var shop := arena.get_node("HUD/ForgeShop")
		shop.call("open")
		var button: Button = shop.get("_track_buttons")[case[0]]
		assert_bool(button.disabled).is_false()
		assert_str(_effect_text(shop, case[0])).contains("→")
		button.pressed.emit()
		button.pressed.emit()
		assert_int(server.forge_state()["rank"]).is_equal(2)
		assert_float(hero.call("stat", case[1])).is_equal_approx(before + 2.0 * float(case[2]), 0.001)
		shop.call("_close")


func test_short_match_opens_forge_and_earns_mutation_materials() -> void:
	arena.queue_free()
	await get_tree().process_frame
	_start_arena("fantassin", "tranche")
	var shop := arena.get_node("HUD/ForgeShop")
	shop.call("open")
	assert_bool(get_tree().paused).is_true()
	shop.call("_close")
	for wave in [2, 4, 6, 8]:
		director.current_wave = wave
		director._enter(director.Phase.WAVE)
		director._end_wave()
	assert_int(server.forge_state()["bones"]).is_equal(2)
	assert_int(server.forge_state()["ferrite"]).is_equal(9)
	assert_int(server.forge_state()["gold"]).is_equal(280)


func test_suspended_match_restores_shop_balance_and_weapon() -> void:
	assert_str(server.buy_at_forge("track:rallonge")).is_empty()
	var expected: Dictionary = server.forge_state()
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
	assert_dict(server.forge_state()).is_equal(expected)
	assert_int(director.phase).is_equal(director.Phase.PREP)
	assert_str(arena.get_node("HUD/Wave").text).is_equal("Prépare-toi…")
	assert_float(hero.call("stat", "sword_reach_mult")).is_equal_approx(1.1, 0.001)


## Près d'un point d'intérêt d'événement (Autel du Pacte), Interagir sert l'événement et n'ouvre pas le Forgeron.
func test_interact_near_an_event_altar_makes_the_pact_instead_of_opening_the_forge() -> void:
	# Arrange : un autel sous les pieds du héros
	await get_tree().physics_frame
	var events: Node = director.get("events")
	events.call("start_event", "autel_pacte")
	var altar := events.call("altar") as Node3D
	altar.global_position = hero.global_position
	for i in 4:
		await get_tree().physics_frame
	var before := float(hero.get("max_health"))
	# Act
	var interact := InputEventJoypadButton.new()
	interact.button_index = JOY_BUTTON_X
	interact.pressed = true
	get_viewport().push_input(interact)
	await get_tree().process_frame
	# Assert
	assert_bool((arena.get_node("HUD/ForgeShop").get("_panel") as Control).visible).is_false()
	assert_float(float(hero.get("max_health"))).is_equal_approx(before * 0.9, 0.01)


# --- Écran du Forgeron (refonte 2026-11-13) ---------------------------------------------------------------------

func test_screen_introduces_vulcain_and_explains_how_to_use_it() -> void:
	# Arrange
	var shop := arena.get_node("HUD/ForgeShop")
	# Act
	shop.call("open")
	# Assert : titre clair, Vulcain 2.0 présenté, mode d'emploi en trois étapes, arme et rang total, coût lisible
	var panel := shop.get("_panel") as Control
	var intro := panel.find_child("Intro", true, false) as Label
	assert_str((panel.find_child("Title", true, false) as Label).text).is_equal("Le Forgeron")
	assert_str(intro.text).contains("Vulcain 2.0")
	assert_int(intro.text.length()).is_less_equal(90)
	assert_int((panel.find_child("Steps", true, false) as Control).get_child_count()).is_equal(3)
	assert_str((shop.get("_weapon") as Label).text).is_equal("Épée d’énergie — rang 0 / 7")
	assert_str((shop.get("_track_buttons")["rallonge"] as Button).text).is_equal("Forger  ·  40 or  ·  1 ferrite")


func test_screen_wallet_shows_icons_and_amounts_of_the_open_shop() -> void:
	# Arrange
	server.restore({"forge": {"gold": 123, "ferrite": 4, "bones": 1}})
	var shop := arena.get_node("HUD/ForgeShop")
	# Act
	shop.call("open")
	# Assert : la bourse de l'écran (icônes + nombres, pas une ligne de texte) suit le portefeuille
	var bar := (shop.get("_panel") as Control).find_child("ForgeWalletBar", true, false)
	assert_object(bar).is_not_null()
	assert_str(bar.call("count_label", "gold").text).is_equal("123")
	assert_str(bar.call("count_label", "ferrite").text).is_equal("4")


func test_mutations_are_one_sentence_until_weapon_rank_two_then_cards() -> void:
	# Arrange : arme au rang 0
	var shop := arena.get_node("HUD/ForgeShop")
	shop.call("open")
	# Assert : une phrase, pas de boutons grisés
	assert_bool((shop.get("_mutation_row") as Control).visible).is_false()
	assert_str((shop.get("_mutation_lock") as Label).text).is_equal(
		"Se débloquent au rang 2 de l’arme (ton arme est au rang 0).")
	# Act : arme au rang 2
	server.restore({"forge": {"gold": 400, "ferrite": 12, "bones": 1, "tracks": {"rallonge": 2}}})
	shop.call("_refresh")
	# Assert : deux cartes lisibles, achetables, avec leur effet « avant → après »
	assert_bool((shop.get("_mutation_row") as Control).visible).is_true()
	var edge := shop.get("_edge") as Button
	assert_bool(edge.disabled).is_false()
	assert_str(edge.text).is_equal("Muter  ·  75 or  ·  1 os")
	var preview := shop.get("_mutation_previews")["tranchant"] as VBoxContainer
	assert_str((preview.get_child(1) as RichTextLabel).get_parsed_text()).contains("→")
	# Act : une mutation achetée, la suivante attend le rang 4
	edge.pressed.emit()
	# Assert
	var echo := shop.get("_echo") as Button
	assert_bool((shop.get("_mutation_active")["tranchant"] as Control).visible).is_true()
	# La carte active garde son effet (valeur actuelle) au lieu d'être vide
	var active_effect := (shop.get("_mutation_previews")["tranchant"] as Node).get_child(1) as RichTextLabel
	# Valeur réelle : +0,2 de vitesse d'attaque après rendements décroissants (F12, K = 1,5) → ×1,18
	assert_str(active_effect.get_parsed_text()).contains("×1,18")
	assert_bool(edge.visible).is_false()
	assert_bool(echo.disabled).is_true()
	assert_str((shop.get("_reasons")[echo] as Label).text).is_equal("Rang 4 de l’arme requis")
	assert_str((shop.get("_mutation_lock") as Label).text).contains("rang 4")


func test_unaffordable_track_is_disabled_with_a_short_reason() -> void:
	# Arrange
	server.restore({"forge": {"gold": 20, "ferrite": 0, "bones": 0}})
	var shop := arena.get_node("HUD/ForgeShop")
	# Act
	shop.call("open")
	# Assert
	var button := shop.get("_track_buttons")["lame"] as Button
	var reason := shop.get("_reasons")[button] as Label
	assert_bool(button.disabled).is_true()
	assert_bool(reason.visible).is_true()
	assert_str(reason.text).is_equal("Il manque 20 or et 1 ferrite")
	var sheet: Control = shop.get("sheet")
	if sheet == null:
		# Rien d'achetable : le focus va au bouton « Reprendre la partie »
		assert_object(get_viewport().gui_get_focus_owner()).is_same(shop.get("_close_button"))
	else:
		# Fiche v3 : la liste reste lisible au clavier ; le bouton FORGER est grisé et le motif écrit dessous
		assert_object(get_viewport().gui_get_focus_owner()).is_same(sheet.find_child("Row_rallonge", true, false))
		assert_bool((sheet.find_child("ForgeButton", true, false) as Button).disabled).is_true()
		assert_str((sheet.find_child("Reason", true, false) as Label).text).is_equal("Il manque 20 or et 1 ferrite")


func test_mastered_track_shows_mastered_instead_of_a_button() -> void:
	# Arrange
	server.restore({"forge": {"gold": 999, "ferrite": 30, "tracks": {"rallonge": 3}}})
	var shop := arena.get_node("HUD/ForgeShop")
	# Act
	shop.call("open")
	# Assert
	assert_bool((shop.get("_track_buttons")["rallonge"] as Button).visible).is_false()
	assert_bool((shop.get("_track_mastered")["rallonge"] as Control).visible).is_true()
	assert_int((shop.get("_track_previews")["rallonge"] as Node).get_child_count()).is_equal(0)
	var sheet: Control = shop.get("sheet")
	var focus_target: Control = shop.get("_track_buttons")["lame"] if sheet == null \
		else sheet.find_child("Row_lame", true, false)
	assert_object(get_viewport().gui_get_focus_owner()).is_same(focus_target)


func test_no_visible_text_of_the_screen_is_below_20_px() -> void:
	# Arrange
	server.restore({"forge": {"gold": 400, "ferrite": 12, "bones": 1, "tracks": {"rallonge": 2}}})
	var shop := arena.get_node("HUD/ForgeShop")
	# Act
	shop.call("open")
	# Assert : base 1920×1080 (ADR-0014), aucun texte sous 20 px
	var small: Array[String] = []
	for node in (shop.get("_panel") as Node).find_children("*", "Control", true, false):
		var size := 0
		if node is Label or node is Button:
			size = (node as Control).get_theme_font_size("font_size")
		elif node is RichTextLabel:
			size = (node as Control).get_theme_font_size("normal_font_size")
		else:
			continue
		if (node as Control).is_visible_in_tree() and size < 20:
			small.append("%s (%d px)" % [node.name, size])
	assert_array(small).is_empty()
