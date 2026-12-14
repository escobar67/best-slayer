extends GdUnitTestSuite
## HUD de combat dans l'arène (GDD HUD de combat) : disposition, touches, zone de vague / boss.

const Rng := preload("res://src/core/rng.gd")
const GameData_ := preload("res://src/core/game_data.gd")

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
	# HUD v3 « fer forgé » : la touche est dans un cabochon, sans crochets
	var forged := bool((icons["ult"] as Control).get("forged"))
	assert_str(str((icons["ult"] as Control).call("key_text"))).is_equal(expected if forged else "[%s]" % expected)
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
	var forged := bool((icons["ult"] as Control).get("forged"))
	assert_str(str((icons["ult"] as Control).call("key_text"))).is_equal("F" if forged else "[F]")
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


## Story hud-003 (CA-03) : à 25 % la barre est rouge et le bord pulse ; la vie perdue reste en blanc puis fond.
func test_low_health_shows_red_bar_edge_alert_and_trail() -> void:
	# Arrange
	var m := float(player.get("max_health"))
	# Act
	player.emit_signal("health_changed", m * 0.25, m)
	await get_tree().process_frame
	# Assert
	var alerts: Control = hud.get("alerts")
	assert_bool(bool(alerts.get("active"))).is_true()
	assert_float(float(hud.get("trail_ratio"))).is_greater(0.25)
	# Act : la traînée fond (maintien 0,15 s + fonte 0,4 s)
	await get_tree().create_timer(0.8).timeout
	# Assert
	assert_float(float(hud.get("trail_ratio"))).is_equal_approx(0.25, 0.01)
	player.emit_signal("health_changed", m * 0.8, m)
	assert_bool(bool(alerts.get("active"))).is_false()


## Story hud-003 : recharge prête → un seul flash.
func test_ability_ready_flashes_once() -> void:
	# Arrange
	var flashes: Dictionary = hud.get("_flash_age")
	# Act
	hud.call("_apply_icon", "dash", {"fill": 0.5, "barred": false, "ready": false})
	hud.call("_apply_icon", "dash", {"fill": 1.0, "barred": false, "ready": true})
	# Assert
	assert_bool(flashes.has("dash")).is_true()
	flashes.erase("dash")
	hud.call("_apply_icon", "dash", {"fill": 1.0, "barred": false, "ready": true})
	assert_bool(flashes.has("dash")).is_false()


## Demande de Juan David (2026-11-26) : pendant le K.O., la barre de compétences (icônes et nom de la compétence)
## s'efface en fondu pour ne pas masquer le corps filmé par la caméra de mort ; elle revient à la réapparition.
func test_ko_fades_the_skill_bar_out_then_back_on_respawn() -> void:
	# Arrange
	var row: Control = hud.get_node("HudRoot/Abilities") if hud.has_node("HudRoot/Abilities") else hud.find_child("Abilities", true, false)
	var label: Control = hud.get("skill_label")
	var cfg: Dictionary = GameData_.get_domain("hud").get("ko_skill_bar", {})
	assert_dict(cfg).is_not_empty()
	# Act : mort
	player.emit_signal("died")
	await get_tree().create_timer(float(cfg["fade_out_s"]) + 0.1).timeout   # le fondu suit le temps, pas les images
	# Assert : effacée (et sans clic possible)
	assert_float(row.modulate.a).is_equal_approx(0.0, 0.01)
	assert_float(label.modulate.a).is_equal_approx(0.0, 0.01)
	# Act : réapparition
	player.emit_signal("respawned")
	await get_tree().create_timer(float(cfg["fade_in_s"]) + 0.1).timeout
	# Assert : de retour
	assert_float(row.modulate.a).is_equal_approx(1.0, 0.01)
	assert_float(label.modulate.a).is_equal_approx(1.0, 0.01)


## Audit du 2026-12-04, point 39 : le HUD chiffre les recharges (secondes entières au-delà d'1 s) et la charge de
## l'ultime (pourcentage), et ne montre plus de chiffre quand l'ultime est plein.
func test_cooldowns_show_seconds_and_ult_shows_percent() -> void:
	var icons: Dictionary = hud.get("icons")
	var dash := (icons["dash"] as Control).get("_count_label") as Label
	var ult := (icons["ult"] as Control).get("_count_label") as Label
	# Recharge du dash à 3,2 s
	player.set("_dash_cooldown_left", 3.2)
	await get_tree().process_frame
	await get_tree().process_frame
	assert_str(dash.text).is_equal("4")
	player.set("_dash_cooldown_left", 0.6)
	await get_tree().process_frame
	await get_tree().process_frame
	assert_str(dash.text).is_empty()
	# Ultime à moitié puis plein
	var max_v := float(player.call("ult_max"))
	player.set("ult_charge", 0.0)
	player.call("add_ult_charge", max_v * 0.5)
	await get_tree().process_frame
	await get_tree().process_frame
	assert_str(ult.text).is_equal("50 %")
	player.call("add_ult_charge", max_v)
	await get_tree().process_frame
	await get_tree().process_frame
	assert_str(ult.text).is_empty()
	assert_bool(bool((icons["ult"] as Control).call("has_full_halo"))).is_true()
