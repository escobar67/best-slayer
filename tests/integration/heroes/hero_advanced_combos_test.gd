extends GdUnitTestSuite
## Combos avancés des quatre héros (2026-11-14), joués au hub contre le mannequin, entrées tick par tick :
## clic maintenu (Estoc chargé, Poussée des remparts, Éventail d'éclats, Élan et son écho), clic puis saut
## (Lame montante, Envol de braise, Bond du bélier), finisher « pause » (Moulinet, Talon à retardement),
## attaques sautées propres à chaque héros (Chute du rempart et sa faille, Frappe céleste devant Sévère, Piqué).

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const A := InputFrame.ATTACK

var _root: Node3D
var _previous_hero: String
var _packets: Array[RefCounted] = []


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	_root = Node3D.new()
	add_child(_root)
	_packets.clear()


func after_test() -> void:
	MatchSettings.hero = _previous_hero
	_root.queue_free()
	await get_tree().process_frame


## Hub avec le héros `id` et le mannequin à `offset` du héros (repère du monde, −Z = devant la caméra).
func _practice(id: String, offset: Vector3) -> Array:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero(id)
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	var dummy := get_tree().get_first_node_in_group("training_dummy") as Node3D
	dummy.global_position = hero.global_position + offset
	dummy.struck.connect(func(packet: RefCounted) -> void: _packets.append(packet))
	await get_tree().physics_frame
	await get_tree().physics_frame
	assert_str(hero.get("hero_id")).is_equal(id)
	_tick(hero, 0, 24)
	return [hero, dummy]


## `count` ticks ; `buttons` est appuyé au premier tick seulement, `held` est tenu à chaque tick.
func _tick(hero: Node, buttons := 0, count := 1, held := 0) -> void:
	for i in count:
		hero.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, buttons if i == 0 else 0, held))
		hero._physics_process(1.0 / 60.0)


func _tags() -> Array:
	return _packets.map(func(p: RefCounted) -> String: return str(p.tag))


func _charge_cfg(hero: Node) -> Dictionary:
	return hero.hero["combos"]["charge"]


## Maintient le clic jusqu'à la pleine charge, puis le relâche.
func _full_charge(hero: Node) -> void:
	var c := _charge_cfg(hero)
	_tick(hero, A, 1, A)
	_tick(hero, 0, int(c["hold_ticks"]) + int(c["full_ticks"]) + 2, A)
	assert_bool(hero.is_charging()).is_true()
	_tick(hero, 0, 1)


# --- Fantassin ------------------------------------------------------------------------------------------------------

func test_fantassin_held_click_charges_a_thrust_that_reaches_beyond_the_sword() -> void:
	var scene := await _practice("fantassin", Vector3.FORWARD * 4.5)
	var hero: Node = scene[0]
	await _full_charge(hero)
	_tick(hero, 0, 30)
	assert_array(_tags()).contains(["estoc_charge"])
	assert_array(_tags()).not_contains(["combo"])   # le premier coup (2,8 m) n'atteint pas le mannequin
	var thrust: RefCounted = _packets.filter(func(p: RefCounted) -> bool: return p.tag == "estoc_charge")[0]
	assert_float(thrust.knockback).is_equal_approx(float(_charge_cfg(hero)["knockback"][1]), 0.01)


func test_quick_click_never_charges_and_early_release_does_nothing() -> void:
	var scene := await _practice("fantassin", Vector3.FORWARD * 4.5)
	var hero: Node = scene[0]
	var c := _charge_cfg(hero)
	_tick(hero, A, 1, A)
	_tick(hero, 0, int(c["hold_ticks"]) - 4, A)
	_tick(hero, 0, 20)
	assert_bool(hero.is_charging()).is_false()
	# charge commencée mais relâchée avant son seuil : aucun coup
	_tick(hero, A, 1, A)
	_tick(hero, 0, int(c["hold_ticks"]) + int(c["min_ticks"]) - 6, A)
	assert_bool(hero.is_charging()).is_true()
	_tick(hero, 0, 30)
	assert_bool(hero.is_charging()).is_false()
	assert_array(_tags()).not_contains(["estoc_charge"])


func test_fantassin_pause_before_the_third_click_spins_and_hits_behind() -> void:
	var scene := await _practice("fantassin", Vector3.BACK * 2.0)
	var hero: Node = scene[0]
	var pause: Dictionary = hero.hero["combos"]["pause_finisher"]
	_tick(hero, A, 16)
	_tick(hero, A, 15)
	_tick(hero, 0, int(pause["pause_max"]) - 10)   # la fenêtre de combo normale s'est refermée
	_tick(hero, A, 40)
	assert_array(_tags()).contains(["moulinet"])


func test_fantassin_regular_rhythm_keeps_the_forward_finisher() -> void:
	var scene := await _practice("fantassin", Vector3.FORWARD * 2.0)
	var hero: Node = scene[0]
	_tick(hero, A, 16)
	_tick(hero, A, 15)
	_tick(hero, A, 45)
	assert_array(_tags()).contains(["finisher"])
	assert_array(_tags()).not_contains(["moulinet"])


func test_fantassin_jump_during_the_combo_is_a_rising_slash() -> void:
	var scene := await _practice("fantassin", Vector3.FORWARD * 2.0)
	var hero: Node = scene[0]
	_tick(hero, A, 6)
	_tick(hero, InputFrame.JUMP, 1)
	assert_array(_tags()).contains(["lame_montante"])
	assert_float(hero.velocity.y).is_greater(float(hero.jump_velocity))


# --- Brèche ---------------------------------------------------------------------------------------------------------

func test_breche_plunge_sends_a_fault_line_beyond_its_impact_circle() -> void:
	var scene := await _practice("breche", Vector3.FORWARD * 7.0)
	var hero: Node = scene[0]
	_tick(hero, InputFrame.JUMP, 6)
	_tick(hero, A, 1)
	_tick(hero, 0, 40)
	assert_array(_tags()).is_equal(["faille_ligne"])


func test_breche_steel_wall_blocks_from_the_front_then_pushes_far() -> void:
	var scene := await _practice("breche", Vector3.FORWARD * 3.5)
	var hero: Node = scene[0]
	var c := _charge_cfg(hero)
	_tick(hero, A, 1, A)
	_tick(hero, 0, int(c["hold_ticks"]) + int(c["full_ticks"]) + 2, A)
	assert_bool(hero.is_charging()).is_true()
	var dummy: Node = scene[1]
	assert_float(hero._front_block(_fake_packet(hero.global_position + Vector3.FORWARD * 3.0, dummy))).is_equal_approx(
		1.0 - float(c["front_block"]), 0.001)
	assert_float(hero._front_block(_fake_packet(hero.global_position + Vector3.BACK * 3.0, dummy))).is_equal(1.0)
	# dégâts sur la durée et pièges du décor (sans source) ne sont pas parés
	var soft := _fake_packet(hero.global_position + Vector3.FORWARD * 3.0, dummy)
	soft.soft = true
	assert_float(hero._front_block(soft)).is_equal(1.0)
	assert_float(hero._front_block(_fake_packet(hero.global_position + Vector3.FORWARD * 3.0, null))).is_equal(1.0)
	_packets.clear()
	_tick(hero, 0, 1)
	assert_array(_tags()).contains(["poussee"])
	var push: RefCounted = _packets.filter(func(p: RefCounted) -> bool: return p.tag == "poussee")[0]
	assert_float(push.knockback).is_equal_approx(float(c["knockback"][1]), 0.01)


func _fake_packet(origin: Vector3, source: Node) -> RefCounted:
	var packet: RefCounted = (load("res://src/gameplay/combat/damage_packet.gd") as GDScript).new()
	packet.origin = origin
	packet.source = source
	return packet


func test_breche_jump_during_the_combo_leaps_forward() -> void:
	var scene := await _practice("breche", Vector3.FORWARD * 9.0)
	var hero: Node = scene[0]
	_tick(hero, A, 6)
	_tick(hero, InputFrame.JUMP, 1)
	var forward := Vector3.FORWARD.rotated(Vector3.UP, hero.pivot.rotation.y)
	assert_float(Vector3(hero.velocity.x, 0.0, hero.velocity.z).dot(forward)).is_greater(8.0)


# --- Sévère ---------------------------------------------------------------------------------------------------------

func test_severe_air_strike_lands_ahead_of_her() -> void:
	var scene := await _practice("severe", Vector3.FORWARD * 3.2)
	var hero: Node = scene[0]
	var start: Vector3 = hero.global_position
	_tick(hero, InputFrame.JUMP, 14)
	_tick(hero, A, 30)
	var strikes := _packets.filter(func(p: RefCounted) -> bool: return p.tag == "plunge")
	assert_int(strikes.size()).is_equal(1)
	var origin: Vector3 = strikes[0].origin
	var ahead := Vector2(origin.x - start.x, origin.z - start.z).length()
	assert_float(ahead).is_equal_approx(float(hero.hero["levitation"]["air_cast"]["forward_offset"]), 0.35)


func test_severe_held_click_fans_more_shards_with_a_longer_charge() -> void:
	var scene := await _practice("severe", Vector3.FORWARD * 6.0)
	var hero: Node = scene[0]
	var c := _charge_cfg(hero)
	var kit: RefCounted = hero._roster_kit
	_tick(hero, A, 1, A)
	_tick(hero, 0, int(c["hold_ticks"]) + int(c["min_ticks"]) + 1, A)
	var before: int = kit.bolts.count()
	_tick(hero, 0, 1)
	assert_int(kit.bolts.count() - before).is_equal(int(c["count"][0]))
	_tick(hero, 0, 60)
	await _full_charge(hero)
	assert_int(kit.bolts.count()).is_greater_equal(int(c["count"][1]))
	_tick(hero, 0, 30)
	assert_array(_tags()).contains(["eventail"])


func test_severe_rising_during_the_combo_leaves_an_ember_crown() -> void:
	var scene := await _practice("severe", Vector3.FORWARD * 1.6)
	var hero: Node = scene[0]
	_tick(hero, A, 4)
	_tick(hero, InputFrame.JUMP, 1)
	assert_array(_tags()).contains(["envol_braise"])


# --- Demain-9 -------------------------------------------------------------------------------------------------------

func test_demain_dive_kick_bounces_on_a_hit_and_can_dive_again() -> void:
	var scene := await _practice("demain_9", Vector3.FORWARD * 3.0)
	var hero: Node = scene[0]
	var moves: RefCounted = hero._moves
	_tick(hero, InputFrame.JUMP, 10)
	_tick(hero, A, 1)
	assert_bool(moves.diving).is_true()
	for i in 30:
		if not _packets.is_empty():
			break
		_tick(hero)
	assert_array(_tags()).contains(["pique"])
	assert_bool(moves.diving).is_false()
	assert_int(moves.dive_bounces).is_equal(1)
	assert_float(hero.velocity.y).is_greater(0.0)
	assert_bool(moves.can_dive()).is_true()


func test_demain_full_charge_knee_is_replayed_by_its_echo() -> void:
	var scene := await _practice("demain_9", Vector3.FORWARD * 3.0)
	var hero: Node = scene[0]
	await _full_charge(hero)
	_tick(hero, 0, 60)
	assert_array(_tags()).contains(["elan", "elan_echo"])


func test_demain_pause_before_the_heel_adds_a_delayed_echo() -> void:
	var scene := await _practice("demain_9", Vector3.FORWARD * 1.8)
	var hero: Node = scene[0]
	var pause: Dictionary = hero.hero["combos"]["pause_finisher"]
	var phases: Array = hero.hero["attack"]["phases"]
	var swing := int(phases[0]) + int(phases[1]) + int(phases[2]) + 1
	_tick(hero, A, swing)
	_tick(hero, A, swing)
	_tick(hero, 0, int(pause["pause_max"]) - 8)
	_tick(hero, A, 70)
	assert_array(_tags()).contains(["talon_echo"])


# --- Régressions relevées à la relecture du 2026-11-14 --------------------------------------------------------------

func test_plunge_follow_up_stays_the_plunge_finisher_not_a_spin() -> void:
	var scene := await _practice("fantassin", Vector3.FORWARD * 1.6)
	var hero: Node = scene[0]
	_tick(hero, A, 6)
	_tick(hero, InputFrame.JUMP, 8)      # Lame montante
	_tick(hero, A, 1)                    # Plongée
	for i in 40:
		_tick(hero)
		if hero.is_on_floor() and int(hero.get("_plunge_recover")) == 0:
			break
	_tick(hero, 0, 4)   # dans la fenêtre ouverte par la plongée (et plus de 12 ticks après le dernier coup au sol)
	_tick(hero, A, 45)
	assert_array(_tags()).contains(["finisher"])
	assert_array(_tags()).not_contains(["moulinet"])


func test_holding_the_third_click_lets_the_finisher_land_first() -> void:
	var scene := await _practice("fantassin", Vector3.FORWARD * 2.0)
	var hero: Node = scene[0]
	_tick(hero, A, 16)
	_tick(hero, A, 15)
	_tick(hero, A, 1, A)
	_tick(hero, 0, 40, A)
	assert_array(_tags()).contains(["finisher"])


func test_breche_back_jump_after_a_hit_does_not_leap_forward() -> void:
	var scene := await _practice("breche", Vector3.FORWARD * 9.0)
	var hero: Node = scene[0]
	_tick(hero, A, 20)
	hero.submit_frame(InputFrame.make(0, Vector2(0.0, 1.0), 0.0, InputFrame.JUMP))
	hero._physics_process(1.0 / 60.0)
	var forward := Vector3.FORWARD.rotated(Vector3.UP, hero.pivot.rotation.y)
	assert_float(Vector3(hero.velocity.x, 0.0, hero.velocity.z).dot(forward)).is_less_equal(0.5)


func test_breche_click_jump_click_lands_the_rempart_fall() -> void:
	var scene := await _practice("breche", Vector3.FORWARD * 3.0)
	var hero: Node = scene[0]
	_tick(hero, A, 6)
	_tick(hero, InputFrame.JUMP, 5)
	_tick(hero, A, 1)
	var plunged := false
	for i in 40:
		plunged = plunged or bool(hero.get("_plunging"))
		_tick(hero)
	assert_bool(plunged).is_true()
	assert_array(_tags()).contains(["plunge"])


func test_rempart_fall_never_hits_the_same_enemy_twice() -> void:
	var scene := await _practice("breche", Vector3.FORWARD * 4.5)
	var hero: Node = scene[0]
	_tick(hero, InputFrame.JUMP, 6)
	_tick(hero, A, 1)
	_tick(hero, 0, 40)
	assert_int(_packets.size()).is_equal(1)
