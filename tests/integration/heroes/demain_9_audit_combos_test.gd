extends GdUnitTestSuite
## Nouveaux combos de Demain-9 (audit des héros 2026-12-05, §3.2 de `demain_9.md`) : Paradoxe, Ancre plongeante,
## Élan inversé, Contre-temps, Talon suspendu. Réglages : `demain_9.json > combos` (paradox, anchored_dive,
## reverse_elan, counter_time, heel_refund). Joués au hub contre le mannequin ; Contre-temps en arène (vrai ennemi
## en préparation d'attaque).

const Hub := preload("res://src/levels/hub/hub.tscn")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const EnemyPhases := preload("res://src/gameplay/enemies/enemy_phases.gd")
const Rng := preload("res://src/core/rng.gd")

var _root: Node3D
var _previous_hero: String
var _packets: Array[RefCounted] = []


func before_test() -> void:
	_previous_hero = MatchSettings.hero
	MatchSettings.hero = "demain_9"
	_root = Node3D.new()
	add_child(_root)
	_packets.clear()


func after_test() -> void:
	MatchSettings.hero = _previous_hero
	_root.queue_free()
	await get_tree().process_frame


func _practice(offset: Vector3) -> Array:
	var hub := Hub.instantiate()
	_root.add_child(hub)
	var hero: CharacterBody3D = hub.player
	hero.set_physics_process(false)
	var dummy := get_tree().get_first_node_in_group("training_dummy") as Node3D
	dummy.global_position = hero.global_position + offset
	dummy.struck.connect(func(packet: RefCounted) -> void: _packets.append(packet))
	await get_tree().physics_frame
	await get_tree().physics_frame
	assert_str(hero.get("hero_id")).is_equal("demain_9")
	_tick(hero, 0, 24)
	return [hero, dummy]


func _tick(hero: Node, buttons := 0, count := 1) -> void:
	for i in count:
		hero.submit_frame(InputFrame.make(0, Vector2.ZERO, 0.0, buttons if i == 0 else 0, 0))
		hero._physics_process(1.0 / 60.0)


func _tagged(tag: String) -> Array:
	return _packets.filter(func(p: RefCounted) -> bool: return p.tag == tag)


func _combo(hero: Node, name: String) -> Dictionary:
	return hero.hero["combos"][name]


## Ancre posée à `point` (sans lancer l'aller).
func _anchor(hero: Node, point: Vector3) -> RefCounted:
	var kit: RefCounted = hero._roster_kit
	kit._anchor = point
	kit.return_left = 3.0
	return kit


# --- 1. Paradoxe ----------------------------------------------------------------------------------------------------

func test_return_through_a_pending_echo_fires_it_at_full_damage_and_marks() -> void:
	var scene := await _practice(Vector3.FORWARD * 2.0)
	var hero: Node = scene[0]
	var dummy: Node3D = scene[1]
	var moves: RefCounted = hero._moves
	var start: Vector3 = hero.global_position
	moves.schedule_heel_echo(start + Vector3.FORWARD * 1.0, Vector3.FORWARD, 2.0, 0.8, 30.0, 4.0)
	var kit := _anchor(hero, start + Vector3.FORWARD * 4.0)
	kit._return_to_anchor()
	var paradox := _tagged("paradoxe")
	assert_int(paradox.size()).is_equal(1)
	assert_float(paradox[0].base).is_equal_approx(30.0 * float(_combo(hero, "paradox")["damage_ratio"]), 0.01)
	assert_bool(kit.is_marked(dummy)).is_true()
	assert_int(moves.echoes.size()).is_equal(0)


func test_return_away_from_the_echo_leaves_it_pending() -> void:
	var scene := await _practice(Vector3.FORWARD * 2.0)
	var hero: Node = scene[0]
	var moves: RefCounted = hero._moves
	var start: Vector3 = hero.global_position
	moves.schedule_heel_echo(start + Vector3.BACK * 6.0, Vector3.BACK, 2.0, 0.8, 30.0, 4.0)
	var kit := _anchor(hero, start + Vector3.FORWARD * 4.0)
	kit._return_to_anchor()
	assert_int(_tagged("paradoxe").size()).is_equal(0)
	assert_int(moves.echoes.size()).is_equal(1)


# --- 2. Ancre plongeante --------------------------------------------------------------------------------------------

func test_dive_with_the_anchor_down_holds_it_and_the_third_bounce_refunds() -> void:
	var scene := await _practice(Vector3.FORWARD * 12.0)
	var hero: Node = scene[0]
	var moves: RefCounted = hero._moves
	var kit := _anchor(hero, hero.global_position + Vector3.BACK * 3.0)
	moves.start_dive()
	assert_bool(kit.anchor_held).is_true()
	kit.tick(1.0)
	assert_float(kit.return_left).is_equal(3.0)
	var c := _combo(hero, "anchored_dive")
	hero._skill_cooldown_left = 3.0
	moves.dive_bounces = int(c["bounce"]) - 1
	moves._bounce(hero.hero["combos"]["dive"])
	assert_float(hero._skill_cooldown_left).is_equal_approx(3.0 - float(c["refund_s"]), 0.001)
	moves.on_floor()
	assert_bool(kit.anchor_held).is_false()


func test_dive_without_the_anchor_refunds_nothing() -> void:
	var scene := await _practice(Vector3.FORWARD * 12.0)
	var hero: Node = scene[0]
	var moves: RefCounted = hero._moves
	moves.start_dive()
	assert_bool(hero._roster_kit.anchor_held).is_false()
	hero._skill_cooldown_left = 3.0
	moves.dive_bounces = int(_combo(hero, "anchored_dive")["bounce"]) - 1
	moves._bounce(hero.hero["combos"]["dive"])
	assert_float(hero._skill_cooldown_left).is_equal(3.0)


# --- 3. Élan inversé ------------------------------------------------------------------------------------------------

func test_full_elan_with_the_anchor_down_echoes_from_the_anchor() -> void:
	var scene := await _practice(Vector3.FORWARD * 12.0)
	var hero: Node = scene[0]
	var moves: RefCounted = hero._moves
	var start: Vector3 = hero.global_position
	var anchor := start + Vector3.LEFT * 4.0
	_anchor(hero, anchor)
	moves._echo_on_strike_end = true
	moves.on_strike_end("charge", start, start + Vector3.FORWARD * 5.0, 40.0, 6.0)
	assert_int(moves.echoes.size()).is_equal(1)
	assert_str(str(moves.echoes[0]["tag"])).is_equal("elan_inverse")
	assert_vector(moves.echoes[0]["from"]).is_equal(anchor)


func test_full_elan_without_the_anchor_echoes_its_own_path() -> void:
	var scene := await _practice(Vector3.FORWARD * 12.0)
	var hero: Node = scene[0]
	var moves: RefCounted = hero._moves
	var start: Vector3 = hero.global_position
	moves._echo_on_strike_end = true
	moves.on_strike_end("charge", start, start + Vector3.FORWARD * 5.0, 40.0, 6.0)
	assert_str(str(moves.echoes[0]["tag"])).is_equal("elan_echo")
	assert_vector(moves.echoes[0]["from"]).is_equal(start)


# --- 4. Contre-temps (arène, vrai ennemi) ---------------------------------------------------------------------------

func _arena_enemy(windup: bool) -> Array:
	Rng.authority_override = -1
	var arena := (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	_root.add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	var player := get_tree().get_first_node_in_group("player") as Node3D
	for e in get_tree().get_nodes_in_group("enemy"):
		e.queue_free()
	var waves := arena.find_child("WaveManager", true, false)
	if waves:
		waves.process_mode = Node.PROCESS_MODE_DISABLED
	var enemy := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	arena.add_child(enemy)
	enemy.global_position = player.global_position + Vector3.FORWARD * 2.0
	enemy.set("health", 1000.0)
	enemy.set("max_health", 1000.0)
	enemy.set_physics_process(false)
	await get_tree().physics_frame
	enemy.set("ai_phase", EnemyPhases.Phase.WINDUP if windup else EnemyPhases.Phase.MOVE)
	return [player, enemy]


func test_return_through_an_enemy_winding_up_interrupts_it() -> void:
	var scene := await _arena_enemy(true)
	var player: Node = scene[0]
	var enemy: Node3D = scene[1]
	assert_str(player.get("hero_id")).is_equal("demain_9")
	var interrupted := [false]
	enemy.interrupted.connect(func(_e: Node3D) -> void: interrupted[0] = true)
	var kit := _anchor(player, player.global_position + Vector3.FORWARD * 4.0)
	kit._return_to_anchor()
	assert_bool(interrupted[0]).is_true()
	assert_int(int(enemy.get("ai_phase"))).is_equal(EnemyPhases.Phase.RECOVER)


func test_return_through_an_enemy_not_winding_up_does_not_interrupt() -> void:
	var scene := await _arena_enemy(false)
	var player: Node = scene[0]
	var enemy: Node3D = scene[1]
	var interrupted := [false]
	enemy.interrupted.connect(func(_e: Node3D) -> void: interrupted[0] = true)
	var kit := _anchor(player, player.global_position + Vector3.FORWARD * 4.0)
	kit._return_to_anchor()
	assert_bool(interrupted[0]).is_false()


# --- 5. Talon suspendu ----------------------------------------------------------------------------------------------

func test_dash_attack_on_a_marked_target_refunds_the_dash_once_per_cooldown() -> void:
	var scene := await _practice(Vector3.FORWARD * 2.0)
	var hero: Node = scene[0]
	var dummy: Node3D = scene[1]
	var kit: RefCounted = hero._roster_kit
	var c := _combo(hero, "heel_refund")
	var total: float = hero._dash_cooldown_total()
	kit.mark(dummy)
	hero._dash_cooldown_left = total
	kit.on_dash_hit(dummy)
	assert_float(hero._dash_cooldown_left).is_equal_approx(total * (1.0 - float(c["dash_refund"])), 0.01)
	# seconde percée dans la seconde : pas de nouveau remboursement
	hero._dash_cooldown_left = total
	kit.on_dash_hit(dummy)
	assert_float(hero._dash_cooldown_left).is_equal_approx(total, 0.01)


func test_dash_attack_on_an_unmarked_target_refunds_nothing() -> void:
	var scene := await _practice(Vector3.FORWARD * 2.0)
	var hero: Node = scene[0]
	var dummy: Node3D = scene[1]
	var total: float = hero._dash_cooldown_total()
	hero._dash_cooldown_left = total
	hero._roster_kit.on_dash_hit(dummy)
	assert_float(hero._dash_cooldown_left).is_equal_approx(total, 0.01)
