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
