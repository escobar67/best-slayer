extends GdUnitTestSuite
## Combos avancés des quatre héros (2026-11-14), joués au hub contre le mannequin, entrées tick par tick :
## clic maintenu (Estoc chargé, Poussée des remparts, Éventail d'éclats, Élan et son écho), clic puis saut
## (Lame montante, Envol de braise, Bond du bélier), finisher « pause » (Moulinet, Talon à retardement),
## attaques sautées propres à chaque héros (Chute du rempart et sa faille, Frappe céleste devant Sévère, Piqué).

const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const HeroMoves := preload("res://src/gameplay/player/hero_moves.gd")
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


func test_charged_hits_scale_with_levels_and_damage_items_for_every_hero() -> void:
	for id in ["fantassin", "breche", "severe", "demain_9"]:
		var scene := await _practice(id, Vector3.FORWARD * (9.0 if id == "severe" else 3.0))
		var hero: Node = scene[0]
		hero._apply_level_bonus(2)
		var level_multiplier: float = hero.damage_multiplier()
		assert_float(level_multiplier).is_greater(1.0)
		hero.add_item({"id": "test:charge_damage", "stats": {"damage_mult": 0.5}})
		var multiplier: float = hero.damage_multiplier()
		assert_float(multiplier).is_greater(level_multiplier)
		_packets.clear()
		await _full_charge(hero)
		_tick(hero, 0, 75)
		var tag: String = {"fantassin": "estoc_charge", "breche": "poussee", "severe": "eventail_explosion", "demain_9": "elan"}[id]
		var charged := _packets.filter(func(p: RefCounted) -> bool: return p.tag == tag)
		assert_bool(charged.is_empty()).is_false()
		for packet: RefCounted in charged:
			assert_float(packet.damage_stat).is_equal_approx(multiplier, 0.001)
		for child in _root.get_children():
			child.queue_free()
		await get_tree().process_frame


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


## Retour de Juan David du 2026-11-24 : « je ne vois pas l'intérêt de ce coup ». Le Moulinet frappe plus fort que le
## finisher, plus loin que la lame, et pose plus de Rouille.
func test_fantassin_moulinet_hits_harder_and_farther_than_the_finisher() -> void:
	# Arrange : mannequin derrière le héros, hors de portée de la lame mais dans celle du tour complet
	var hero_data: Dictionary = (load("res://src/core/game_data.gd") as GDScript).call("get_domain", "hero_fantassin")
	var pause: Dictionary = hero_data["combos"]["pause_finisher"]
	var reach := float(hero_data["attack"]["range"])
	var finisher := float((hero_data["attack"]["combo_damage"] as Array)[2])
	var scene := await _practice("fantassin", Vector3.BACK * (reach + 0.4))
	var hero: Node = scene[0]
	assert_float(reach * float(pause["radius_mult"])).is_greater(reach + 0.4)
	# Act
	_tick(hero, A, 16)
	_tick(hero, A, 15)
	_tick(hero, 0, int(pause["pause_max"]) - 10)
	_tick(hero, A, 40)
	# Assert
	var spins := _packets.filter(func(p: RefCounted) -> bool: return p.tag == "moulinet")
	assert_int(spins.size()).is_equal(1)
	assert_float(float(pause["damage_mult"])).is_greater(1.0)
	assert_float(float(spins[0].base)).is_equal_approx(finisher * float(pause["damage_mult"]), 0.01)
	assert_int(int(pause["rust_marks"])).is_greater(1)


func test_fantassin_regular_rhythm_keeps_the_forward_finisher() -> void:
	var scene := await _practice("fantassin", Vector3.FORWARD * 2.0)
	var hero: Node = scene[0]
	_tick(hero, A, 16)
	_tick(hero, A, 15)
	_tick(hero, A, 45)
	assert_array(_tags()).contains(["finisher"])
	assert_array(_tags()).not_contains(["moulinet"])


func test_fantassin_jump_in_the_combo_window_is_a_rising_slash() -> void:
	var scene := await _practice("fantassin", Vector3.FORWARD * 2.0)
	var hero: Node = scene[0]
	_tick(hero, A, 15)
	_tick(hero, InputFrame.JUMP, 1)
	assert_array(_tags()).contains(["lame_montante"])
	assert_float(hero.velocity.y).is_greater(float(hero.jump_velocity))


## Audit des héros 2026-12-05 : sauter pendant la récupération d'un coup ne l'efface plus par une Lame montante.
func test_fantassin_jump_during_a_hit_recovery_is_a_plain_jump() -> void:
	var scene := await _practice("fantassin", Vector3.FORWARD * 2.0)
	var hero: Node = scene[0]
	_tick(hero, A, 6)
	_tick(hero, InputFrame.JUMP, 1)
	assert_array(_tags()).not_contains(["lame_montante"])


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


## Audit du 2026-12-04, point 22 : l'orbe d'un Tireur (étiquette `projectile`, équipe ennemie, sans source) venue de
## face est parée par le Mur d'acier ; dans le dos, elle ne l'est pas.
func test_breche_steel_wall_blocks_an_enemy_shot_from_the_front() -> void:
	var scene := await _practice("breche", Vector3.FORWARD * 3.5)
	var hero: Node = scene[0]
	var c := _charge_cfg(hero)
	_tick(hero, A, 1, A)
	_tick(hero, 0, int(c["hold_ticks"]) + int(c["full_ticks"]) + 2, A)
	assert_bool(hero.is_charging()).is_true()
	var front := _fake_packet(hero.global_position + Vector3.FORWARD * 3.0, null)
	front.tag = "projectile"
	front.team = "enemy"
	var back := _fake_packet(hero.global_position + Vector3.BACK * 3.0, null)
	back.tag = "projectile"
	back.team = "enemy"
	assert_float(hero._front_block(front)).is_equal_approx(1.0 - float(c["front_block"]), 0.001)
	assert_float(hero._front_block(back)).is_equal(1.0)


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


func test_severe_charge_fires_owned_projectiles_and_explodes_at_range() -> void:
	var scene := await _practice("severe", Vector3.FORWARD * 6.0)
	var hero: Node = scene[0]
	var c := _charge_cfg(hero)
	var kit: RefCounted = hero._roster_kit
	_tick(hero, A, 1, A)
	_tick(hero, 0, int(c["hold_ticks"]) + int(c["min_ticks"]) + 1, A)
	var before: int = kit.bolts.count()
	_tick(hero, 0, 1)
	assert_int(kit.bolts.count() - before).is_equal(int(c["base_projectiles"]))
	_tick(hero, 0, 60)
	(scene[1] as Node3D).global_position = (hero as Node3D).global_position + Vector3.FORWARD * 9.0
	await get_tree().physics_frame
	hero.stat_block.add_modifier(&"crescent_count_add", "flat", 3.0, "test:charge")
	await _full_charge(hero)
	# Audit des héros 2026-12-05 : un éclat de plus par paire de croissants bonus, au plus `max_projectiles`
	assert_int(kit.bolts.count()).is_greater_equal(HeroMoves.fan_count(c, 3))
	_tick(hero, 0, 30)
	assert_array(_tags()).contains(["eventail"])
	assert_array(_tags()).contains(["eventail_explosion"])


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


# --- Estoc plongeant du Fantassin (2026-11-24) ----------------------------------------------------------------------

func test_fantassin_plunge_hangs_before_it_dives() -> void:
	var scene := await _practice("fantassin", Vector3.FORWARD * 9.0)
	var hero: Node = scene[0]
	var windup := int(hero.hero["plunge"]["windup_ticks"])
	_tick(hero, InputFrame.JUMP, 10)
	_tick(hero, A, 1)
	assert_bool(hero.get("_plunging")).is_true()
	# Pendant la suspension il ne tombe pas ; ensuite il tombe à la vitesse de plongée
	var y0: float = hero.global_position.y
	_tick(hero, 0, windup - 1)
	assert_float(hero.global_position.y).is_greater_equal(y0)
	_tick(hero, 0, 3)
	assert_float(hero.velocity.y).is_equal_approx(-float(hero.hero["plunge"]["fall_speed"]), 0.01)


func test_fantassin_plunge_stabs_under_the_tip_and_shocks_the_rest_once() -> void:
	# Arrange : mannequin juste devant, là où la lame se plante
	var scene := await _practice("fantassin", Vector3.FORWARD * 0.9)
	var hero: Node = scene[0]
	var plunge: Dictionary = hero.hero["plunge"]
	# Act
	_tick(hero, InputFrame.JUMP, 10)
	_tick(hero, A, 1)
	for i in 60:
		_tick(hero)
		if hero.is_on_floor() and not bool(hero.get("_plunging")):
			break
	# Assert : un seul coup, celui de l'estoc (direct, plus fort que l'onde)
	var hits := _packets.filter(func(p: RefCounted) -> bool: return p.tag == "plunge")
	assert_int(hits.size()).is_equal(1)
	assert_float(float(hits[0].base)).is_equal(float(plunge["stab_damage"]))
	assert_bool(bool(hits[0].area)).is_false()
	assert_float(float(plunge["stab_damage"])).is_greater(float(plunge["damage"]))


func test_fantassin_plunge_shockwave_keeps_its_damage_away_from_the_tip() -> void:
	var scene := await _practice("fantassin", Vector3.RIGHT * 2.0)
	var hero: Node = scene[0]
	var plunge: Dictionary = hero.hero["plunge"]
	_tick(hero, InputFrame.JUMP, 10)
	_tick(hero, A, 1)
	for i in 60:
		_tick(hero)
		if hero.is_on_floor() and not bool(hero.get("_plunging")):
			break
	var hits := _packets.filter(func(p: RefCounted) -> bool: return p.tag == "plunge")
	assert_int(hits.size()).is_equal(1)
	assert_float(float(hits[0].base)).is_equal(float(plunge["damage"]))
	assert_bool(bool(hits[0].area)).is_true()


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
