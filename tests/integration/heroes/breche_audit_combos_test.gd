extends GdUnitTestSuite
## Nouveaux combos de Brèche (audit des héros 2026-12-05, §3.2 de `breche.md`) : Riposte de faille, Bélier blindé,
## Rupture chargée, Ancre de rempart, Bastion relevé. Réglages : `breche.json > combos` (riposte, armored_ram,
## charged_rupture, rupture_anchor, bastion). Joués au hub contre le mannequin, entrées tick par tick.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Hub := preload("res://src/levels/hub/hub.tscn")
const Menu := preload("res://src/ui/main_menu.tscn")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const ProjectileScript := preload("res://src/gameplay/enemies/projectile.gd")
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


func _practice(offset: Vector3) -> Array:
	var menu := Menu.instantiate()
	_root.add_child(menu)
	menu._select_hero("breche")
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	var dummy := get_tree().get_first_node_in_group("training_dummy") as Node3D
	dummy.global_position = hero.global_position + offset
	dummy.struck.connect(func(packet: RefCounted) -> void: _packets.append(packet))
	await get_tree().physics_frame
	await get_tree().physics_frame
	assert_str(hero.get("hero_id")).is_equal("breche")
	_tick(hero, 0, 24)
	return [hero, dummy]


func _tick(hero: Node, buttons := 0, count := 1, held := 0) -> void:
	for i in count:
		hero.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, buttons if i == 0 else 0, held))
		hero._physics_process(1.0 / 60.0)


func _tagged(tag: String) -> Array:
	return _packets.filter(func(p: RefCounted) -> bool: return p.tag == tag)


func _combo(hero: Node, name: String) -> Dictionary:
	return hero.hero["combos"][name]


# --- 1. Riposte de faille -------------------------------------------------------------------------------------------

func test_throw_right_after_a_blocked_hit_pierces_twice() -> void:
	# Les deux remparts touchent la même cible (sans le combo, un seul : registre commun)
	var scene := await _practice(Vector3.FORWARD * 3.0)
	var hero: Node = scene[0]
	hero.hub_mode = false
	hero._use_skill()
	Combat.hit(hero, 30.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	_tick(hero, 0, 6)   # 0,1 s : dans la fenêtre
	hero._use_skill()
	_tick(hero, 0, 40)
	assert_int(_tagged("remparts_charges").size()).is_equal(2)


func test_throw_after_the_riposte_window_hits_once() -> void:
	var scene := await _practice(Vector3.FORWARD * 3.0)
	var hero: Node = scene[0]
	hero.hub_mode = false
	hero._use_skill()
	Combat.hit(hero, 30.0, hero.global_position + Vector3.FORWARD, 0.0, {"team": "enemy"})
	_tick(hero, 0, int(float(_combo(hero, "riposte")["window_s"]) * 60.0) + 6)
	hero._use_skill()
	_tick(hero, 0, 40)
	assert_int(_tagged("remparts_charges").size()).is_equal(1)


# --- 2. Bélier blindé -----------------------------------------------------------------------------------------------

func test_dash_in_guard_spends_the_guard_and_adds_the_stock_to_the_arrival_wave() -> void:
	var scene := await _practice(Vector3.FORWARD * 4.0)
	var hero: Node = scene[0]
	var kit: RefCounted = hero._roster_kit
	hero._use_skill()
	kit.stored_impact = 20.0
	_tick(hero, InputFrame.DASH, 1)
	assert_float(kit.guard_left).is_equal(0.0)
	assert_bool(hero._ram_armed).is_true()
	_tick(hero, 0, 60)
	var wave := _tagged("belier_blinde")
	assert_int(wave.size()).is_equal(1)
	var ram: Dictionary = hero.hero["dash_attack"]
	assert_float(wave[0].base).is_equal_approx(float(ram["damage"]) + 20.0 * float(_combo(hero, "armored_ram")["stock_mult"]), 0.01)


# --- 3. Rupture chargée ---------------------------------------------------------------------------------------------

func _full_push(hero: Node) -> void:
	var c: Dictionary = hero.hero["combos"]["charge"]
	_tick(hero, A, 1, A)
	_tick(hero, 0, int(c["hold_ticks"]) + int(c["full_ticks"]) + 2, A)
	assert_bool(hero.is_charging()).is_true()
	_tick(hero, 0, 1)


func test_click_right_after_a_full_push_starts_the_rupture() -> void:
	var scene := await _practice(Vector3.FORWARD * 4.0)
	var hero: Node = scene[0]
	await _full_push(hero)
	_tick(hero, A, 1, A)
	assert_bool(hero.is_attacking).is_true()
	assert_bool(hero._is_finisher()).is_true()


func test_click_after_the_rupture_window_waits_for_the_push_recovery() -> void:
	var scene := await _practice(Vector3.FORWARD * 4.0)
	var hero: Node = scene[0]
	await _full_push(hero)
	_tick(hero, 0, int(_combo(hero, "charged_rupture")["window_ticks"]) + 1)
	_tick(hero, A, 1, A)
	assert_bool(hero._is_finisher()).is_false()


# --- 4. Ancre de rempart --------------------------------------------------------------------------------------------

func _plunge(hero: Node) -> void:
	_tick(hero, InputFrame.JUMP, 6)
	_tick(hero, A, 3)
	for i in 40:
		if not hero._plunging:
			break
		_tick(hero)


func test_plunge_right_after_the_convergence_sends_a_double_fault_from_it() -> void:
	var scene := await _practice(Vector3.FORWARD * 5.5)
	var hero: Node = scene[0]
	var kit: RefCounted = hero._roster_kit
	kit.last_convergence_at = kit._clock
	kit.last_convergence_point = hero.global_position + Vector3.FORWARD * 2.0
	await _plunge(hero)
	var line := _tagged("ancre_rempart")
	assert_int(line.size()).is_equal(1)
	var c: Dictionary = hero.hero["combos"]["plunge_line"]
	assert_float(line[0].base).is_equal_approx(float(c["damage"]) * float(_combo(hero, "rupture_anchor")["damage_mult"]), 0.01)


func test_plunge_long_after_the_convergence_is_the_plain_fault() -> void:
	var scene := await _practice(Vector3.FORWARD * 5.5)
	var hero: Node = scene[0]
	var kit: RefCounted = hero._roster_kit
	kit.last_convergence_at = kit._clock - 2.0
	kit.last_convergence_point = hero.global_position + Vector3.FORWARD * 2.0
	await _plunge(hero)
	assert_int(_tagged("ancre_rempart").size()).is_equal(0)
	assert_int(_tagged("faille_ligne").size()).is_equal(1)


# --- 5. Bastion relevé ----------------------------------------------------------------------------------------------

func test_ultimate_in_guard_with_stock_raises_walls_that_stop_shots() -> void:
	var scene := await _practice(Vector3.FORWARD * 3.0)
	var hero: Node = scene[0]
	var kit: RefCounted = hero._roster_kit
	var c := _combo(hero, "bastion")
	kit.guard_left = 1.0
	kit.stored_impact = float(c["min_stock"]) + 5.0
	hero._ult_windup_ticks = -1
	hero._release_ultimate()
	assert_int(kit.bastion_walls()).is_equal(int(c["walls"]))
	# Tir ennemi qui vole droit sur le premier mur
	var wall: Dictionary = kit._bastion_walls[0]
	var shot := ProjectileScript.new() as Node3D
	shot.set("direction", -(wall["dir"] as Vector3))
	_root.add_child(shot)
	shot.global_position = (wall["center"] as Vector3) + (wall["dir"] as Vector3) * 1.5 + Vector3.UP * 1.0
	var stopped := false
	for i in 30:
		await get_tree().physics_frame
		kit._tick_bastion(1.0 / 60.0)
		if not shot.is_in_group("enemy_projectile"):
			stopped = true
			break
	assert_bool(stopped).is_true()
	kit._tick_bastion(float(c["duration_s"]))
	assert_int(kit.bastion_walls()).is_equal(0)


func test_ultimate_without_enough_stock_raises_no_wall() -> void:
	var scene := await _practice(Vector3.FORWARD * 3.0)
	var hero: Node = scene[0]
	var kit: RefCounted = hero._roster_kit
	kit.guard_left = 1.0
	kit.stored_impact = float(_combo(hero, "bastion")["min_stock"]) - 5.0
	hero._ult_windup_ticks = -1
	hero._release_ultimate()
	assert_int(kit.bastion_walls()).is_equal(0)
