extends GdUnitTestSuite
## Augments revus le 2026-11-13 branchés sur le combat (design/audits/augments-2026-11-13/revue.md) :
## Cape du Dernier Souffle (Second souffle), Parade parfaite, Citadelle chargée, Braise contenue, Soufflet ardent,
## Premier pas, Boucle temporelle, Trois temps, Tempête de rouille, Tranche rouillée, plancher du Sablier.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")

var _root: Node3D
var _previous_hero: String


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	_root = Node3D.new()
	add_child(_root)


func after_test() -> void:
	MatchSettings.hero = _previous_hero
	_root.queue_free()
	await get_tree().process_frame


func _practice(id: String, distance: float) -> Array:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero(id)
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	var dummy := get_tree().get_first_node_in_group("training_dummy") as Node3D
	dummy.global_position = hero.global_position + Vector3.FORWARD * distance
	await get_tree().physics_frame
	await get_tree().physics_frame
	return [hero, dummy]


func _special(hero: Node, id: String, special: String) -> void:
	hero.add_item({"id": id, "special": special})


func test_cape_second_wind_saves_once_heals_on_hits_then_needs_kills() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	var dummy = scene[1]
	hero.hub_mode = false
	_special(hero, "cape_dernier_souffle", "last_breath")
	Combat.hit(hero, 9999.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	# 1 PV, plus le soin de riposte de l'onde du Second souffle si elle touche le mannequin
	assert_float(hero.health).is_less(20.0)
	assert_bool(hero._dead).is_false()
	assert_int(hero.second_wind_kills_left()).is_equal(30)
	assert_float(hero._riposte_left).is_greater(0.0)
	# Riposte : frapper soigne
	var before: float = hero.health
	Combat.hit(dummy, 40.0, hero.global_position, 0.0, hero._hero_opts({"tag": "combo"}))
	assert_float(hero.health).is_greater(before)
	# Pas rechargée : le coup mortel suivant tue
	hero._hurt_ticks = 0
	Combat.hit(hero, 9999.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	assert_bool(hero._dead).is_true()


func test_cape_recharges_after_enough_kills() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	hero.hub_mode = false
	_special(hero, "cape_dernier_souffle", "last_breath")
	Combat.hit(hero, 9999.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	for i in 30:
		hero.on_enemy_killed(null)
	assert_int(hero.second_wind_kills_left()).is_equal(0)
	hero._hurt_ticks = 0
	Combat.hit(hero, 9999.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	assert_bool(hero._dead).is_false()
	assert_float(hero.health).is_less(20.0)


func test_cape_old_suspension_flag_restores_as_recharging() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	hero.load_state({"items": [{"id": "cape_dernier_souffle", "special": "last_breath"}], "last_breath_used": true})
	assert_int(hero.second_wind_kills_left()).is_equal(30)


func test_breche_perfect_guard_fills_the_stock_only_with_the_augment() -> void:
	var scene := await _practice("breche", 2.5)
	var hero = scene[0]
	hero.hub_mode = false
	var kit = hero._roster_kit
	hero._use_skill()
	Combat.hit(hero, 10.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	var plain: float = kit.stored_impact
	assert_float(plain).is_less(32.0)
	hero._use_skill()
	hero._skill_cooldown_left = 0.0
	hero.add_item({"id": "perfect_guard_rare", "stats": {"perfect_guard_time": 0.17}})
	hero._use_skill()
	Combat.hit(hero, 10.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	assert_float(kit.stored_impact).is_equal_approx(32.0, 0.001)


func test_breche_charged_citadel_keeps_her_on_guard_after_the_wave() -> void:
	var scene := await _practice("breche", 2.5)
	var hero = scene[0]
	var kit = hero._roster_kit
	hero._release_ultimate()
	assert_float(kit.guard_left).is_equal(0.0)
	hero.add_item({"id": "citadel_charged_legendaire", "stats": {"citadel_stock_mult": 3}})
	hero._release_ultimate()
	assert_float(kit.guard_left).is_equal_approx(1.2, 0.001)


func test_severe_contained_seal_keeps_the_remaining_pulses_on_detonation() -> void:
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	var dummy = scene[1]
	hero.add_item({"id": "seal_contained_rare", "stats": {"seal_contained_mult": 1.0}})
	hero._use_skill()
	var kit = hero._roster_kit
	kit.tick(0.02)
	assert_int(kit._zone_left).is_equal(2)
	kit.on_melee_hit(dummy, true)
	assert_int(dummy._last).is_equal(26 + 2 * 12)


func test_severe_bellows_adds_pulses_to_the_seal() -> void:
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	hero.add_item({"id": "braise_pulses_add_epique", "stats": {"braise_pulses_add": 2}})
	hero._use_skill()
	assert_int(hero._roster_kit._zone_left).is_equal(5)


func test_demain_first_step_marks_on_the_way_out() -> void:
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	var dummy = scene[1]
	var kit = hero._roster_kit
	hero._use_skill()
	assert_bool(kit._marks.has(dummy.get_instance_id())).is_false()
	hero._use_skill()
	hero._skill_cooldown_left = 0.0
	hero.global_position = dummy.global_position - Vector3.FORWARD * 2.5
	hero.add_item({"id": "outbound_mark_rare", "stats": {"outbound_mark": 1}})
	hero._use_skill()
	assert_bool(kit._marks.has(dummy.get_instance_id())).is_true()


func test_demain_time_loop_refunds_the_skill_on_a_marked_return() -> void:
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	var dummy = scene[1]
	var kit = hero._roster_kit
	hero.add_item({"id": "return_skill_refund_super_rare", "stats": {"return_skill_refund": 0.35}})
	hero._use_skill()
	var full: float = hero._skill_cooldown_left
	kit.on_melee_hit(dummy, true)
	hero._use_skill()
	assert_float(hero._skill_cooldown_left).is_equal_approx(full - full * 0.35, 0.02)


func test_demain_three_beats_echoes_reset_the_skill() -> void:
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	var kit = hero._roster_kit
	_special(hero, "echo_marks_legendaire", "echo_marks")
	hero._release_ultimate()
	hero._skill_cooldown_left = 3.0
	for i in 3:
		kit.tick(0.11)
	for i in 3:
		kit.tick(0.4)
	assert_bool(kit._echoes.is_empty()).is_true()
	assert_float(hero._skill_cooldown_left).is_equal(0.0)


func test_hourglass_respects_demain_cooldown_floor() -> void:
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	_special(hero, "sablier_fele", "hourglass")
	hero._skill_cooldown_left = 1.2
	hero.on_enemy_killed(null)
	assert_float(hero._skill_cooldown_left).is_equal_approx(1.0, 0.0001)


func test_fantassin_rust_storm_readies_the_blade_and_locks_burst_gain() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	hero._skill_cooldown_left = 3.0
	hero._release_ultimate()
	assert_float(hero._skill_cooldown_left).is_equal(3.0)
	_special(hero, "storm_rust_legendaire", "storm_rust")
	hero._release_ultimate()
	assert_float(hero._skill_cooldown_left).is_equal(0.0)
	assert_int(hero._burst_gain_lock_ticks).is_greater(0)


func test_fantassin_rusted_cut_adds_marks_only_on_a_recall_armed_hit() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	hero.add_item({"id": "recall_rust_marks_rare", "stats": {"recall_rust_marks": 2}})
	hero._return_cut = false
	assert_int(hero._recall_rust_extra()).is_equal(0)
	hero._return_cut = true
	assert_int(hero._recall_rust_extra()).is_equal(2)
