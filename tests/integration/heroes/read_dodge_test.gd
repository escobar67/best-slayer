extends GdUnitTestSuite
## Couvre : esquive au dernier moment (hero_controller.json > read_dodge, 2026-12-02). Un vrai coup ennemi évité
## pendant le dash recharge le dash (plancher respecté), renforce le prochain coup du héros une seule fois, et n'est
## compté qu'une fois par dash. Passe par le vrai point d'entrée des dégâts (`Combat.apply`).

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const GameData := preload("res://src/core/game_data.gd")

const DT := 1.0 / 60.0

var arena: Node
var player: Node3D
var reads := 0


func before_test() -> void:
	Rng.authority_override = 1
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player") as Node3D
	player.set_physics_process(false)   # les pas sont joués à la main
	reads = 0
	player.connect("read_dodge", func() -> void: reads += 1)


func after_test() -> void:
	Rng.authority_override = -1
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _steps(n: int) -> void:
	for i in n:
		player.call("_physics_process", DT)


func _cfg() -> Dictionary:
	return GameData.get_domain("hero_controller").get("read_dodge", {})


func _enemy_hit(soft := false) -> int:
	return Combat.hit(player, 25.0, player.global_position + Vector3(0.0, 0.0, -1.5), 6.0,
		{"team": "enemy", "soft": soft, "tag": "test"})


func test_hit_evaded_during_dash_recharges_the_dash_and_empowers_the_next_hit() -> void:
	# Arrange
	player.call("_start_dash", Vector3.FORWARD)
	_steps(2)
	var hp: float = player.get("health")
	var before: float = player.get("_dash_cooldown_left")
	var dash_left := float(player.get("_dash_ticks_left")) / 60.0
	var floor_extra := float(GameData.get_domain("hero_controller")["dash"]["cooldown_min_extra_seconds"])
	# Act
	var dealt := _enemy_hit()
	# Assert
	assert_int(dealt).is_equal(0)
	assert_float(player.get("health")).is_equal(hp)
	assert_int(reads).is_equal(1)
	var after: float = player.get("_dash_cooldown_left")
	assert_float(after).is_less(before)
	assert_float(after).is_greater_equal(dash_left + floor_extra - 0.0001)
	assert_bool(player.call("is_read_empowered")).is_true()
	var opts: Dictionary = player.call("_hero_opts")
	var expected := float(player.call("damage_multiplier")) * (1.0 + float(_cfg()["damage_bonus"]))
	assert_float(float(opts["damage_stat"])).is_equal_approx(expected, 0.0001)


func test_only_one_read_per_dash() -> void:
	player.call("_start_dash", Vector3.FORWARD)
	_steps(1)
	_enemy_hit()
	player.set("_dash_cooldown_left", 0.6)
	_enemy_hit()
	assert_int(reads).is_equal(1)
	assert_float(player.get("_dash_cooldown_left")).is_equal_approx(0.6, 0.02)


func test_soft_zone_tick_during_dash_is_not_read() -> void:
	player.call("_start_dash", Vector3.FORWARD)
	_steps(1)
	_enemy_hit(true)
	assert_int(reads).is_equal(0)
	assert_bool(player.call("is_read_empowered")).is_false()


func test_hit_outside_the_dash_lands_and_is_not_read() -> void:
	var hp: float = player.get("health")
	assert_int(_enemy_hit()).is_greater(0)
	assert_float(player.get("health")).is_less(hp)
	assert_int(reads).is_equal(0)


func test_empowered_hit_is_spent_the_tick_after_it_lands() -> void:
	# Arrange
	player.call("_start_dash", Vector3.FORWARD)
	_steps(1)
	_enemy_hit()
	var packet: RefCounted = DamagePacket.make(10.0, Vector3.ZERO)
	packet.source = player
	packet.team = "hero"
	packet.empowered = true
	var target := Node3D.new()
	add_child(target)
	# Act : le coup renforcé touche, le bonus vaut encore pour les autres cibles du même tick
	Combat.events().hit_landed.emit(packet, target)
	var same_tick: bool = player.call("is_read_empowered")
	_steps(1)
	# Assert
	assert_bool(same_tick).is_true()
	assert_bool(player.call("is_read_empowered")).is_false()
	target.queue_free()


func test_empowerment_expires_without_a_hit() -> void:
	player.call("_start_dash", Vector3.FORWARD)
	_steps(1)
	_enemy_hit()
	_steps(int(ceil(float(_cfg()["empowered_seconds"]) * 60.0)) + 1)
	assert_bool(player.call("is_read_empowered")).is_false()


## Audit 2026-12-04 point 24 : un coup du héros qui ne porte pas le bonus (`empowered` faux) ne dépense pas
## l'esquive lue ; le prochain vrai coup renforcé en profite encore.
func test_hit_without_empowered_flag_does_not_spend_the_read() -> void:
	# Arrange
	player.call("_start_dash", Vector3.FORWARD)
	_steps(1)
	_enemy_hit()
	var packet: RefCounted = DamagePacket.make(10.0, Vector3.ZERO)
	packet.source = player
	packet.team = "hero"
	var target := Node3D.new()
	add_child(target)
	# Act
	Combat.events().hit_landed.emit(packet, target)
	_steps(1)
	# Assert
	assert_bool(player.call("is_read_empowered")).is_true()
	target.queue_free()
