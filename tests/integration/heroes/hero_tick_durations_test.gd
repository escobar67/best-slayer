extends GdUnitTestSuite
## Couvre : plan multijoueur E18b (durées du héros en ticks) : une recharge de N secondes dure exactement
## ceil(N × 60) ticks, sans la dérive de l'ancien compte en flottants (4,0 s duraient 241 ticks). Mêmes entrées ⇒
## mêmes ticks chez l'hôte et chez l'invité (ADR-0015, J2).

const PlayerScript := preload("res://src/gameplay/player/player.gd")
const Rng := preload("res://src/core/rng.gd")

const DT := 1.0 / 60.0

var arena: Node
var player: Node3D


func before_test() -> void:
	Rng.authority_override = -1
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player") as Node3D
	player.set_physics_process(false)   # les pas sont joués à la main, un par appel


func after_test() -> void:
	Rng.authority_override = -1
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _steps(n: int) -> void:
	for i in n:
		player.call("_physics_process", DT)


func test_cooldown_seconds_round_up_to_the_next_tick() -> void:
	# Arrange / Act / Assert : conversion pure
	var script: Script = PlayerScript
	assert_int(int(script.call("_cooldown_ticks", 0.7))).is_equal(42)
	assert_int(int(script.call("_cooldown_ticks", 4.0))).is_equal(240)
	assert_int(int(script.call("_cooldown_ticks", 0.595))).is_equal(36)
	assert_int(int(script.call("_cooldown_ticks", 0.0))).is_equal(0)


func test_skill_cooldown_of_four_seconds_ends_after_exactly_240_ticks() -> void:
	# Arrange
	player.set("_skill_cooldown_left", 4.0)
	# Act
	_steps(239)
	var before: float = player.get("_skill_cooldown_left")
	_steps(1)
	# Assert
	assert_float(before).is_greater(0.0)
	assert_float(player.get("_skill_cooldown_left")).is_equal(0.0)


func test_dash_cooldown_of_half_a_second_ends_after_exactly_30_ticks() -> void:
	# Arrange
	player.set("_dash_cooldown_left", 0.5)
	# Act
	_steps(29)
	var before: float = player.get("_dash_cooldown_left")
	_steps(1)
	# Assert
	assert_float(before).is_greater(0.0)
	assert_float(player.get("_dash_cooldown_left")).is_equal(0.0)


func test_one_second_ultimate_windup_releases_on_tick_61() -> void:
	# Arrange : 1,0 s = 60 ticks de préparation, l'ultime part quand le compte passe sous 0
	player.set("_ult_windup_left", 1.0)
	# Act
	_steps(60)
	var during: float = player.get("_ult_windup_left")
	_steps(1)
	# Assert
	assert_float(during).is_equal(0.0)
	assert_float(player.get("_ult_windup_left")).is_equal(-1.0)
