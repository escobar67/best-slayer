extends GdUnitTestSuite
## Option « Plafond de dégâts » : au plus 40 % des PV max perdus par seconde, invulnérabilité courte ; sans l'option, rien ne change.

const Arena := preload("res://src/levels/arena/arena.tscn")

var arena: Node
var player: Node
var saved := false


func before_test() -> void:
	saved = bool(Settings.gameplay.get("damage_cap", false))
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player")


func after_test() -> void:
	Settings.gameplay["damage_cap"] = saved
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_cap_limits_the_loss_per_second_when_enabled() -> void:
	# Arrange
	Settings.gameplay["damage_cap"] = true
	var hurt: RefCounted = player.get("_hurt_part") if player.get("_hurt_part") != null else null
	assert_object(hurt).is_not_null()
	var max_hp := float(player.get("max_health"))
	# Act : trois gros coups dans la même seconde
	var total := 0.0
	for i in 3:
		total += float(hurt.call("capped_damage", max_hp * 0.3, false))
	# Assert : 40 % au plus
	assert_float(total).is_less_equal(max_hp * 0.4 + 0.01)
	assert_int(int(hurt.call("iframes_ticks"))).is_equal(12)


func test_disabled_option_leaves_damage_and_iframes_alone() -> void:
	Settings.gameplay["damage_cap"] = false
	var hurt: RefCounted = player.get("_hurt_part")
	assert_float(float(hurt.call("capped_damage", 55.0, false))).is_equal(55.0)
	assert_int(int(hurt.call("iframes_ticks"))).is_equal(int(player.get("hurt_iframes_ticks")))
