extends GdUnitTestSuite

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Dummy := preload("res://src/levels/hub/training_dummy.gd")
const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const GameData := preload("res://src/core/game_data.gd")
const HeroRoster := preload("res://src/gameplay/player/hero_roster.gd")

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
	assert_str(hero.get("hero_id")).is_equal(id)
	var model := hero.get_node("Body/Model")
	if id in ["breche", "severe", "demain_9"]:
		var expected: Node = HeroRoster.MODELS[id].instantiate()
		assert_str(model.get_node("Rig").scene_file_path).is_equal(expected.get_node("Rig").scene_file_path)
		expected.free()
		assert_bool(not model.find_children("*", "Skeleton3D", true, false).is_empty()).is_true()
	else:
		assert_bool(model.find_child("ArmL", true, false) != null).is_true()
	return [hero, dummy]


func test_breche_blocks_and_a_thrown_rempart_spends_stored_impact() -> void:
	var scene := await _practice("breche", 2.5)
	var hero = scene[0]
	var dummy = scene[1]
	hero.hub_mode = false
	hero._use_skill()
	var kit = hero._roster_kit
	var damage := Combat.hit(hero, 40.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	assert_int(damage).is_less(40)
	assert_float(kit.stored_impact).is_greater(0.0)
	# Hors de la fenêtre de Riposte de faille (combo de l'audit des héros 2026-12-05) : un seul rempart touche
	for i in 24:
		kit.tick(1.0 / 60.0)
	hero._use_skill()
	assert_float(kit.stored_impact).is_equal(0.0)
	assert_int(dummy._last).is_equal(0)
	for i in 11:
		kit.tick(1.0 / 60.0)
	assert_int(dummy._last).is_greater(26)
	assert_int(dummy._events.size()).is_equal(1)


func test_breche_guard_stocks_the_raw_hit_and_blocks_the_combo() -> void:
	# Audit des héros 2026-12-05 : stock = coup reçu avant garde et armure × impact_conversion ; pas de combo en garde
	var scene := await _practice("breche", 2.5)
	var hero = scene[0]
	hero.hub_mode = false
	var kit = hero._roster_kit
	var sk: Dictionary = _kit("breche")["skill"]
	hero._use_skill()
	kit.tick(float(sk["parry_window_s"]) + 0.02)   # hors parade de base (elle remplirait le stock d'un coup)
	Combat.hit(hero, 40.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	assert_float(kit.stored_impact).is_equal_approx(40.0 * float(sk["impact_conversion"]), 0.01)
	hero._request_attack()
	assert_bool(hero.is_attacking).is_false()


func test_breche_guard_expiring_with_a_stock_throws_the_remparts() -> void:
	var scene := await _practice("breche", 3.0)
	var hero = scene[0]
	var dummy = scene[1]
	hero.hub_mode = false
	var kit = hero._roster_kit
	hero._use_skill()
	kit.stored_impact = 20.0
	for i in roundi(float(_kit("breche")["skill"]["guard_time"]) * 60.0) + 30:
		kit.tick(1.0 / 60.0)
	assert_float(kit.guard_left).is_equal(0.0)
	assert_float(kit.stored_impact).is_equal(0.0)
	assert_int(dummy._events.size()).is_equal(1)


func test_breche_ram_wave_restarts_the_dash_cooldown_after_its_recovery() -> void:
	var scene := await _practice("breche", 6.0)
	var hero = scene[0]
	_tick_hero(hero, InputFrame.DASH, 2)
	_tick_hero(hero, InputFrame.ATTACK)
	for i in 10:
		if hero._plunge_recover > 0:
			break
		_tick_hero(hero)
	assert_int(hero._plunge_recover).is_greater(0)
	var recover := float(_kit("breche")["dash_attack"]["recover_ticks"]) / 60.0
	assert_float(hero._dash_cooldown_left).is_greater(hero._dash_cooldown_total() + recover - 0.05)


## Os d'un ancien squelette ou de son équivalent Mixamo (modèles Tripo, préfixe `mixamorig_`).
func _bone(skeleton: Skeleton3D, bone_name: String) -> int:
	var bone := skeleton.find_bone(bone_name)
	return bone if bone >= 0 else skeleton.find_bone("mixamorig_" + bone_name)


func test_breche_guard_and_throw_animate_the_new_skeleton() -> void:
	var scene := await _practice("breche", 2.5)
	var hero = scene[0]
	var rig: Node = hero.get_node("Body/Model/Rig")
	var playback := rig.get_node("RosterMotion") as AnimationPlayer
	var skeleton := rig.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var arm := _bone(skeleton, "RightArm")
	hero._use_skill()
	assert_str(str(playback.current_animation)).is_equal("kit/guard_up")   # clip dédié du kit (audit AAA 2026-12-09, constat 9)
	hero._use_skill()
	assert_str(str(playback.current_animation)).is_equal("kit/skill_throw")
	playback.advance(0.12)
	playback.seek(0.1, true)
	var windup := skeleton.get_bone_pose_rotation(arm)
	playback.seek(playback.current_animation_length * 0.65, true)
	assert_float(windup.angle_to(skeleton.get_bone_pose_rotation(arm))).is_greater(0.1)


func test_breche_armor_and_seismic_augments_change_combat() -> void:
	var scene := await _practice("breche", 9.6)
	var hero = scene[0]
	var dummy = scene[1]
	var starting_damage: float = hero.damage_multiplier()
	hero.add_item({"id": "test_armor", "stats": {"armor": 40.0}})
	assert_float(hero.damage_multiplier()).is_equal_approx(starting_damage * 1.136, 0.001)
	hero._release_ultimate()
	_tick_hero(hero, 0, 32)
	assert_int(dummy._events.size()).is_equal(0)
	hero.add_item({"id": "test_seisme", "stats": {"seisme_radius_mult": 0.24}})
	hero._release_ultimate()
	_tick_hero(hero, 0, 32)
	assert_int(dummy._events.size()).is_equal(1)


func _tick_hero(hero: Node, buttons := 0, count := 1) -> void:
	for i in count:
		hero.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, buttons if i == 0 else 0))
		hero._physics_process(1.0 / 60.0)


func test_breche_remparts_alternate_at_range_and_finisher_hits_once() -> void:
	var scene := await _practice("breche", 4.8)
	var hero = scene[0]
	var dummy = scene[1]
	var model: Node = hero.get_node("Body/Model")
	var right := model.find_child("RempartR", true, false) as Node3D
	var left := model.find_child("RempartL", true, false) as Node3D
	_tick_hero(hero, 0, 24)
	_tick_hero(hero, InputFrame.ATTACK, 10)
	assert_bool(hero._roster_kit.rempart_in_flight(right)).is_true()
	assert_bool(hero._roster_kit.rempart_in_flight(left)).is_false()
	_tick_hero(hero, 0, 16)
	assert_int(dummy._events.size()).is_equal(1)
	_tick_hero(hero, InputFrame.ATTACK, 10)
	assert_bool(hero._roster_kit.rempart_in_flight(left)).is_true()
	_tick_hero(hero, 0, 16)
	assert_int(dummy._events.size()).is_equal(2)
	_tick_hero(hero, InputFrame.ATTACK, 17)
	assert_bool(hero._roster_kit.rempart_in_flight(left)).is_true()
	assert_bool(hero._roster_kit.rempart_in_flight(right)).is_true()
	_tick_hero(hero, 0, 24)
	assert_int(dummy._events.size()).is_equal(3)


func test_breche_ram_protects_and_attack_on_last_tick_triggers_one_burst() -> void:
	var scene := await _practice("breche", 1.25)
	var hero = scene[0]
	var dummy = scene[1]
	hero.hub_mode = false
	var tags: Array[String] = []
	dummy.struck.connect(func(packet: RefCounted) -> void: tags.append(packet.tag))
	_tick_hero(hero, 0, 24)
	var start: Vector3 = hero.global_position
	_tick_hero(hero, InputFrame.DASH, 5)
	assert_bool(hero.is_dashing).is_true()
	assert_bool(hero.is_invulnerable()).is_true()
	assert_array(tags).is_equal(["breche_belier"])
	_tick_hero(hero, InputFrame.ATTACK)
	assert_bool(hero.is_dashing).is_false()
	assert_bool(hero.is_invulnerable()).is_false()
	assert_float(hero.global_position.distance_to(start)).is_less(2.1)
	assert_bool(hero._can_jump()).is_false()
	_tick_hero(hero, InputFrame.ATTACK, 14)
	assert_array(tags).is_equal(["breche_belier", "dash_attack"])
	assert_bool(hero._can_jump()).is_true()


func test_breche_plunge_and_ultimate_deliver_strong_knockback() -> void:
	var scene := await _practice("breche", 3.9)
	var hero = scene[0]
	var dummy = scene[1]
	var impacts: Array[RefCounted] = []
	dummy.struck.connect(func(packet: RefCounted) -> void: impacts.append(packet))
	_tick_hero(hero, 0, 24)
	_tick_hero(hero, InputFrame.JUMP, 6)
	_tick_hero(hero, InputFrame.ATTACK, 3)
	for i in 30:
		if not impacts.is_empty():
			break
		_tick_hero(hero)
	assert_int(impacts.size()).is_equal(1)
	if impacts.is_empty():
		return
	assert_str(impacts[0].tag).is_equal("plunge")
	assert_float(impacts[0].knockback).is_greater_equal(25.0)
	assert_bool(hero._can_jump()).is_false()
	_tick_hero(hero, 0, 11)
	_tick_hero(hero, InputFrame.ULTIMATE, 30)
	assert_int(impacts.size()).is_equal(1)
	_tick_hero(hero, 0, 34)
	assert_int(impacts.size()).is_equal(2)
	if impacts.size() < 2:
		return
	assert_str(impacts[1].tag).is_equal("citadelle")
	assert_float(impacts[1].knockback).is_greater(impacts[0].knockback)


func test_breche_ultimate_adds_the_guard_stock_instead_of_discarding_it() -> void:
	# Audit des héros 2026-12-05 : le stock de garde s'ajoute à la Citadelle (× `stock_ratio`) au lieu d'être jeté
	var scene := await _practice("breche", 3.0)
	var hero = scene[0]
	var dummy = scene[1]
	var impacts: Array[RefCounted] = []
	dummy.struck.connect(func(packet: RefCounted) -> void: impacts.append(packet))
	var kit = hero._roster_kit
	kit.stored_impact = 20.0
	hero._ult_windup_ticks = -1
	hero._release_ultimate()
	for i in 40:
		kit.tick(1.0 / 60.0)
	assert_float(kit.stored_impact).is_equal(0.0)
	assert_int(impacts.size()).is_equal(1)
	if impacts.is_empty():
		return
	var u: Dictionary = _kit("breche")["ultimate"]
	assert_float(impacts[0].base).is_equal_approx(float(u["damage"]) + 20.0 * float(u["stock_ratio"]), 0.01)


func test_severe_crescents_park_return_and_split_once_per_target() -> void:
	var scene := await _practice("severe", 6.4)
	var hero = scene[0]
	var dummy = scene[1]
	var moves = hero._roster_kit.crescents
	_tick_hero(hero, 0, 24)
	_tick_hero(hero, InputFrame.ATTACK, 24)
	var parked: Vector3 = moves._fragments[0].mesh.global_position
	assert_float(parked.distance_to(hero.global_position)).is_greater(5.8)
	assert_int(moves.next_step()).is_equal(1)
	_tick_hero(hero, 0, 10)
	assert_bool(parked.is_equal_approx(moves._fragments[0].mesh.global_position)).is_true()
	_tick_hero(hero, 0, 60)
	assert_int(moves.next_step()).is_equal(0)
	var count: int = dummy._events.size()
	_tick_hero(hero, InputFrame.ATTACK, 17)
	_tick_hero(hero, InputFrame.ATTACK, 17)
	_tick_hero(hero, InputFrame.ATTACK, 42)
	assert_int(dummy._events.size() - count).is_equal(3)
	assert_int(dummy._last).is_equal(int(_kit("severe")["attack"]["combo_damage"][2]))
	assert_int(moves.next_step()).is_equal(0)


func test_severe_ultimate_charges_before_hitting_the_forward_cone() -> void:
	var scene := await _practice("severe", 8.0)
	var hero = scene[0]
	var front = scene[1]
	var rear = front.duplicate()
	_root.add_child(rear)
	rear.global_position = hero.global_position + Vector3.BACK * 3.0
	var packets: Array[RefCounted] = []
	front.struck.connect(func(packet: RefCounted) -> void: packets.append(packet))
	await get_tree().physics_frame
	await get_tree().physics_frame
	_tick_hero(hero, 0, 24)
	var u: Dictionary = _kit("severe")["ultimate"]
	var windup_ticks := roundi(float(u["windup"]) * 60.0)
	_tick_hero(hero, InputFrame.ULTIMATE, windup_ticks - 1)
	assert_bool(hero._severe_casting()).is_true()
	assert_int(front._events.size()).is_equal(0)
	_tick_hero(hero, 0, 25)
	assert_bool(hero._severe_casting()).is_false()
	assert_int(front._events.size()).is_equal(1)
	assert_int(front._last).is_equal(int(u["damage"]))
	assert_int(rear._events.size()).is_equal(0)
	if not packets.is_empty():
		assert_float(packets[0].knockback).is_equal(24.0)


func test_severe_finisher_consumes_her_braise_zone() -> void:
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	var dummy = scene[1]
	hero._use_skill()
	var kit = hero._roster_kit
	kit.tick(0.02)
	assert_int(dummy._last).is_equal(int(_kit("severe")["skill"]["damage"]))
	kit.on_melee_hit(dummy, true)
	# Audit des héros 2026-12-05 : + detonation_per_pulse par pulsation déjà tombée (1 ici)
	var sk: Dictionary = _kit("severe")["skill"]
	assert_int(dummy._last).is_equal(int(float(sk["detonation_damage"]) + float(sk["detonation_per_pulse"])))
	assert_int(kit._zone_left).is_equal(0)


func test_severe_seal_detonation_grows_with_the_pulses_already_fallen() -> void:
	# Audit des héros 2026-12-05 : détoner tard rapporte plus (40 + 25 par pulsation tombée)
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	var dummy = scene[1]
	var sk: Dictionary = _kit("severe")["skill"]
	hero._use_skill()
	var kit = hero._roster_kit
	kit.tick(0.02)
	for i in 2:
		kit.tick(float(sk["pulse_interval"]))
	assert_int(kit._zone_left).is_equal(int(sk["pulses"]) - 3)
	kit.on_melee_hit(dummy, true)
	assert_int(dummy._last).is_equal(int(float(sk["detonation_damage"]) + 3.0 * float(sk["detonation_per_pulse"])))


func test_severe_braise_royale_stacks_on_crescent_hits_and_burns_on_detonation() -> void:
	# Audit des héros 2026-12-05 : passif « Braise royale » (il était vide)
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	var dummy = scene[1]
	hero.add_item({"id": "test_no_crit", "stats": {"crit_chance": -1.0}})
	var kit = hero._roster_kit
	var cfg: Dictionary = _kit("severe")["passive"]["braise"]
	var packets: Array[RefCounted] = []
	dummy.struck.connect(func(packet: RefCounted) -> void: packets.append(packet))
	for i in int(cfg["max_stacks"]) + 1:
		kit._crescent_hit(dummy, 0, hero.global_position)
	assert_int(kit.braise_count(dummy)).is_equal(int(cfg["max_stacks"]))
	hero._use_skill()
	kit.tick(0.02)
	kit.on_melee_hit(dummy, true)
	var burns := packets.filter(func(p: RefCounted) -> bool: return str(p.tag) == "braise_royale")
	assert_int(burns.size()).is_equal(1)
	if burns.is_empty():
		return
	assert_float(burns[0].base).is_equal_approx(float(cfg["damage_per_stack"]) * int(cfg["max_stacks"]), 0.01)
	assert_int(kit.braise_count(dummy)).is_equal(0)


func test_severe_braises_fade_after_their_duration() -> void:
	var scene := await _practice("severe", 4.7)
	var hero = scene[0]
	var dummy = scene[1]
	var kit = hero._roster_kit
	kit._crescent_hit(dummy, 0, hero.global_position)
	assert_int(kit.braise_count(dummy)).is_equal(1)
	kit.tick(float(_kit("severe")["passive"]["braise"]["duration"]) + 0.1)
	assert_int(kit.braise_count(dummy)).is_equal(0)


## 2026-11-12 : un clic gauche lance UN croissant ; le finisher vient quand tous sont partis.
func test_severe_each_click_throws_one_crescent_before_the_finisher() -> void:
	var scene := await _practice("severe", 6.4)
	var hero = scene[0]
	var moves = hero._roster_kit.crescents
	hero.set_forged_crescents(2)
	assert_int(moves._fragments.size()).is_equal(4)
	_tick_hero(hero, 0, 24)
	for i in 4:
		assert_int(moves.next_step()).is_equal(i % 2)
		_tick_hero(hero, InputFrame.ATTACK, 17)
		var out := 0
		for f in moves._fragments:
			if f.phase != 0:  # Phase.ORBIT
				out += 1
		assert_int(out).is_equal(i + 1)
	assert_int(moves.next_step()).is_equal(2)
	_tick_hero(hero, InputFrame.ATTACK, 42)
	var atk: Dictionary = _kit("severe")["attack"]
	assert_int(scene[1]._last).is_equal(int(atk["combo_damage"][2]) + 2 * int(atk["finisher_bonus_per_extra"]))
	assert_int(moves.next_step()).is_equal(0)


func test_severe_ten_crescents_take_ten_clicks_then_the_finisher() -> void:
	var scene := await _practice("severe", 6.4)
	var hero = scene[0]
	var moves = hero._roster_kit.crescents
	hero.set_forged_crescents(8)
	assert_int(moves.count()).is_equal(10)
	_tick_hero(hero, 0, 24)
	for i in 10:
		assert_int(moves.next_step()).is_equal(i % 2)
		_tick_hero(hero, InputFrame.ATTACK, 17)
	assert_int(moves.next_step()).is_equal(2)
	_tick_hero(hero, InputFrame.ATTACK, 60)
	var atk: Dictionary = _kit("severe")["attack"]
	assert_int(scene[1]._last).is_equal(int(atk["combo_damage"][2]) + 8 * int(atk["finisher_bonus_per_extra"]))


func test_severe_jump_attack_explodes_the_braise_seal() -> void:
	var scene := await _practice("severe", 2.2)
	var hero = scene[0]
	var dummy = scene[1]
	var packets: Array[RefCounted] = []
	dummy.struck.connect(func(packet: RefCounted) -> void: packets.append(packet))
	_tick_hero(hero, 0, 24)
	hero._use_skill()
	var kit = hero._roster_kit
	# La Frappe céleste tombe devant elle (2026-11-14) : le sceau est posé au point d'impact
	var offset := float(hero.hero["levitation"]["air_cast"]["forward_offset"])
	kit._zone = hero.global_position + Vector3.FORWARD.rotated(Vector3.UP, hero.pivot.rotation.y) * offset
	_tick_hero(hero, InputFrame.JUMP, 8)
	_tick_hero(hero, InputFrame.ATTACK, 25)
	assert_bool(packets.any(func(packet): return packet.tag == "plunge" and packet.type == "feu")).is_true()
	assert_bool(packets.any(func(packet): return packet.tag == "detonation_braise")).is_true()
	assert_int(kit._zone_left).is_equal(0)


func test_breche_workshop_pulse_validates_a_charged_throw_without_health_loss() -> void:
	var scene := await _practice("breche", 2.5)
	var hero = scene[0]
	var hub = hero.get_parent()
	var health: float = hero.health
	hub._start_combo_training()
	hub._physics_process(1.9)
	hero._use_skill()
	hub._physics_process(0.9)
	assert_float(hero.health).is_equal(health)
	assert_float(hero._roster_kit.stored_impact).is_greater(0.0)
	hero._use_skill()
	for i in 11:
		hero._roster_kit.tick(1.0 / 60.0)
	assert_bool(hub._completed_combos.has("remparts_charges")).is_true()


func test_demain_return_consumes_mark_and_ultimate_strikes_targets_then_returns() -> void:
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	var dummy = scene[1]
	var at: Vector3 = hero.global_position
	var kit = hero._roster_kit
	# Critique coupé : la compétence peut critiquer (audit point 24) et le flux de combat peut être amorcé par un test précédent
	hero.add_item({"id": "test_refund", "stats": {"runner_dash_refund": 0.27, "crit_chance": -1.0}})
	hero._dash_cooldown_left = hero._dash_cooldown_total()
	hero._use_skill()
	assert_float(at.distance_to(hero.global_position)).is_greater(3.0)
	assert_float(hero.get_dash_cooldown_ratio()).is_equal_approx(1.0, 0.01)
	kit.on_melee_hit(dummy, true)
	hero._use_skill()
	assert_float(at.distance_to(hero.global_position)).is_less(0.1)
	var sk: Dictionary = _kit("demain_9")["skill"]
	assert_int(dummy._last).is_equal(int(float(sk["damage"]) + float(sk["mark_bonus"])))
	assert_bool(kit._marks.is_empty()).is_true()
	assert_float(hero.get_dash_cooldown_ratio()).is_equal_approx(0.73, 0.01)
	var second := Dummy.new() as Node3D
	hero.get_parent().add_child(second)
	second.global_position = at + Vector3.RIGHT * 4.0
	var far := Dummy.new() as Node3D
	hero.get_parent().add_child(far)
	far.global_position = at + Vector3.LEFT * 12.0
	await get_tree().physics_frame
	var playback := hero.get_node("Body/Model/Rig/RosterMotion") as AnimationPlayer
	var skeleton := hero.get_node("Body/Model/Rig").find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	hero._begin_ultimate(-1, true)
	assert_str(str(playback.assigned_animation)).is_equal("temps/incantation")
	var arm := _bone(skeleton, "RightArm")
	playback.advance(0.12)
	playback.seek(0.1, true)
	var folded := skeleton.get_bone_pose_rotation(arm)
	playback.seek(0.9, true)
	assert_float(folded.angle_to(skeleton.get_bone_pose_rotation(arm))).is_greater(0.7)
	assert_float(at.distance_to(hero.global_position)).is_less(0.1)
	hero._ult_windup_ticks = -1
	hero._release_ultimate()
	# Audit des héros 2026-12-05 : `strikes` appuis répartis à tour de rôle (A, B, A, B), le lointain ignoré
	var strikes := int(_kit("demain_9")["ultimate"]["strikes"])
	assert_int(kit._ultimate_targets.size()).is_equal(strikes)
	kit.tick(0.2)
	assert_float(hero.global_position.distance_to(dummy.global_position)).is_less(1.65)
	kit.tick(0.2)
	assert_float(hero.global_position.distance_to(second.global_position)).is_less(1.65)
	assert_int(second._events.size()).is_equal(1)
	for i in strikes - 2:
		kit.tick(0.2)
	assert_int(second._events.size()).is_equal(strikes / 2)
	assert_int(far._events.size()).is_equal(0)
	kit.tick(0.2)
	assert_float(at.distance_to(hero.global_position)).is_less(0.1)
	assert_bool(kit.ultimate_travelling()).is_false()
	assert_int(kit._echoes.size()).is_equal(strikes)
	for i in strikes:
		kit.tick(0.4)
	assert_bool(kit._echoes.is_empty()).is_true()

func test_demain_ultimate_on_a_lone_target_lands_every_strike_on_it() -> void:
	# Audit des héros 2026-12-05 : seule, la cible reçoit tous les appuis et leurs échos (avant : 1 appui, 36 dégâts)
	var scene := await _practice("demain_9", 3.0)
	var hero = scene[0]
	var dummy = scene[1]
	var kit = hero._roster_kit
	hero.add_item({"id": "test_no_crit", "stats": {"crit_chance": -1.0}})
	var strikes := int(_kit("demain_9")["ultimate"]["strikes"])
	hero._ult_windup_ticks = -1
	hero._release_ultimate()
	assert_int(kit._ultimate_targets.size()).is_equal(strikes)
	for i in strikes + 1:
		kit.tick(0.2)
	assert_bool(kit.ultimate_travelling()).is_false()
	for i in strikes:
		kit.tick(0.4)
	assert_int(dummy._events.size()).is_equal(strikes * 2)
	assert_int(hero._hurt_ticks).is_greater(0)


func test_dash_trail_shares_meshes_and_freezes_only_the_skeleton() -> void:
	var scene := await _practice("demain_9", 14.0)
	var hero = scene[0]
	await get_tree().process_frame
	var trail: Node = hero.get_node("DashTrail")
	# DA 2026-12-14 (« éléments kitsch ») : silhouettes fantômes coupées par défaut, aucune copie créée
	assert_bool(bool(trail.afterimages)).is_false()
	trail._spawn_ghost()
	assert_int(trail._ghosts.size()).is_equal(0)
	# Le mécanisme reste sain si on les rallume (maillages partagés, squelette figé)
	trail.afterimages = true
	trail._prepare_ghosts()
	trail._spawn_ghost()
	var ghost: Dictionary = trail._ghosts[0]
	assert_int(trail._ghosts.size()).is_equal(8)
	assert_int(ghost.skeletons.size()).is_greater(0)
	for pair: Dictionary in ghost.meshes:
		assert_object(pair.mesh.mesh).is_same(pair.source.mesh)
		assert_object(pair.mesh.skin).is_same(pair.source.skin)
	for source: Skeleton3D in ghost.skeletons:
		var frozen: Skeleton3D = ghost.skeletons[source]
		var bone := _bone(source, "RightUpLeg")
		var snapshot := frozen.get_bone_pose_rotation(bone)
		source.set_bone_pose_rotation(bone, Quaternion(Vector3.RIGHT, 1.1))
		assert_bool(frozen.get_bone_pose_rotation(bone).is_equal_approx(snapshot)).is_true()
	for i in 20:
		trail._spawn_ghost()
	assert_int(trail._ghosts.size()).is_equal(8)


func test_demain_uses_a_kick_clip_and_recovers_slowly_on_a_missed_dash_attack() -> void:
	var scene := await _practice("demain_9", 14.0)
	var hero = scene[0]
	var playback := hero.get_node("Body/Model/Rig/RosterMotion") as AnimationPlayer
	_tick_hero(hero, 0, 24)
	_tick_hero(hero, InputFrame.ATTACK)
	assert_str(str(playback.current_animation)).is_equal("kit/combo_1")   # coup de pied à sa vitesse d'origine (constat 9)
	var skeleton := hero.get_node("Body/Model/Rig").find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var leg := _bone(skeleton, "RightUpLeg")
	playback.advance(0.12)
	playback.seek(0.0, true)
	var windup := skeleton.get_bone_pose_rotation(leg)
	playback.seek(0.18, true)   # contact du coup de pied (0,18 s sur 0,46)
	assert_float(windup.angle_to(skeleton.get_bone_pose_rotation(leg))).is_greater(0.7)
	_tick_hero(hero, InputFrame.DASH, 2)
	_tick_hero(hero, InputFrame.ATTACK, 10)
	assert_str(str(playback.current_animation)).is_equal("kit/dash_attack")
	assert_int(hero._strike_recover).is_equal(16)
	assert_bool(hero._can_jump()).is_false()
	hero.hub_mode = false
	assert_bool(hero.is_invulnerable()).is_false()


func test_demain_omnivamp_rewards_contact_and_caps_burst_healing() -> void:
	var scene := await _practice("demain_9", 2.0)
	var hero = scene[0]
	var dummy = scene[1]
	hero.health = 20.0
	var opts := {"source": hero, "team": "hero"}
	Combat.hit(dummy, 50.0, hero.global_position, 0.0, opts)
	assert_float(hero.health).is_equal(20.0)
	dummy.add_to_group("enemy")
	Combat.hit(dummy, 50.0, hero.global_position, 0.0, opts)
	assert_float(hero.health).is_equal_approx(26.0, 0.01)
	Combat.hit(dummy, 50.0, hero.global_position, 0.0, opts)
	assert_float(hero.health).is_equal_approx(28.0, 0.01)
	hero._roster_kit.tick(1.0)
	dummy.global_position = hero.global_position + Vector3.FORWARD * 8.0
	Combat.hit(dummy, 50.0, hero.global_position, 0.0, opts)
	assert_float(hero.health).is_equal_approx(28.0, 0.01)
	dummy.global_position = hero.global_position + Vector3.FORWARD * 2.0
	hero.add_item({"id": "test_runner_heal", "stats": {"runner_heal_mult": 0.16}})
	opts["area"] = true
	Combat.hit(dummy, 50.0, hero.global_position, 0.0, opts)
	assert_float(hero.health).is_equal_approx(30.61, 0.01)


func test_training_ultimate_is_ready_and_refills_after_use() -> void:
	var scene := await _practice("severe", 2.5)
	var hero = scene[0]
	assert_float(hero.ult_charge).is_equal(hero.ult_max())
	hero._use_ultimate()
	assert_float(hero.ult_charge).is_equal(0.0)
	hero._release_ultimate()
	assert_float(hero.ult_charge).is_equal(hero.ult_max())


func test_hero_dash_profiles_are_distinct() -> void:
	var scene := await _practice("demain_9", 2.5)
	var hero = scene[0]
	assert_float(hero.dash_speed).is_equal(30.0)
	assert_float(hero._dash_attack_cfg.hit_radius).is_equal(0.9)
	assert_int(int(hero._dash_attack_cfg.recover_ticks)).is_equal(4)   # lu dans demain_9.json (nombres JSON = flottants)


## Sévère lévite : l'élévation monte moins vite qu'un saut et la chute est plafonnée (données `levitation`).
func test_severe_rises_slowly_and_falls_at_a_capped_speed() -> void:
	var scene := await _practice("severe", 6.0)
	var hero = scene[0]
	var levitation: Dictionary = hero.hero["levitation"]
	_tick_hero(hero, 0, 24)
	var ground: float = hero.global_position.y
	_tick_hero(hero, InputFrame.JUMP, 1)
	assert_float(hero.velocity.y).is_less(hero.jump_velocity)
	assert_float(hero.velocity.y).is_equal_approx(float(levitation["rise_velocity"]), 0.3)
	var peak := ground
	var fastest_fall := 0.0
	for i in 200:
		_tick_hero(hero, 0, 1)
		peak = maxf(peak, hero.global_position.y)
		fastest_fall = minf(fastest_fall, hero.velocity.y)
		if hero.is_on_floor() and i > 10:
			break
	assert_float(peak - ground).is_greater(1.0)
	assert_float(fastest_fall).is_greater_equal(-float(levitation["fall_speed_max"]) - 0.01)
	assert_bool(hero.is_on_floor()).is_true()


## Attaque aérienne : elle reste suspendue, l'onde part du sol sous elle, puis elle redescend doucement.
func test_severe_air_attack_hovers_then_shocks_the_ground_ahead() -> void:
	var scene := await _practice("severe", 2.2)
	var hero = scene[0]
	var dummy = scene[1]
	var cast: Dictionary = hero.hero["levitation"]["air_cast"]
	var packets: Array[RefCounted] = []
	dummy.struck.connect(func(packet: RefCounted) -> void: packets.append(packet))
	var landings: Array[int] = []
	hero.plunge_landed.connect(func(hits: int) -> void: landings.append(hits))
	_tick_hero(hero, 0, 24)
	_tick_hero(hero, InputFrame.JUMP, 14)
	_tick_hero(hero, InputFrame.ATTACK, 1)
	assert_bool(hero.is_air_casting()).is_true()
	var height: float = hero.global_position.y
	_tick_hero(hero, 0, int(cast["impact_tick"]) - 2)
	assert_bool(packets.is_empty()).is_true()
	assert_float(hero.global_position.y).is_equal_approx(height, 0.01)
	_tick_hero(hero, 0, 2)
	assert_bool(packets.any(func(packet): return packet.tag == "plunge" and packet.type == "feu")).is_true()
	assert_array(landings).is_equal([1])
	assert_bool(hero.is_on_floor()).is_false()
	# une seule attaque aérienne par envol, et la descente reste lente
	_tick_hero(hero, 0, int(cast["hover_ticks"]))
	assert_bool(hero.is_air_casting()).is_false()
	_tick_hero(hero, InputFrame.ATTACK, 1)
	assert_bool(hero.is_air_casting()).is_false()
	assert_float(hero.velocity.y).is_greater_equal(-float(hero.hero["levitation"]["fall_speed_max"]) - 0.01)


## Données du kit de `id` (heroes/<id>.json) : les valeurs attendues suivent les réglages au lieu d'être recopiées.
func _kit(id: String) -> Dictionary:
	return GameData.get_domain("hero_%s" % id)
