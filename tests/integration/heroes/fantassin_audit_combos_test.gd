extends GdUnitTestSuite
## Nouveaux combos du Fantassin (audit des héros 2026-12-05, §3.2 de `fantassin.md`) : Rattrapage en dash, Estoc
## dévorant, Moulinet-Lame, Estoc chargé armé, Lame montante après un finisher qui touche. Réglages :
## `fantassin.json > combos` (dash_catch, plunge_devour, spin_throw, armed_thrust, jump_cancel.finisher_mult).
## Arène réelle (les marques d'Emprise ne se posent que sur de vrais ennemis), ennemis figés.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const AttackRunner := preload("res://src/gameplay/combat/attack_runner.gd")

var arena: Node
var player: Node3D
var _hits: Array = []


func before_test() -> void:
	Rng.authority_override = -1
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player") as Node3D
	for e in get_tree().get_nodes_in_group("enemy"):
		e.queue_free()
	var waves := arena.find_child("WaveManager", true, false)
	if waves:
		waves.process_mode = Node.PROCESS_MODE_DISABLED
	_hits.clear()
	Combat.events().hit_landed.connect(_on_hit)


func after_test() -> void:
	Combat.events().hit_landed.disconnect(_on_hit)
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _on_hit(packet: RefCounted, target: Object) -> void:
	_hits.append({"target": target, "base": packet.base, "tag": packet.tag})


func _hits_on(target: Object, tag: String) -> Array:
	return _hits.filter(func(h: Dictionary) -> bool: return h["target"] == target and h["tag"] == tag)


func _combos() -> Dictionary:
	return Roster.data("fantassin")["combos"]


func _dummy(offset: Vector3) -> Node3D:
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	arena.add_child(e)
	e.global_position = player.global_position + offset
	e.set("health", 1000.0)
	e.set("max_health", 1000.0)
	e.set_physics_process(false)
	await get_tree().physics_frame
	return e


# --- 1. Rattrapage en dash ------------------------------------------------------------------------------------------

func test_dash_through_the_flying_blade_catches_it_and_opens_the_finisher() -> void:
	# Arrange : lame en vol depuis plus que `min_flight_s`, héros posé dessus
	player.call("_use_skill")
	for i in 20:
		await get_tree().physics_frame
	var blade: Node3D = (player.get("_boomerangs") as Array)[0]
	player.global_position = blade.global_position - Vector3(0.0, 1.1, 0.0)
	var cooldown: float = player.get("_skill_cooldown_left")
	# Act
	player.call("_try_dash_catch")
	# Assert : rattrapée (−catch_refund), finisher ouvert au clic suivant
	assert_bool(player.call("is_skill_in_flight")).is_false()
	assert_float(player.get("_skill_cooldown_left")).is_equal_approx(
		cooldown * (1.0 - float(Roster.data("fantassin")["skill"]["catch_refund"])), 0.001)
	assert_int(int(player.get("_dash_catch_ticks"))).is_equal(int(_combos()["dash_catch"]["finisher_ticks"]))
	player.call("_request_attack")
	assert_bool(player.get("is_attacking")).is_true()
	assert_bool(player.call("_is_finisher")).is_true()


func test_dash_on_a_blade_that_just_left_does_not_catch_it() -> void:
	player.call("_use_skill")
	var blade: Node3D = (player.get("_boomerangs") as Array)[0]
	player.global_position = blade.global_position - Vector3(0.0, 1.1, 0.0)
	player.call("_try_dash_catch")
	assert_bool(player.call("is_skill_in_flight")).is_true()
	assert_int(int(player.get("_dash_catch_ticks"))).is_equal(0)


# --- 2. Estoc dévorant ----------------------------------------------------------------------------------------------

func test_plunge_tip_on_a_full_target_rips_its_marks_without_cutting_the_cooldown() -> void:
	var e := await _dummy(Vector3(0, 0, -0.6))
	player.set("_plunge_dir", Vector3.FORWARD)
	player.call("_add_rust", e, 3)
	player.set("_skill_cooldown_left", 2.0)
	player.call("_plunge_stab", 2.6)
	var hits := _hits_on(e, "estoc_devorant")
	assert_int(hits.size()).is_equal(1)
	var plunge: Dictionary = Roster.data("fantassin")["plunge"]
	var rip := 3.0 * float(Roster.data("fantassin")["passive"]["rip_damage_per_mark"])
	assert_float(float(hits[0]["base"])).is_equal_approx(float(plunge["stab_damage"]) + rip, 0.001)
	assert_float(player.get("_skill_cooldown_left")).is_equal(2.0)
	# l'estoc repose sa marque après l'arrachage
	assert_int(int(player.call("rust_marks_on", e))).is_equal(int(plunge["stab_rust_marks"]))


func test_plunge_tip_on_two_marks_is_a_plain_stab() -> void:
	var e := await _dummy(Vector3(0, 0, -0.6))
	player.set("_plunge_dir", Vector3.FORWARD)
	player.call("_add_rust", e, 2)
	player.call("_plunge_stab", 2.6)
	assert_int(_hits_on(e, "estoc_devorant").size()).is_equal(0)
	assert_int(_hits_on(e, "plunge").size()).is_equal(1)
	assert_int(int(player.call("rust_marks_on", e))).is_equal(3)


# --- 3. Moulinet-Lame -----------------------------------------------------------------------------------------------

func _start_moulinet() -> void:
	var runner: RefCounted = player.get("_attack_runner")
	player.set("_variant", "pause")
	player.set("_combo_step", 2)
	player.set("is_attacking", true)
	runner.call("start", [1, 4, 14])
	runner.call("step")   # fin de la préparation : phase active


func test_blade_thrown_during_the_moulinet_flies_in_a_circle() -> void:
	_start_moulinet()
	assert_int(int((player.get("_attack_runner") as RefCounted).get("phase"))).is_equal(AttackRunner.Phase.ACTIVE)
	player.call("_use_skill")
	var c: Dictionary = _combos()["spin_throw"]
	var blades: Array = player.get("_boomerangs")
	assert_int(blades.size()).is_equal(int(c["blades"]))
	var skill_damage := float(Roster.data("fantassin")["skill"]["damage"])
	for b: Node3D in blades:
		assert_float(float(b.get("damage"))).is_equal_approx(skill_damage * float(c["damage_mult"]), 0.001)
		assert_float(float(b.get("max_distance"))).is_equal_approx(float(c["range"]), 0.001)
	# directions réparties sur le tour complet : la somme des directions est nulle
	var total := Vector3.ZERO
	for b: Node3D in blades:
		total += b.get("direction") as Vector3
	assert_float(total.length()).is_less(0.01)


func test_blade_thrown_outside_the_moulinet_flies_straight() -> void:
	player.call("_use_skill")
	assert_int((player.get("_boomerangs") as Array).size()).is_equal(1)


# --- 4. Estoc chargé armé -------------------------------------------------------------------------------------------

func test_recall_keeps_the_charge_going() -> void:
	player.call("_use_skill")
	var moves: RefCounted = player.get("_moves")
	moves.set("charging", true)
	player.call("_use_skill")   # rappel
	assert_bool(moves.get("charging")).is_true()


func test_thrust_released_in_the_recall_window_doubles_the_bonus_and_starts_invulnerable() -> void:
	var c: Dictionary = _combos()["armed_thrust"]
	player.set("_return_cut_ticks", 10)
	assert_bool(player.call("arm_charged_thrust")).is_true()
	var bonus := float(Roster.data("fantassin")["skill"]["return_cut_bonus"])
	assert_float(player.call("_return_cut_bonus")).is_equal_approx(bonus * float(c["bonus_mult"]), 0.001)
	player.call("start_lunge", Vector3.FORWARD, {"damage": 40.0, "knockback": 10.0, "strike_ticks": 13,
		"strike_speed": 0.0, "hit_radius": 1.0, "recover_ticks": 10, "tag": "estoc_charge"}, "charge")
	player.set("hub_mode", false)
	for i in int(c["invulnerable_ticks"]):
		assert_bool(player.call("is_invulnerable")).is_true()
		player.call("_process_dash_strike")
	assert_bool(player.call("is_invulnerable")).is_false()


func test_thrust_outside_the_recall_window_is_not_armed() -> void:
	assert_bool(player.call("arm_charged_thrust")).is_false()
	player.call("start_lunge", Vector3.FORWARD, {"damage": 40.0, "knockback": 10.0, "strike_ticks": 13,
		"strike_speed": 0.0, "hit_radius": 1.0, "recover_ticks": 10, "tag": "estoc_charge"}, "charge")
	player.set("hub_mode", false)
	assert_bool(player.call("is_invulnerable")).is_false()
	assert_float(player.call("_return_cut_bonus")).is_equal(0.0)


# --- 5. Lame montante après un finisher qui touche ------------------------------------------------------------------

func _finisher_in_recovery(enemy_offset: Vector3) -> void:
	if enemy_offset != Vector3.ZERO:
		await _dummy(enemy_offset)
	player.set("aim_yaw", 0.0)
	player.set("aim_pitch", 0.0)
	player.set("_combo_step", 1)
	(player.get("_attack_runner") as RefCounted).set("combo_window_left", 5)
	player.call("_start_attack")
	assert_bool(player.call("_is_finisher")).is_true()
	var runner: RefCounted = player.get("_attack_runner")
	var guard := 0
	while int(runner.get("phase")) != AttackRunner.Phase.RECOVERY and guard < 120:
		await get_tree().physics_frame
		guard += 1


func test_jump_after_a_finisher_that_hits_is_a_stronger_rising_slash() -> void:
	await _finisher_in_recovery(Vector3(0, 0, -1.8))
	assert_bool(player.get("_swing_landed")).is_true()
	player.call("_do_jump")
	var rising := _hits.filter(func(h: Dictionary) -> bool: return h["tag"] == "lame_montante")
	assert_int(rising.size()).is_equal(1)
	var c: Dictionary = _combos()["jump_cancel"]
	assert_float(float(rising[0]["base"])).is_equal_approx(float(c["damage"]) * float(c["finisher_mult"]), 0.001)


func test_jump_after_a_finisher_in_the_void_is_a_plain_jump() -> void:
	await _finisher_in_recovery(Vector3.ZERO)
	assert_bool(player.get("_swing_landed")).is_false()
	player.call("_do_jump")
	assert_int(_hits.filter(func(h: Dictionary) -> bool: return h["tag"] == "lame_montante").size()).is_equal(0)
