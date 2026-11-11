extends GdUnitTestSuite
## HUD de combat dans l'arène (GDD HUD de combat) : disposition, touches, zone de vague / boss.

const Rng := preload("res://src/core/rng.gd")

var arena: Node
var wm: Node
var hud: CanvasLayer
var player: Node3D


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager")
	hud = arena.get_node("HUD") as CanvasLayer
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _extra() -> Control:
	var script := load("res://src/ui/hud_extra.gd")
	for n in arena.find_children("*", "Control", true, false):
		if n.get_script() == script:
			return n as Control
	return null


## Story hud-001 (CA-01, CA-05) : trois icônes en bas avec la touche de leur action.
func test_ability_icons_show_bound_keys() -> void:
	# Arrange
	var icons: Dictionary = hud.get("icons")
	# Act : rien — état initial
	# Assert
	assert_int(icons.size()).is_equal(3)
	var settings := get_node_or_null("/root/Settings")
	var expected := str(settings.call("binding_label", "ultimate", "kb"))
	assert_str(str((icons["ult"] as Control).call("key_text"))).is_equal("[%s]" % expected)
	assert_bool((icons["ult"] as Control).visible).is_true()


## Story hud-001 (CA-05) : remappage de l'ultime sur F → l'icône indique F.
func test_ult_icon_follows_remapping() -> void:
	# Arrange
	var settings := get_node("/root/Settings")
	var before: Dictionary = (settings.get("bindings") as Dictionary)["ultimate"]["kb"]
	var saved_path: String = settings.get("save_path")
	settings.set("save_path", "user://test_hud_remap_settings.cfg")  # ne touche pas aux réglages du joueur
	# Act
	settings.call("rebind", "ultimate", {"t": "key", "c": KEY_F})
	await get_tree().process_frame
	# Assert
	var icons: Dictionary = hud.get("icons")
	assert_str(str((icons["ult"] as Control).call("key_text"))).is_equal("[F]")
	settings.call("rebind", "ultimate", before)
	settings.set("save_path", saved_path)


## Story hud-001 (CA-04) : lame lancée → icône barrée et pleine.
func test_skill_icon_is_barred_while_blade_in_flight() -> void:
	# Arrange
	player.set("_skill_cooldown_left", 0.0)
	# Act
	player.call("_use_skill")
	await get_tree().process_frame
	await get_tree().process_frame
	assert_bool(bool(player.call("is_skill_in_flight"))).is_true()
	# Assert
	var icon: Control = (hud.get("icons") as Dictionary)["skill"]
	assert_bool(bool(icon.get("barred"))).is_true()
	assert_float(float(icon.get("fill"))).is_equal(1.0)


## Story hud-002 : temps restant de vague en lecture seule, -1 hors vague.
func test_wave_time_left_only_during_waves() -> void:
	assert_float(float(wm.call("wave_time_left"))).is_equal(-1.0)  # préparation
	wm.call("_start_next_wave")
	await get_tree().physics_frame
	var left := float(wm.call("wave_time_left"))
	assert_float(left).is_greater(0.0)
	assert_float(left).is_less_equal(float((wm.get("cfg") as Dictionary).get("wave_duration", 65.0)))


## Story hud-002 (CA-07) : la barre de boss remplace la zone de vague, puis la vague revient à sa mort.
func test_boss_bar_replaces_wave_zone() -> void:
	# Arrange
	var extra := _extra()
	wm.set("_boss_is_final", false)
	# Act
	wm.call("_spawn_boss", "contremaitre", 1.0, 1.0, 1)
	await get_tree().physics_frame
	# Assert
	assert_bool((extra.get("_boss_box") as Control).visible).is_true()
	assert_bool((hud.get("wave_label") as Control).visible).is_false()
	assert_bool((extra.get("_clock") as Control).visible).is_false()
	(wm.get("boss") as Node).call("_die", true)
	await get_tree().physics_frame
	assert_bool((hud.get("wave_label") as Control).visible).is_true()
