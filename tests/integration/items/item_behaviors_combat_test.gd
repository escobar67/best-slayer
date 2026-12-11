extends GdUnitTestSuite
## Légendaires de comportement branchés sur le combat (audit AAA 2026-12-09, constat 8 ; GDD Objets & raretés R16).

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Faucheur := preload("res://src/gameplay/enemies/enemy.tscn")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")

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


func _hero(id := "fantassin") -> Node3D:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero(id)
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	var dummy := get_tree().get_first_node_in_group("training_dummy") as Node3D
	dummy.global_position = hero.global_position + Vector3.FORWARD * 40.0
	await get_tree().physics_frame
	return hero


func _enemy(hero: Node3D, offset: Vector3, hp := 1000.0) -> CharacterBody3D:
	var enemy := Faucheur.instantiate() as CharacterBody3D
	_root.add_child(enemy)
	enemy.set_physics_process(false)
	enemy.global_position = hero.global_position + offset
	enemy.set("max_health", hp)
	enemy.set("health", hp)
	return enemy


func _card(id: String) -> Dictionary:
	for item: Dictionary in ItemDB.data()["items"]:
		if item["id"] == id:
			return item
	return {}


func test_carnage_victim_explodes_on_its_neighbours_only_once() -> void:
	var hero := await _hero()
	var victim := _enemy(hero, Vector3(6.0, 0.0, 0.0), 1.0)
	var near := _enemy(hero, Vector3(7.5, 0.0, 0.0))
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("puissance_legendaire"))
	hero.on_enemy_killed(victim)
	assert_float(float(near.get("health"))).is_less(1000.0)


func test_blade_wave_cuts_in_a_line_after_enough_hits() -> void:
	var hero := await _hero()
	hero.set("_attack_dir", Vector3.FORWARD)
	var far := _enemy(hero, Vector3.FORWARD * 7.0)
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("cadence_legendaire"))
	var needed := int(ItemDB.special_param("blade_wave", "hits_needed", 6.0))
	hero._item_fx.on_hits(needed - 1, hero.global_position)
	assert_float(float(far.get("health"))).is_equal(1000.0)
	hero._item_fx.on_hits(1, hero.global_position)
	assert_float(float(far.get("health"))).is_less(1000.0)


func test_catalyst_charges_after_skill_and_bursts_on_hit() -> void:
	var hero := await _hero()
	var foe := _enemy(hero, Vector3(0.0, 0.0, 8.0))
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("canalisation_legendaire"))
	hero._item_fx.on_hits(1, foe.global_position)
	assert_float(float(foe.get("health"))).is_equal(1000.0)   # pas de charge sans compétence
	hero.skill_used.emit()
	assert_int(int(hero._item_fx.empower_charges)).is_equal(int(ItemDB.special_param("skill_empower", "charges", 3.0)))
	hero._item_fx.on_hits(1, foe.global_position)
	assert_float(float(foe.get("health"))).is_less(1000.0)
	assert_int(int(hero._item_fx.empower_charges)).is_equal(int(ItemDB.special_param("skill_empower", "charges", 3.0)) - 1)


func test_thorns_hurts_and_stuns_a_melee_attacker_not_a_distant_one() -> void:
	var hero := await _hero()
	var close := _enemy(hero, Vector3(1.5, 0.0, 0.0))
	var distant := _enemy(hero, Vector3(-12.0, 0.0, 0.0))
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("armure_legendaire"))
	for attacker: Node3D in [close, distant]:
		var packet := DamagePacket.make(20.0, attacker.global_position, 0.0)
		packet.source = attacker
		packet.team = "enemy"
		hero._item_fx.on_damage_taken(10.0, packet, hero.health)
	assert_float(float(close.get("health"))).is_less(1000.0)
	assert_bool(close.get("ai_phase") == close.Phase.STUNNED).is_true()
	assert_float(float(distant.get("health"))).is_equal(1000.0)


func test_titan_heart_heals_once_when_crossing_the_threshold() -> void:
	var hero := await _hero()
	hero.add_item(_card("vitalite_legendaire"))
	var max_hp: float = hero.max_health
	var before := max_hp * 0.4
	hero.health = max_hp * 0.3
	var packet := DamagePacket.make(1.0, hero.global_position, 0.0)
	hero._item_fx.on_damage_taken(1.0, packet, before)
	var healed := max_hp * (0.3 + ItemDB.special_param("blood_nova", "heal_ratio", 0.25))
	assert_float(hero.health).is_equal_approx(healed, 0.01)
	# Recharge : un second passage sous le seuil tout de suite ne soigne pas
	hero.health = max_hp * 0.3
	hero._item_fx.on_damage_taken(1.0, packet, before)
	assert_float(hero.health).is_equal_approx(max_hp * 0.3, 0.01)


func test_lightning_step_strikes_and_stuns_enemies_on_the_dash_path() -> void:
	var hero := await _hero()
	var crossed := _enemy(hero, Vector3(0.0, 0.0, -3.0))
	var aside := _enemy(hero, Vector3(6.0, 0.0, -3.0))
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("recharge_legendaire"))
	hero._item_fx.on_dash_end(hero.global_position, hero.global_position + Vector3(0.0, 0.0, -6.0))
	assert_float(float(crossed.get("health"))).is_less(1000.0)
	assert_bool(crossed.get("ai_phase") == crossed.Phase.STUNNED).is_true()
	assert_float(float(aside.get("health"))).is_equal(1000.0)


# --- Lot 2 : épiques de famille (constat 8) ------------------------------------------------------------------------

func test_executioner_shards_hit_the_nearest_neighbours_only() -> void:
	var hero := await _hero()
	var victim := _enemy(hero, Vector3(6.0, 0.0, 0.0), 1.0)
	var near_a := _enemy(hero, Vector3(7.5, 0.0, 0.0))
	var near_b := _enemy(hero, Vector3(6.0, 0.0, 2.0))
	var third := _enemy(hero, Vector3(6.0, 0.0, -4.0))
	var far := _enemy(hero, Vector3(20.0, 0.0, 0.0))
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("puissance_epique"))
	hero.on_enemy_killed(victim)
	assert_float(float(near_a.get("health"))).is_less(1000.0)
	assert_float(float(near_b.get("health"))).is_less(1000.0)
	assert_float(float(third.get("health"))).is_equal(1000.0)   # 2 éclats seulement
	assert_float(float(far.get("health"))).is_equal(1000.0)


func test_dance_of_blades_whirls_after_enough_hits() -> void:
	var hero := await _hero()
	var close := _enemy(hero, Vector3(2.0, 0.0, 0.0))
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("cadence_epique"))
	var needed := int(ItemDB.special_param("whirl_cleave", "hits_needed", 10.0))
	hero._item_fx.on_hits(needed - 1, close.global_position)
	assert_float(float(close.get("health"))).is_equal(1000.0)
	hero._item_fx.on_hits(1, close.global_position)
	assert_float(float(close.get("health"))).is_less(1000.0)


func test_blood_of_the_pack_heals_every_few_kills() -> void:
	var hero := await _hero()
	hero.add_item(_card("vitalite_epique"))
	var max_hp: float = hero.max_health
	hero.health = max_hp * 0.5
	var needed := int(ItemDB.special_param("kill_pulse", "kills_needed", 5.0))
	for i in needed - 1:
		hero._item_fx.on_kill(null)
	assert_float(hero.health).is_equal_approx(max_hp * 0.5, 0.01)
	hero._item_fx.on_kill(null)
	assert_float(hero.health).is_equal_approx(max_hp * (0.5 + ItemDB.special_param("kill_pulse", "heal_ratio", 0.06)), 0.01)


func test_reactive_plates_push_back_every_few_blows() -> void:
	var hero := await _hero()
	var close := _enemy(hero, Vector3(2.0, 0.0, 0.0))
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("armure_epique"))
	var packet := DamagePacket.make(5.0, close.global_position, 0.0)
	packet.source = close
	packet.team = "enemy"
	var needed := int(ItemDB.special_param("guard_shock", "blows_needed", 3.0))
	for i in needed - 1:
		hero._item_fx.on_damage_taken(5.0, packet, hero.health)
	assert_float(float(close.get("health"))).is_equal(1000.0)
	hero._item_fx.on_damage_taken(5.0, packet, hero.health)
	assert_float(float(close.get("health"))).is_less(1000.0)


func test_resonance_releases_a_wave_with_the_skill() -> void:
	var hero := await _hero()
	var close := _enemy(hero, Vector3(2.0, 0.0, 0.0))
	var far := _enemy(hero, Vector3(10.0, 0.0, 0.0))
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("canalisation_epique"))
	hero.skill_used.emit()
	assert_float(float(close.get("health"))).is_less(1000.0)
	assert_float(float(far.get("health"))).is_equal(1000.0)


func test_crashing_arrival_strikes_and_stuns_at_the_dash_end() -> void:
	var hero := await _hero()
	var landing := _enemy(hero, Vector3(0.0, 0.0, -7.0))
	var start := _enemy(hero, Vector3(1.5, 0.0, 0.0))
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("recharge_epique"))
	hero._item_fx.on_dash_end(hero.global_position, hero.global_position + Vector3(0.0, 0.0, -6.0))
	assert_float(float(landing.get("health"))).is_less(1000.0)
	assert_bool(landing.get("ai_phase") == landing.Phase.STUNNED).is_true()
	assert_float(float(start.get("health"))).is_equal(1000.0)


# --- Lot 3 : super rares de famille ---------------------------------------------------------------------------------

func _blow(source: Node3D, amount := 5.0) -> RefCounted:
	var packet := DamagePacket.make(amount, source.global_position, 0.0)
	packet.source = source
	packet.team = "enemy"
	return packet


func test_executioner_momentum_strikes_an_area_on_the_first_hit_after_a_dash_only() -> void:
	# Arrange
	var hero := await _hero()
	var target := _enemy(hero, Vector3(6.0, 0.0, 0.0))
	var near := _enemy(hero, Vector3(7.2, 0.0, 0.0))
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("puissance_super_rare"))
	# Act / Assert : sans dash, rien ; après le dash, la première touche frappe en zone, la suivante non
	hero._item_fx.on_hits(1, target.global_position)
	assert_float(float(near.get("health"))).is_equal(1000.0)
	hero._item_fx.on_dash_end(hero.global_position, hero.global_position)
	hero._item_fx.on_hits(1, target.global_position)
	var after_strike := float(near.get("health"))
	assert_float(after_strike).is_less(1000.0)
	hero._item_fx.on_hits(1, target.global_position)
	assert_float(float(near.get("health"))).is_equal(after_strike)


func test_fan_of_blades_cuts_ahead_with_the_skill_not_behind() -> void:
	var hero := await _hero()
	hero.set("_attack_dir", Vector3.FORWARD)
	var ahead := _enemy(hero, Vector3.FORWARD * 4.0)
	var behind := _enemy(hero, Vector3.BACK * 4.0)
	await get_tree().physics_frame
	await get_tree().physics_frame
	hero.add_item(_card("cadence_super_rare"))
	hero.skill_used.emit()
	assert_float(float(ahead.get("health"))).is_less(1000.0)
	assert_float(float(behind.get("health"))).is_equal(1000.0)


func test_battle_sap_heals_after_enough_hits() -> void:
	var hero := await _hero()
	hero.add_item(_card("vitalite_super_rare"))
	var max_hp: float = hero.max_health
	hero.health = max_hp * 0.5
	var needed := int(ItemDB.special_param("hit_mend", "hits_needed", 15.0))
	hero._item_fx.on_hits(needed - 1, hero.global_position)
	assert_float(hero.health).is_equal_approx(max_hp * 0.5, 0.01)
	hero._item_fx.on_hits(1, hero.global_position)
	assert_float(hero.health).is_equal_approx(max_hp * (0.5 + ItemDB.special_param("hit_mend", "heal_ratio", 0.03)), 0.01)


func test_aegis_shield_from_the_skill_absorbs_a_blow_before_health() -> void:
	var hero := await _hero()
	var foe := _enemy(hero, Vector3(2.0, 0.0, 0.0))
	await get_tree().physics_frame
	hero.add_item(_card("armure_super_rare"))
	var shield := ItemDB.special_param("skill_ward", "shield", 20.0)
	# Sans compétence : pas de bouclier
	assert_float(hero._item_fx.absorb(10.0)).is_equal(10.0)
	hero.skill_used.emit()
	var before: float = hero.health
	hero.on_damage(int(shield - 5.0), _blow(foe, shield - 5.0))
	assert_float(hero.health).is_equal(before)
	# Le reste du bouclier (5) ne couvre qu'une part du coup suivant
	assert_float(hero._item_fx.absorb(12.0)).is_equal(7.0)


func test_countercurrent_cuts_the_skill_cooldown_once_per_window() -> void:
	var hero := await _hero()
	var foe := _enemy(hero, Vector3(2.0, 0.0, 0.0))
	await get_tree().physics_frame
	hero.add_item(_card("canalisation_super_rare"))
	hero.set("_skill_cooldown_left", 5.0)
	var cut := ItemDB.special_param("hurt_recharge", "cut", 1.0)
	hero._item_fx.on_damage_taken(5.0, _blow(foe), hero.health)
	assert_float(float(hero.get("_skill_cooldown_left"))).is_equal_approx(5.0 - cut, 0.001)
	hero._item_fx.on_damage_taken(5.0, _blow(foe), hero.health)   # même fenêtre : rien
	assert_float(float(hero.get("_skill_cooldown_left"))).is_equal_approx(5.0 - cut, 0.001)


func test_rebound_recharges_the_dash_with_the_skill() -> void:
	var hero := await _hero()
	hero.add_item(_card("recharge_super_rare"))
	hero.set("_dash_cooldown_left", 2.0)
	hero.skill_used.emit()
	assert_float(float(hero.get("_dash_cooldown_left"))).is_equal(0.0)
