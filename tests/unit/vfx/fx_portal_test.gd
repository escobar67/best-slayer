# Portails AAA (audit AAA 2026-12-09, constat 16, retour de Juan David du 2026-12-10 : « même le portail d'apparition
# est trop primaire ») : déchirures de vague et portail de la Faille en couches (`fx_portal.gd`), flash et gerbe à chaque
# ennemi qui sort, fermeture qui se résorbe, mode photosensible, gel des particules, budget.
extends GdUnitTestSuite

const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const WaveGates := preload("res://src/gameplay/waves/wave_gates.gd")
const WaveGateMarker := preload("res://src/vfx/wave_gate_marker.gd")
const FxPortal := preload("res://src/vfx/aaa/fx_portal.gd")
const FxFreeze := preload("res://src/vfx/aaa/fx_freeze.gd")
const RiftDirector := preload("res://src/gameplay/events/rift_director.gd")

## Couches attendues d'un portail en qualité haute (rendu, particules, lumière)
const LAYERS := ["Distortion", "Rift", "Bloom", "Ground", "Suction", "Embers", "Flash", "Light"]


func before_test() -> void:
	FxFreeze.reset()


func after_test() -> void:
	FxFreeze.reset()


func _look() -> Dictionary:
	var cfg := MapCatalog.arena_cfg(GameData.get_domain("arena_waves"), GameData.get_domain("arena_maps"), "cour")
	return WaveGates.settings(cfg).get("look", {})


func _rift_look() -> Dictionary:
	return (GameData.get_domain("arena_waves")["rift"] as Dictionary).get("look", {})


func _gate() -> Node3D:
	var m: Node3D = auto_free(WaveGateMarker.new())
	add_child(m)
	m.call("setup", Vector3(0.0, 0.0, -24.0), Vector3.ZERO, Color("#c81e2e"), _look())
	return m


func _step(n: Node, seconds: float, steps := 10) -> void:
	for i in steps:
		n.call("_process", seconds / steps)


func test_wave_tear_is_a_layered_portal_not_a_single_quad() -> void:
	# Act
	var m := _gate()
	# Assert : la déchirure porte toutes ses couches, et plus l'arche, le voile ni les chevrons
	var tear := m.get_node_or_null("Tear")
	assert_object(tear).is_not_null()
	assert_bool(tear.get_script() == FxPortal).is_true()
	for layer: String in LAYERS:
		assert_object(tear.get_node_or_null(layer)).override_failure_message(layer).is_not_null()
	assert_object(m.get_node_or_null("Arch")).is_null()
	assert_object(m.get_node_or_null("Veil")).is_null()
	assert_object(m.get_node_or_null("Chevron0")).is_null()


func test_tear_opens_then_lights_the_ground_with_a_pulsing_light() -> void:
	# Arrange
	var m := _gate()
	var light := m.get_node("Tear/Light") as OmniLight3D
	# Act : annonce, ouverture complète
	m.call("announce", false)
	_step(m, float(_look()["open_time"]) + 0.2)
	m.get_node("Tear").call("_process", 0.0)
	# Assert
	assert_float(float(m.call("opening"))).is_equal_approx(1.0, 0.001)
	assert_bool(light.visible).is_true()
	assert_float(light.light_energy).is_greater(1.0)
	assert_bool(light.shadow_enabled).is_false()


func test_enemy_born_near_the_tear_plays_one_burst_and_far_or_old_enemies_none() -> void:
	# Arrange : un ennemi déjà là avant la porte, la porte ouverte
	var old: Node3D = auto_free(Node3D.new())
	old.add_to_group(&"enemy")
	add_child(old)
	old.global_position = Vector3(0.0, 0.0, -23.0)
	var m := _gate()
	var tear := m.get_node("Tear")
	m.call("announce", false)
	_step(m, 1.2)
	_step(tear, 0.3)
	assert_int(int(tear.get("bursts"))).is_equal(0)
	# Act : un ennemi naît à la porte, un autre loin d'elle
	var near: Node3D = auto_free(Node3D.new())
	near.add_to_group(&"enemy")
	add_child(near)
	near.global_position = Vector3(0.0, 0.0, -22.0)
	var far: Node3D = auto_free(Node3D.new())
	far.add_to_group(&"enemy")
	add_child(far)
	far.global_position = Vector3(0.0, 0.0, 10.0)
	_step(tear, 0.3)
	# Assert : un seul flash, pour l'ennemi né à la porte
	assert_int(int(tear.get("bursts"))).is_equal(1)
	assert_bool((tear.get_node("Burst") as GPUParticles3D).is_in_group(FxFreeze.GROUP)).is_true()


func test_photosensitive_mode_has_no_inner_lightning_and_spaces_bursts() -> void:
	# Arrange : option d'accessibilité active (autoload Feedback)
	var feedback := get_tree().root.get_node("Feedback")
	var was := bool(feedback.get("photosensitive"))
	feedback.call("set_accessibility", true, float(feedback.get("number_size")))
	var fx: Node3D = auto_free(FxPortal.new())
	fx.call("configure", (_look()["fx"] as Dictionary), Color("#c81e2e"), FxPortal.SHAPE_TEAR)
	add_child(fx)
	# Act : deux apparitions dans la même image
	fx.call("burst")
	fx.call("burst")
	feedback.call("set_accessibility", was, float(feedback.get("number_size")))
	# Assert : pas d'éclairs internes, un seul flash, éclat réduit
	var bolts: Variant = (fx.get_node("Rift") as MeshInstance3D).material_override.get_shader_parameter("bolts")
	assert_float(float(bolts)).is_equal(0.0)
	assert_int(int(fx.get("bursts"))).is_equal(1)
	assert_float(float(fx.get("_flare"))).is_less_equal(float(_look()["fx"]["photo_flash"]))


func test_closing_tear_collapses_and_frees_after_its_implosion() -> void:
	# Arrange
	var m := WaveGateMarker.new()
	add_child(m)
	m.call("setup", Vector3(0.0, 0.0, -24.0), Vector3.ZERO, Color("#c81e2e"), _look())
	m.call("announce", false)
	_step(m, 1.2)
	# Act : fermeture, la fente se résorbe en close_time puis implose
	m.call("close")
	var tear := m.get_node("Tear")
	for i in 60:
		if not is_instance_valid(m) or m.is_queued_for_deletion():
			break
		m.call("_process", 0.05)
		tear.call("_process", 0.05)
	# Assert
	assert_bool(not is_instance_valid(m) or m.is_queued_for_deletion()).is_true()
	assert_bool(bool(tear.get("_pinched"))).is_true()
	if is_instance_valid(m):
		m.free()


func test_rift_portal_is_a_vortex_that_opens_alone_and_keeps_its_flipbook() -> void:
	# Act
	var root: Node3D = auto_free(RiftDirector.portal_visual(Color("#a45cff")))
	add_child(root)
	var fx := root.get_node_or_null("PortalFx")
	# Assert
	assert_str(str(root.name)).is_equal("Voile")
	assert_object(fx).is_not_null()
	assert_int(int(fx.get("shape"))).is_equal(FxPortal.SHAPE_VORTEX)
	assert_object(root.get_node_or_null("Flipbook_rift_portal")).is_not_null()
	assert_float(float((fx.get_node("Ground") as MeshInstance3D).material_override.get_shader_parameter("rune"))).is_equal(1.0)
	_step(fx, float(_rift_look().get("open_time", 1.2)) + 0.1)
	assert_float(float(fx.get("open"))).is_equal_approx(1.0, 0.001)


func test_released_rift_portal_outlives_its_holder_then_frees_itself() -> void:
	# Arrange : le portail de la Faille posé sur son point d'intérêt, ouvert
	var host: Node3D = auto_free(Node3D.new())
	add_child(host)
	var holder := Node3D.new()
	host.add_child(holder)
	var root := RiftDirector.portal_visual(Color("#a45cff"))
	holder.add_child(root)
	var fx := root.get_node("PortalFx")
	_step(fx, 1.5)
	# Act : le point d'intérêt disparaît
	FxPortal.release(holder)
	holder.free()
	# Assert : le voile reste à sa place et se résorbe, puis se libère
	assert_bool(is_instance_valid(root)).is_true()
	assert_object(root.get_parent()).is_same(host)
	for i in 80:
		if root.is_queued_for_deletion():
			break
		fx.call("_process", 0.05)
	assert_bool(root.is_queued_for_deletion()).is_true()
	assert_float(float(fx.get("open"))).is_equal(0.0)


func test_portal_particle_budget_stays_small() -> void:
	# Arrange : 4 portes (max_count) + la Faille, en qualité haute
	var gate_fx: Dictionary = _look()["fx"]
	var rift_fx := _rift_look()
	var per_gate := int(gate_fx["suction_count"]) + int(gate_fx["embers_count"]) + int(gate_fx["burst_count"])
	var rift := int(rift_fx["suction_count"]) + int(rift_fx["embers_count"]) + int(rift_fx.get("burst_count", 0))
	# Assert : moins de 500 particules pour tous les portails à la fois (60 ennemis et leurs effets à côté)
	assert_int(per_gate * 4 + rift).is_less(500)
	assert_int(int(GameData.get_domain("arena_waves")["gates"]["max_count"])).is_equal(4)
