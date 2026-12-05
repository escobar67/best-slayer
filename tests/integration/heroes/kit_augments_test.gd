extends GdUnitTestSuite
## Couvre : GDD Héros & compétences R8 — augments de kit du 2026-11-12 branchés sur les héros en jeu :
## flammèches, tessons et double couronne (Sévère), armure → puissance et blindage réactif (Brèche),
## allonge et marques de rouille (Fantassin), tempo volé (Demain-9).

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const STEP := 1.0 / 60.0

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


func _tick_hero(hero: Node, buttons := 0, count := 1) -> void:
	for i in count:
		hero.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, buttons if i == 0 else 0))
		hero._physics_process(STEP)


func _fly(kit: Object, ticks := 90) -> void:
	for i in ticks:
		if kit.bolts.count() == 0:
			return
		kit.tick(STEP)


# --- Sévère ---------------------------------------------------------------------------------------

func test_unique_severe_seal_ends_with_an_explosion() -> void:
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	hero.add_item({"id": "unique:severe", "stats": {}, "special": "unique_seal_burst"})
	hero._use_skill()
	var kit = hero._roster_kit
	var pulses := int(_kit("severe")["skill"]["pulses"])
	for i in pulses:
		kit.tick(0.4)
	assert_int(kit._zone_left).is_equal(0)
	assert_int(scene[1]._events.size()).is_greater_equal(pulses + 1)


func test_unique_breche_guard_releases_a_burst_on_first_hit() -> void:
	var scene := await _practice("breche", 2.0)
	var hero = scene[0]
	hero.add_item({"id": "unique:breche", "stats": {}, "special": "unique_guard_burst"})
	hero._use_skill()
	var kit = hero._roster_kit
	kit.store_impact(10.0)
	var first: int = scene[1]._events.size()
	assert_int(first).is_greater(0)
	kit.store_impact(10.0)
	assert_int(scene[1]._events.size()).is_equal(first)


func test_unique_fantassin_recall_launches_four_new_blades() -> void:
	var scene := await _practice("fantassin", 9.0)
	var hero = scene[0]
	hero.add_item({"id": "unique:fantassin", "stats": {}, "special": "unique_recall_blades"})
	hero._use_skill()
	assert_int(hero._boomerangs.size()).is_equal(1)
	hero._use_skill()
	assert_int(hero._boomerangs.size()).is_equal(5)


func test_unique_demain_return_bursts_at_departure() -> void:
	var scene := await _practice("demain_9", 9.0)
	var hero = scene[0]
	hero.add_item({"id": "unique:demain", "stats": {}, "special": "unique_anchor_burst"})
	assert_int(hero.special_count("unique_anchor_burst")).is_equal(1)
	hero._use_skill()
	assert_float(hero.global_position.distance_to(hero._roster_kit._anchor)).is_greater(1.0)
	(scene[1] as Node3D).global_position = hero.global_position + Vector3.RIGHT * 1.8
	await get_tree().physics_frame
	hero._use_skill()
	assert_int(scene[1]._events.size()).is_greater(0)

func test_severe_seal_without_augment_launches_no_ember() -> void:
	var scene := await _practice("severe", 4.7)
	var kit = scene[0]._roster_kit
	scene[0]._use_skill()
	kit.tick(0.02)
	assert_int(kit.bolts.count()).is_equal(0)
	assert_int(scene[1]._events.size()).is_equal(1)


func test_severe_seal_pulse_launches_an_ember_that_hits_for_its_own_damage() -> void:
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	var dummy = scene[1]
	hero.add_item({"id": "test_ember", "stats": {"ember_count_add": 1}})
	hero._use_skill()
	var kit = hero._roster_kit
	kit.tick(0.02)
	assert_int(kit.bolts.count()).is_equal(1)
	assert_int(dummy._last).is_equal(int(_kit("severe")["skill"]["damage"]))
	kit._zone_left = 0
	_fly(kit)
	assert_int(kit.bolts.count()).is_equal(0)
	assert_int(dummy._last).is_equal(int(hero.hero["skill"]["ember_damage"]))   # 7 depuis le 2026-11-22 (parité B10)
	assert_str(dummy._last_move).is_equal("Flammèche")
	assert_int(dummy._events.size()).is_equal(2)


func test_severe_two_ember_copies_launch_two_embers_per_pulse() -> void:
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	hero.add_item({"id": "test_ember", "stats": {"ember_count_add": 2}})
	hero._use_skill()
	hero._roster_kit.tick(0.02)
	assert_int(hero._roster_kit.bolts.count()).is_equal(2)


func test_severe_ember_flies_to_an_enemy_outside_the_seal() -> void:
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	var inside = scene[1]
	var outside = inside.duplicate()
	_root.add_child(outside)
	outside.global_position = hero.global_position + Vector3.FORWARD * 4.7 + Vector3.RIGHT * 6.0
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item({"id": "test_ember", "stats": {"ember_count_add": 1}})
	hero._use_skill()
	var kit = hero._roster_kit
	kit.tick(0.02)
	kit._zone_left = 0
	_fly(kit)
	assert_int(outside._last).is_equal(int(hero.hero["skill"]["ember_damage"]))   # 7 depuis le 2026-11-22
	assert_int(inside._events.size()).is_equal(1)


func test_severe_finisher_split_launches_shards_in_front() -> void:
	var scene := await _practice("severe", 6.4)
	var hero = scene[0]
	var dummy = scene[1]
	hero.add_item({"id": "test_shard", "stats": {"shard_count_add": 2}})
	var kit = hero._roster_kit
	hero._attack_dir = Vector3.FORWARD
	kit._crescent_split(hero.global_position + Vector3.FORWARD * 4.0 + Vector3.UP)
	assert_int(kit.bolts.count()).is_equal(2)
	var before: int = dummy._events.size()
	_fly(kit)
	assert_int(kit.bolts.count()).is_equal(0)
	assert_int(dummy._events.size() - before).is_greater_equal(1)
	assert_str(dummy._last_move).is_equal("Tesson")
	assert_int(dummy._last).is_equal(8)


func test_severe_finisher_without_augment_launches_no_shard() -> void:
	var scene := await _practice("severe", 6.4)
	var kit = scene[0]._roster_kit
	kit._crescent_split(scene[0].global_position + Vector3.FORWARD * 4.0 + Vector3.UP)
	assert_int(kit.bolts.count()).is_equal(0)


func test_severe_double_crown_hits_a_second_time_at_reduced_damage() -> void:
	var scene := await _practice("severe", 8.0)
	var hero = scene[0]
	var dummy = scene[1]
	hero.add_item({"id": "test_crown", "stats": {"couronne_echo_mult": 0.5}})
	var u: Dictionary = Roster.data("severe")["ultimate"]
	_tick_hero(hero, 0, 24)
	_tick_hero(hero, InputFrame.ULTIMATE, roundi(float(u["windup"]) * 60.0) - 1)
	_tick_hero(hero, 0, 25)
	assert_int(dummy._events.size()).is_equal(1)
	assert_int(dummy._last).is_equal(int(u["damage"]))
	_tick_hero(hero, 0, 50)
	assert_int(dummy._events.size()).is_equal(2)
	assert_int(dummy._last).is_between(floori(float(u["damage"]) * 0.5), ceili(float(u["damage"]) * 0.5))


func test_severe_crown_without_augment_hits_once() -> void:
	var scene := await _practice("severe", 8.0)
	var hero = scene[0]
	_tick_hero(hero, 0, 24)
	_tick_hero(hero, InputFrame.ULTIMATE, 59)
	_tick_hero(hero, 0, 80)
	assert_int(scene[1]._events.size()).is_equal(1)


func test_severe_next_crown_is_back_to_full_damage_after_an_echo() -> void:
	var scene := await _practice("severe", 8.0)
	var hero = scene[0]
	var kit = hero._roster_kit
	hero.add_item({"id": "test_crown", "stats": {"couronne_echo_mult": 0.5}})
	kit._crown_scale = 0.5
	kit.ultimate(Vector3.FORWARD)
	assert_float(kit._crown_scale).is_equal(1.0)
	assert_float(kit._crown_echo_in).is_greater(0.0)
	kit.reset()
	assert_float(kit._crown_echo_in).is_less(0.0)


# --- Brèche ---------------------------------------------------------------------------------------

func test_breche_armor_power_augment_raises_the_damage_gained_from_armor() -> void:
	var scene := await _practice("breche", 9.0)
	var hero = scene[0]
	var base: float = hero.damage_multiplier()
	hero.add_item({"id": "test_armor", "stats": {"armor": 40.0}})
	assert_float(hero.armor_power_bonus()).is_equal_approx(0.136, 0.001)
	hero.add_item({"id": "test_power", "stats": {"armor_power_mult": 0.3}})
	assert_float(hero.armor_power_bonus()).is_equal_approx(0.1768, 0.001)
	assert_float(hero.damage_multiplier()).is_equal_approx(base * 1.1768, 0.001)


func test_breche_guarded_hits_build_armor_up_to_the_cap() -> void:
	var scene := await _practice("breche", 9.0)
	var hero = scene[0]
	var kit = hero._roster_kit
	var armor: float = hero.stat("armor")
	hero.add_item({"id": "test_guard", "stats": {"guard_armor_add": 1}})
	hero.hub_mode = false
	hero._use_skill()
	Combat.hit(hero, 10.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	assert_float(kit.guard_armor).is_equal(2.0)
	assert_float(hero.stat("armor")).is_equal(armor + 2.0)
	for i in 15:
		kit.store_impact(1.0)
	assert_float(kit.guard_armor).is_equal(20.0)
	assert_float(hero.stat("armor")).is_equal(armor + 20.0)
	assert_float(hero.armor_power_bonus()).is_equal_approx(0.068, 0.001)


func test_breche_guard_without_augment_builds_no_armor() -> void:
	var scene := await _practice("breche", 9.0)
	var hero = scene[0]
	var armor: float = hero.stat("armor")
	hero._roster_kit.store_impact(10.0)
	assert_float(hero._roster_kit.guard_armor).is_equal(0.0)
	assert_float(hero.stat("armor")).is_equal(armor)


func test_breche_guard_armor_survives_death_reset_and_a_saved_game() -> void:
	var scene := await _practice("breche", 9.0)
	var hero = scene[0]
	var kit = hero._roster_kit
	hero.add_item({"id": "test_guard", "stats": {"guard_armor_add": 1}})
	for i in 3:
		kit.store_impact(1.0)
	kit.reset()
	assert_float(kit.guard_armor).is_equal(6.0)
	assert_float(float(hero.save_state()["guard_armor"])).is_equal(6.0)
	var armor: float = hero.stat("armor")
	kit.set_guard_armor(0.0)
	assert_float(hero.stat("armor")).is_equal(armor - 6.0)
	kit.set_guard_armor(6.0)
	kit.set_guard_armor(6.0)
	assert_float(hero.stat("armor")).is_equal(armor)


func test_breche_sheet_and_cards_show_the_damage_gained_from_armor() -> void:
	var scene := await _practice("breche", 9.0)
	var hero = scene[0]
	hero.add_item({"id": "test_armor", "stats": {"armor": 40.0}})
	var context := HudModel.stat_context(hero)
	var rows := HudModel.stat_rows(hero.stat_block, {}, context)
	var power: Array = rows.filter(func(row: Dictionary) -> bool: return row["key"] == "armor_power")
	assert_int(power.size()).is_equal(1)
	assert_str(str(power[0]["text"])).is_equal("+13,6 %")
	var preview := HudModel.item_preview(hero.stat_block, {"id": "more", "stats": {"armor": 20.0}},
		StatCatalog.apply_item, context)
	var line: Array = preview.filter(func(row: Dictionary) -> bool: return row["label"] == "Dégâts gagnés grâce à l’armure")
	assert_int(line.size()).is_equal(1)
	assert_str(str(line[0]["before"])).is_equal("+13,6 %")
	assert_str(str(line[0]["after"])).is_equal("+20,4 %")


func test_breche_passive_card_without_bonus_armor_says_it_changes_nothing_yet() -> void:
	var scene := await _practice("breche", 9.0)
	var hero = scene[0]
	var preview := HudModel.item_preview(hero.stat_block, {"id": "power", "stats": {"armor_power_mult": 0.3}},
		StatCatalog.apply_item, HudModel.stat_context(hero))
	var line: Array = preview.filter(func(row: Dictionary) -> bool: return row["label"] == "Dégâts gagnés grâce à l’armure")
	assert_int(line.size()).is_equal(1)
	assert_bool(bool(line[0]["unchanged"])).is_true()


func test_fantassin_offer_drops_the_rust_card_once_the_stat_is_capped() -> void:
	var scene := await _practice("fantassin", 9.0)
	var hero = scene[0]
	hero.add_item({"id": "test_rust", "stats": {"rust_marks_add": 2}})
	var excluded := ItemDB.capped_kit_stats(ItemDB.data(), "fantassin", hero.stat_block)
	assert_array(excluded).contains(["rust_marks_add"])
	for seed_value in 20:
		Rng.begin_match(900 + seed_value)
		for item: Dictionary in ItemDB.roll_choices(3, hero.inventory, "loot:1", "", 0.0, "fantassin", excluded):
			assert_bool((item.get("stats", {}) as Dictionary).has("rust_marks_add")).is_false()


## Plafonds des effets empilables (GDD Multijoueur PVE, recommandation 6, 2026-11-22) : sous la borne de `stats.json`,
## les cartes de projectiles restent proposées ; à la borne (6 croissants, 10 tessons, 4 flammèches en plus), elles ne
## le sont plus (une carte sans effet n'est jamais offerte).
func test_severe_projectile_cards_are_dropped_only_at_their_stack_cap() -> void:
	var scene := await _practice("severe", 9.0)
	var hero = scene[0]
	hero.add_item({"id": "test_few", "stats": {"ember_count_add": 1, "shard_count_add": 2, "crescent_count_add": 1}})
	assert_array(ItemDB.capped_kit_stats(ItemDB.data(), "severe", hero.stat_block)).is_empty()
	hero.add_item({"id": "test_many", "stats": {"ember_count_add": 6, "shard_count_add": 12, "crescent_count_add": 8}})
	var capped: Array = ItemDB.capped_kit_stats(ItemDB.data(), "severe", hero.stat_block)
	capped.sort()
	assert_array(capped).is_equal(["crescent_count_add", "ember_count_add", "shard_count_add"])


func test_other_heroes_have_no_armor_power_line() -> void:
	var scene := await _practice("severe", 9.0)
	var hero = scene[0]
	hero.add_item({"id": "test_armor", "stats": {"armor": 40.0}})
	assert_float(hero.armor_power_bonus()).is_equal(0.0)
	var rows := HudModel.stat_rows(hero.stat_block, {}, HudModel.stat_context(hero))
	assert_array(rows.filter(func(row: Dictionary) -> bool: return row["key"] == "armor_power")).is_empty()


# --- Fantassin ------------------------------------------------------------------------------------

func test_fantassin_reach_augment_lets_the_combo_hit_a_farther_target() -> void:
	var scene := await _practice("fantassin", 3.6)
	var hero = scene[0]
	var dummy = scene[1]
	_tick_hero(hero, InputFrame.ATTACK, 20)
	assert_int(dummy._events.size()).is_equal(0)
	_tick_hero(hero, 0, 60)
	hero.global_position = dummy.global_position + Vector3.BACK * 3.6
	hero.add_item({"id": "test_reach", "stats": {"sword_reach_mult": 0.35}})
	assert_float(hero.melee_reach()).is_equal_approx(hero.attack_range * 1.35, 0.001)
	_tick_hero(hero, InputFrame.ATTACK, 20)
	assert_int(dummy._events.size()).is_greater_equal(1)


func test_fantassin_rust_augment_allows_one_more_mark() -> void:
	var scene := await _practice("fantassin", 2.0)
	var hero = scene[0]
	var enemy: Node3D = auto_free(Node3D.new())
	_root.add_child(enemy)
	enemy.add_to_group("enemy")
	for i in 6:
		hero._add_rust(enemy)
	assert_int(enemy.get_node("RustMarks").count).is_equal(3)
	hero.add_item({"id": "test_rust", "stats": {"rust_marks_add": 1}})
	for i in 6:
		hero._add_rust(enemy)
	assert_int(enemy.get_node("RustMarks").count).is_equal(4)


# --- Demain-9 -------------------------------------------------------------------------------------

func test_demain_kick_that_lands_cuts_the_skill_cooldown_once_per_swing() -> void:
	var scene := await _practice("demain_9", 1.6)
	var hero = scene[0]
	hero.add_item({"id": "test_tempo", "stats": {"kick_cooldown_cut": 0.45}})
	hero._skill_cooldown_left = 3.0
	_tick_hero(hero, InputFrame.ATTACK, 4)
	var during: float = hero._skill_cooldown_left
	_tick_hero(hero, 0, 12)
	assert_int(scene[1]._events.size()).is_greater_equal(1)
	# une seule réduction pour ce coup : 0,45 s en plus du temps écoulé (16 ticks au plus)
	assert_float(hero._skill_cooldown_left).is_less(3.0 - 0.45 + 0.001)
	assert_float(hero._skill_cooldown_left).is_greater(3.0 - 0.45 - 16.0 * STEP - 0.001)
	assert_float(during).is_less_equal(3.0)


func test_demain_kick_never_cuts_the_skill_cooldown_below_its_floor() -> void:
	var scene := await _practice("demain_9", 1.6)
	var hero = scene[0]
	hero.add_item({"id": "test_tempo", "stats": {"kick_cooldown_cut": 0.9}})
	var floor_s := float(Roster.data("demain_9")["skill"]["cooldown_cut_floor"])
	hero._skill_cooldown_left = floor_s + 0.5
	_tick_hero(hero, InputFrame.ATTACK, 16)
	assert_int(scene[1]._events.size()).is_greater_equal(1)
	# sans plancher : plancher + 0,5 − 0,9 ; avec le plancher, il reste le plancher moins le temps écoulé depuis le coup
	assert_float(hero._skill_cooldown_left).is_greater(floor_s - 16.0 * STEP - 0.001)
	assert_float(hero._skill_cooldown_left).is_less(floor_s + 0.001)


func test_severe_shards_and_embers_do_not_fill_her_ultimate_gauge() -> void:
	var scene := await _practice("severe", 6.4)
	var hero = scene[0]
	assert_array(hero.hero["ultimate"]["tags"]).contains(["tesson", "flammeche"])
	assert_float(hero._ult.gain_hit("tesson")).is_equal(0.0)
	assert_float(hero._ult.gain_hit("flammeche")).is_equal(0.0)


func test_demain_kick_without_augment_leaves_the_skill_cooldown_alone() -> void:
	var scene := await _practice("demain_9", 1.6)
	var hero = scene[0]
	hero._skill_cooldown_left = 3.0
	_tick_hero(hero, InputFrame.ATTACK, 16)
	assert_float(hero._skill_cooldown_left).is_greater(3.0 - 16.0 * STEP - 0.001)


func test_fantassin_sword_is_slimmer_and_grows_an_energy_extension_with_reach() -> void:
	var scene := await _practice("fantassin", 9.0)
	var hero = scene[0]
	var sword: MeshInstance3D = hero._sword_mesh
	assert_object(sword).is_not_null()
	var size: Array = hero.hero["weapon"]["scale"]
	assert_bool(sword.scale.is_equal_approx(Vector3(size[0], size[1], size[2]))).is_true()
	assert_bool(hero._sword_extension.visible).is_false()
	hero.add_item({"id": "test_reach", "stats": {"sword_reach_mult": 0.35}})
	assert_bool(hero._sword_extension.visible).is_true()
	# la lame de lumière part du début de la pointe d'acier : on mesure ce qui dépasse la pointe
	var extension: MeshInstance3D = hero._sword_extension
	var beyond_tip: float = extension.position.y + extension.scale.y - sword.mesh.get_aabb().end.y
	var world_length: float = beyond_tip * sword.global_basis.get_scale().y
	assert_float(world_length).is_equal_approx(0.35 * hero.attack_range * float(hero.hero["weapon"]["extension_per_reach"]), 0.01)
	# même largeur que la lame à sa base (pas de marche d'épaisseur), et pas plus large que la lame
	assert_float(extension.position.y).is_less(sword.mesh.get_aabb().end.y)
	assert_float(extension.scale.x).is_less_equal(sword.mesh.get_aabb().size.x)
	# largeur mesurée sur la lame, pas la valeur de repli de _blade_section (0,1 m). Avant le 2026-11-27 : « plus de la
	# moitié de la boîte de l'épée » ; l'épée du modèle v22 a une garde en T de 18 cm pour une lame de 6,6 cm à 80 %.
	var ratio := float(hero.hero["weapon"].get("extension_width_ratio", 1.0))
	assert_bool(absf(extension.scale.x - 0.1 * ratio) > 0.001).is_true()
	assert_float(extension.scale.x).is_greater(0.02)


## Données du kit de `id` (heroes/<id>.json) : les valeurs attendues suivent les réglages au lieu d'être recopiées.
func _kit(id: String) -> Dictionary:
	return GameData.get_domain("hero_%s" % id)
