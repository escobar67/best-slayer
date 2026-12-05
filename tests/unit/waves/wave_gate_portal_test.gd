extends GdUnitTestSuite
## Portails bâtis des portes de vague (GDD Vagues & apparitions R9b ; 2026-12-03) : un portail de pierre permanent à
## chaque point de porte, ouverture calée sur l'arche rouge, piliers solides hors de l'ouverture, pas d'encadrement
## fantôme quand la porte s'allume dans un portail bâti.

const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const WaveGates := preload("res://src/gameplay/waves/wave_gates.gd")
const WaveGateMarker := preload("res://src/vfx/wave_gate_marker.gd")
const WaveGatePortal := preload("res://src/levels/wave_gate_portal.gd")


func _cfg(map_id: String) -> Dictionary:
	return MapCatalog.arena_cfg(GameData.get_domain("arena_waves"), GameData.get_domain("arena_maps"), map_id)


func _portal(cfg: Dictionary, pos: Vector3) -> Node3D:
	var p: Node3D = auto_free(WaveGatePortal.new())
	add_child(p)
	p.call("setup", pos, Vector3.ZERO, WaveGates.settings(cfg)["look"], cfg["gate_portals"])
	return p


## Avis extérieur du 2026-12-05 retenu par Juan David : les portails permanents laissent la place aux déchirures et aux
## dalles gravées sur toutes les cartes à portes (le script du portail reste, `gate_portals.enabled` le rallume).
func test_maps_use_tears_and_slabs_instead_of_built_portals() -> void:
	for map_id: String in ["cour", "cour_jour", "radome", "fonderie"]:
		var cfg := _cfg(map_id)
		assert_bool(WaveGates.enabled(cfg)).override_failure_message(map_id).is_true()
		assert_bool(bool(cfg["gate_portals"]["enabled"])).override_failure_message(map_id).is_false()
		assert_bool(bool(cfg["gate_slabs"]["enabled"])).override_failure_message(map_id).is_true()
		assert_str(str(WaveGates.settings(cfg)["look"]["style"])).override_failure_message(map_id).is_equal("tear")


func test_opening_frames_the_red_arch_exactly() -> void:
	# Arrange
	var look: Dictionary = WaveGates.settings(_cfg("cour"))["look"]
	var m: Dictionary = WaveGatePortal.measures(look, _cfg("cour")["gate_portals"])
	# Assert : l'arête rouge (largeur width, bande frame) est posée juste contre la pierre, sans jour ni chevauchement
	var red_outer := float(look["width"]) * 0.5 + float(look["frame"]) * 0.5
	assert_float(float(m["half"])).is_equal_approx(red_outer, 0.001)
	assert_float(float(m["top"])).is_equal_approx(float(look["height"]) + float(look["frame"]) * 0.5, 0.001)
	assert_float(float(m["pillar_x"]) - float(m["pillar_w"]) * 0.5).is_equal_approx(float(m["half"]), 0.001)


func test_pillars_are_solid_and_leave_the_opening_free() -> void:
	# Arrange
	var cfg := _cfg("cour")
	var p := _portal(cfg, Vector3(0.0, 0.0, -24.0))
	var m: Dictionary = WaveGatePortal.measures(WaveGates.settings(cfg)["look"], cfg["gate_portals"])
	var body := p.get_node("Pillars") as StaticBody3D
	# Assert : deux colliders en couche 1 (relief), chacun entièrement hors de l'ouverture
	assert_int(body.collision_layer).is_equal(1)
	assert_int(body.get_child_count()).is_equal(2)
	for shape: CollisionShape3D in body.get_children():
		var half_x := (shape.shape as BoxShape3D).size.x * 0.5
		assert_float(absf(shape.position.x) - half_x).is_greater_equal(float(m["half"]) - 0.16)
		assert_float((shape.shape as BoxShape3D).size.y).is_equal_approx(float(m["spring"]), 0.001)


func test_portal_faces_the_arena_center() -> void:
	var cfg := _cfg("cour")
	var p := _portal(cfg, Vector3(17.0, 0.0, 17.0))
	# -Z local (vers l'intérieur de l'arche) pointe vers le centre
	var forward := -p.global_transform.basis.z.normalized()   # repère mis à l'échelle (gates.look.scale)
	assert_float(forward.dot(Vector3(-1.0, 0.0, -1.0).normalized())).is_greater(0.999)
	assert_bool(p.is_in_group(&"wave_gate_portal")).is_true()
	assert_bool(p.is_in_group(&"wave_gate")).is_false()   # jamais pris pour une porte allumée (flèches du HUD)


func test_lit_gate_in_a_built_portal_has_no_ghost_stone_frame() -> void:
	# Arrange
	var look: Dictionary = (WaveGates.settings(_cfg("cour"))["look"] as Dictionary).duplicate()
	look["style"] = "arch"   # l'arche d'avant les déchirures (2026-12-05)
	var plain: Node3D = auto_free(WaveGateMarker.new())
	add_child(plain)
	plain.call("setup", Vector3(0.0, 0.0, -24.0), Vector3.ZERO, Color("#c81e2e"), look)
	look["stone_hidden"] = true
	var built: Node3D = auto_free(WaveGateMarker.new())
	add_child(built)
	built.call("setup", Vector3(0.0, 0.0, -24.0), Vector3.ZERO, Color("#c81e2e"), look)
	# Act : annonce puis fondu complet (aucune erreur sans encadrement de pierre)
	built.call("announce", false)
	built.call("_process", 1.0)
	# Assert
	assert_object(plain.get_node_or_null("Stone")).is_not_null()
	assert_object(built.get_node_or_null("Stone")).is_null()
	assert_object(built.get_node_or_null("Arch")).is_not_null()


## Avis extérieur du 2026-12-05 : le portail et la porte allumée suivent la même échelle (`gates.look.scale`), l'arête
## rouge reste donc posée dans l'ouverture.
func test_portal_and_lit_gate_share_the_gate_scale() -> void:
	var cfg := _cfg("cour")
	var look: Dictionary = (cfg["gates"]["look"] as Dictionary).duplicate()
	look["style"] = "arch"
	look["scale"] = 0.7   # réglage des portails du 2026-12-05, avant les déchirures
	var k := float(look["scale"])
	var p: Node3D = auto_free(WaveGatePortal.new())
	add_child(p)
	p.call("setup", Vector3(0.0, 0.0, -24.0), Vector3.ZERO, look, cfg["gate_portals"])
	assert_vector(p.scale).is_equal_approx(Vector3.ONE * k, Vector3.ONE * 0.001)
	var marker: Node3D = auto_free(WaveGateMarker.new())
	add_child(marker)
	marker.call("setup", Vector3(0.0, 0.0, -24.0), Vector3.ZERO, Color.RED, look)
	assert_vector(marker.scale).is_equal_approx(Vector3.ONE * k, Vector3.ONE * 0.001)
