extends GdUnitTestSuite

const Arena := preload("res://src/levels/arena/arena.tscn")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const RunForge := preload("res://src/gameplay/match/run_forge.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")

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


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func test_shop_can_be_used_in_prep_and_buys_first_upgrade() -> void:
	var shop := arena.get_node("HUD/ForgeShop")
	var damage: float = hero.call("stat", "damage_mult")
	assert_int(server.forge_state()["gold"]).is_equal(40)
	shop.call("open")
	assert_bool(get_tree().paused).is_true()
	var upgrade: Button = shop.get("_upgrade")
	assert_bool(upgrade.disabled).is_false()
	assert_object(get_viewport().gui_get_focus_owner()).is_same(upgrade)
	upgrade.pressed.emit()
	assert_int(server.forge_state()["gold"]).is_equal(0)
	assert_int(server.forge_state()["ferrite"]).is_equal(0)
	assert_int(server.forge_state()["rank"]).is_equal(1)
	assert_float(hero.call("stat", "damage_mult")).is_equal_approx(damage + 0.1, 0.001)
	assert_bool(upgrade.disabled).is_true()
	assert_str(server.forge_refusal("upgrade")).is_equal("Il manque 64 or et 2 ferrite")
	shop.call("_close")
	assert_bool(get_tree().paused).is_false()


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
	assert_str(server.buy_at_forge("upgrade")).is_not_empty()
	assert_int(server.forge_state()["rank"]).is_equal(0)
	director._enter(director.Phase.BREAK)
	Rng.authority_override = 0
	assert_str(server.buy_at_forge("upgrade")).is_not_empty()
	assert_int(server.forge_state()["gold"]).is_equal(53)


func test_second_mutation_unlocks_at_rank_four_and_survives_restore() -> void:
	assert_str(server.buy_at_forge("resonance")).is_not_empty()
	var prepared := {"gold": 250, "ferrite": 4, "bones": 1, "rank": 2}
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
	assert_float(hero.call("stat", "damage_mult")).is_equal_approx(1.2, 0.001)
	server.restore({"forge": {"gold": 180, "ferrite": 4, "bones": 1, "rank": 4, "mutation": "resonance"}})
	assert_str(server.buy_at_forge("tranchant")).is_empty()
	assert_str(server.buy_at_forge("tranchant")).is_not_empty()
	assert_array(server.forge_state()["mutations"]).is_equal(["resonance", "tranchant"])
	assert_float(hero.call("stat", "attack_speed_mult")).is_equal_approx(1.2, 0.001)


func test_severe_can_spend_the_late_game_surplus_on_all_remaining_upgrades() -> void:
	arena.queue_free()
	await get_tree().process_frame
	_start_arena("severe")
	server.restore({"forge": {"gold": 451, "ferrite": 17, "bones": 1, "rank": 5, "mutation": "tranchant"}})
	assert_str(server.buy_at_forge("augment")).is_empty()
	assert_str(server.buy_at_forge("augment")).is_empty()
	assert_str(server.buy_at_forge("resonance")).is_empty()
	assert_int(server.forge_state()["gold"]).is_equal(126)
	assert_str(hero.call("crescent_prompt")).contains("4 / 4")
	assert_str(server.buy_at_forge("augment")).is_not_empty()
	server.restore({"forge": {"rank": 5, "crescent_rank": 2}})
	assert_str(hero.call("crescent_prompt")).contains("4 / 4")


func test_each_hero_can_buy_their_augment_in_the_shop() -> void:
	var cases := {
		"fantassin": ["recall_cut_mult", 1.6],
		"breche": ["rempart_range_mult", 1.3],
		"demain_9": ["runner_dash_refund", 0.30],
	}
	for hero_id: String in cases:
		arena.queue_free()
		await get_tree().process_frame
		_start_arena(hero_id)
		server.restore({"forge": {"gold": 250, "ferrite": 8, "rank": 4}})
		var shop := arena.get_node("HUD/ForgeShop")
		shop.call("open")
		var button: Button = shop.get("_augment")
		assert_bool(button.disabled).is_false()
		button.pressed.emit()
		button.pressed.emit()
		assert_int(server.forge_state()["gold"]).is_equal(0)
		assert_int(server.forge_state()["augment_rank"]).is_equal(2)
		assert_float(hero.call("stat", cases[hero_id][0])).is_equal_approx(cases[hero_id][1], 0.001)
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


func test_severe_loot_combines_with_forge_and_shares_the_limit() -> void:
	arena.queue_free()
	await get_tree().process_frame
	_start_arena("severe", "tranche")
	var items := ItemDB.items_for_hero(ItemDB.data(), "severe")
	var shard: Dictionary = items.filter(func(item): return item["id"] == "crescent_count_epique")[0]
	server.restore({"forge": {"rank": 4, "gold": 400, "ferrite": 10}})
	hero.call("add_item", shard)
	assert_str(hero.call("crescent_prompt")).contains("3 / 3")
	assert_str(server.buy_at_forge("augment")).is_empty()
	assert_str(hero.call("crescent_prompt")).contains("4 / 4")
	assert_str(server.buy_at_forge("augment")).contains("Limite")
	assert_int(server.forge_state()["gold"]).is_equal(300)


func test_suspended_match_restores_shop_balance_and_weapon() -> void:
	assert_str(server.buy_at_forge("upgrade")).is_empty()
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
	assert_float(hero.call("stat", "damage_mult")).is_equal_approx(1.1, 0.001)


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
