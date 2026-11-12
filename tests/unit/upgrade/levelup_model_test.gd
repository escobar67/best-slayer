# Modèle pur de l'écran d'amélioration (GDD Écran d'amélioration R1, R2, R3, R7, R9, R10 ; story ecran-d-amelioration-001).
extends GdUnitTestSuite

const Model := preload("res://src/ui/levelup_model.gd")


func _items(n: int) -> Array:
	var out: Array = []
	for i in n:
		out.append({"id": "obj_%d" % i, "rarity": "commun"})
	return out


func test_two_level_ups_queue_with_counter_in_title() -> void:
	var m := Model.new()
	m.enqueue(Model.KIND_LEVEL, 6)
	m.enqueue(Model.KIND_LEVEL, 7)
	assert_int(m.pending_count()).is_equal(2)
	m.open_next(0)
	assert_str(m.title()).is_equal("NIVEAU 6 !  (1/2)")
	assert_int(m.pending_count()).is_equal(1)
	assert_bool(m.close_current(1000)).is_true()
	m.open_next(1000)
	assert_str(m.title()).is_equal("NIVEAU 7 !  (2/2)")
	assert_bool(m.close_current(2000)).is_false()


func test_single_offer_has_no_counter_and_series_resets() -> void:
	var m := Model.new()
	m.enqueue(Model.KIND_LEVEL, 3)
	m.open_next(0)
	assert_str(m.title()).is_equal("NIVEAU 3 !")
	m.close_current(500)
	m.enqueue(Model.KIND_LEVEL, 4)
	m.open_next(600)
	assert_str(m.title()).is_equal("NIVEAU 4 !")


func test_boss_reward_goes_before_level_offers() -> void:
	var m := Model.new()
	m.enqueue(Model.KIND_LEVEL, 5)
	m.enqueue(Model.KIND_BOSS)
	m.open_next(0)
	assert_str(str(m.current["kind"])).is_equal(Model.KIND_BOSS)
	assert_bool(m.title().begins_with("RÉCOMPENSE DU BOSS")).is_true()


func test_open_policy_solo_vs_multiplayer() -> void:
	assert_bool(Model.should_auto_open(true, false)).is_true()
	assert_bool(Model.should_auto_open(false, false)).is_false()
	assert_bool(Model.should_auto_open(false, true)).is_true()
	assert_bool(Model.should_pause(true)).is_true()
	assert_bool(Model.should_pause(false)).is_false()


func test_second_request_is_blocked_until_confirmation() -> void:
	var m := Model.new()
	m.enqueue(Model.KIND_LEVEL, 2)
	m.open_next(0)
	assert_bool(m.can_send()).is_false()  # pas encore d'objets du serveur
	m.set_items(7, _items(3))
	assert_bool(m.begin_request("choice", 100)).is_true()
	assert_bool(m.begin_request("choice", 110)).is_false()
	assert_bool(m.begin_request("reroll", 120)).is_false()
	m.end_request(140)
	assert_int(m.last_latency_ms).is_equal(40)
	assert_bool(m.begin_request("reroll", 150)).is_true()


func test_shelve_puts_offer_back_in_front() -> void:
	var m := Model.new()
	m.enqueue(Model.KIND_LEVEL, 8)
	m.enqueue(Model.KIND_LEVEL, 9)
	m.open_next(0)
	m.shelve_current()
	assert_bool(m.is_open()).is_false()
	assert_int(m.pending_count()).is_equal(2)
	m.open_next(10)
	assert_int(int(m.current["level"])).is_equal(8)


func test_shelved_offer_reopens_with_same_items_and_no_new_draw() -> void:
	var m := Model.new()
	m.enqueue(Model.KIND_LEVEL, 4)
	m.open_next(0)
	m.set_items(12, _items(3))
	m.begin_request("choice", 5)
	assert_bool(m.shelve_current()).is_false()  # demande en vol : on ne range pas
	m.end_request(6)
	assert_bool(m.shelve_current()).is_true()
	m.open_next(100)
	assert_bool(m.has_items()).is_true()
	assert_int(int(m.current["id"])).is_equal(12)
	assert_array(m.current["items"]).has_size(3)


func test_clear_drops_everything_without_choice() -> void:
	var m := Model.new()
	m.enqueue(Model.KIND_LEVEL, 2)
	m.enqueue(Model.KIND_LEVEL, 3)
	m.open_next(0)
	m.clear()
	assert_bool(m.is_open()).is_false()
	assert_int(m.pending_count()).is_equal(0)
	assert_array(m.decision_seconds).is_empty()


func test_selection_is_clamped_to_cards() -> void:
	var m := Model.new()
	m.enqueue(Model.KIND_LEVEL, 2)
	m.open_next(0)
	m.set_items(1, _items(2))
	assert_int(m.move_selection(-1)).is_equal(0)
	assert_int(m.move_selection(1)).is_equal(1)
	assert_int(m.move_selection(1)).is_equal(1)


func test_owned_text() -> void:
	assert_str(Model.owned_text(0)).is_equal("Nouveau")
	assert_str(Model.owned_text(2)).is_equal("×2 → ×3")


func test_tags_from_stats_and_special() -> void:
	var tags := Model.tags_for({"stats": {"damage_mult": 0.1, "max_health_add": 20}, "special": "finisher_blast"})
	assert_array(tags).contains_exactly(["Feu", "Défense", "Attaque"])
	assert_array(Model.tags_for({"stats": {"skill_cooldown_mult": -0.1}})).contains_exactly(["Compétence"])
	assert_array(Model.tags_for({"stats": {}})).is_empty()


func test_unique_lists_every_effect_line() -> void:
	var u := {"rarity": "unique", "description": "+12 % dégâts\n+8 PV max\n\nBrûlure à l'impact"}
	assert_bool(Model.is_unique(u)).is_true()
	assert_array(Model.effect_lines(u)).has_size(3)
	assert_int(Model.best_rarity_rank([{"rarity": "rare"}, u])).is_equal(5)


func test_decision_durations_are_measured() -> void:
	var m := Model.new()
	m.enqueue(Model.KIND_LEVEL, 2)
	m.enqueue(Model.KIND_LEVEL, 3)
	m.open_next(0)
	m.close_current(2000)
	m.open_next(2000)
	m.close_current(6000)
	assert_float(m.average_decision_seconds()).is_equal_approx(3.0, 0.001)
