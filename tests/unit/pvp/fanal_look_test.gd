extends GdUnitTestSuite
## Aspect du Fanal du Débordement (tour-lanterne, `fanal_look.gd`, choix de Juan David du 2026-12-17) : la flamme
## DESCEND dans la tour quand les PV baissent (lanterne à 100 %, pied de la cage aux derniers PV, éteinte à 0), la
## Faille MONTE sur la pierre avec la pression (par crans, sans va-et-vient), vitraux et pinacles cèdent avec l'usure,
## et aucun anneau plat (TorusMesh), aucune couleur réservée sur la flamme.

const GameData := preload("res://src/core/game_data.gd")
const Look := preload("res://src/gameplay/pvp/fanal_look.gd")
const Structure := preload("res://src/gameplay/pvp/fanal.gd")
const DangerPalette := preload("res://src/core/danger_palette.gd")

## Réglages d'essai indépendants des données : seules les règles d'aspect sont vérifiées.
const CFG := {"rift_min_m": 0.5, "rift_max_m": 7.2, "rift_notches": 10, "notch_hysteresis": 0.35,
	"flame_min_m": 1.25, "flame_max_m": 7.75, "flame_size": [0.55, 1.0], "gutter_below": 0.25,
	"wear_start": 0.9, "wear_full": 0.15, "smoke_at": [0.75, 0.5, 0.25], "silhouette_at": [0.75, 0.5, 0.25],
	"faille_energy": [0.4, 2.6]}
const PANES := 16
const TICK := 0.1
const SETTLE_TICKS := 80

var deb: Dictionary
var layout: Dictionary


func before_test() -> void:
	deb = GameData.get_domain("pvp")["modes"]["debordement"]
	layout = GameData.get_domain("arena_debordement")["layout"]


func _fanal(team := "bleu") -> StaticBody3D:
	var f := StaticBody3D.new()
	f.set_script(Structure)
	add_child(f)
	auto_free(f)
	f.call("setup", team, layout, deb)
	return f


func _settle(look: Node3D) -> void:
	for i in SETTLE_TICKS:
		look.call("tick", TICK)


# --- Règles pures ------------------------------------------------------------------------------------

func test_flame_height_goes_from_lantern_at_full_health_to_the_foot_at_low_health() -> void:
	assert_float(Look.flame_height(1.0, CFG)).is_equal(7.75)
	assert_float(Look.flame_height(0.5, CFG)).is_equal_approx(4.5, 0.001)
	assert_float(Look.flame_height(0.0, CFG)).is_equal(1.25)
	assert_float(Look.flame_height(1.6, CFG)).is_equal(7.75)


func test_flame_never_rises_when_health_drops() -> void:
	var prev := 99.0
	for i in 21:
		var h := Look.flame_height(1.0 - float(i) / 20.0, CFG)
		assert_float(h).is_less_equal(prev)
		prev = h


func test_flame_shrinks_and_gutters_only_at_the_last_health() -> void:
	assert_float(Look.flame_size(1.0, CFG)).is_equal(1.0)
	assert_float(Look.flame_size(0.0, CFG)).is_equal(0.55)
	assert_float(Look.gutter(0.5, CFG)).is_equal(0.0)
	assert_float(Look.gutter(0.125, CFG)).is_equal_approx(0.5, 0.001)
	assert_float(Look.gutter(0.0, CFG)).is_equal(1.0)


func test_rift_climbs_from_the_base_to_the_lantern_with_pressure() -> void:
	assert_float(Look.rift_height(0.0, CFG)).is_equal(0.5)
	assert_float(Look.rift_height(0.5, CFG)).is_equal_approx(3.85, 0.001)
	assert_float(Look.rift_height(1.0, CFG)).is_equal(7.2)
	assert_float(Look.rift_height(1.8, CFG)).is_equal(7.2)


func test_rift_notch_rises_at_once_and_only_drops_past_the_hysteresis() -> void:
	assert_int(Look.notch_for(0.52, 4, CFG)).is_equal(5)
	assert_int(Look.notch_for(0.48, 5, CFG)).is_equal(5)
	assert_int(Look.notch_for(0.44, 5, CFG)).is_equal(4)
	assert_int(Look.notch_for(0.0, 7, CFG)).is_equal(0)


func test_wear_breaks_panes_smoke_and_silhouette_at_each_threshold() -> void:
	assert_int(Look.torn_panes(1.0, PANES, CFG)).is_equal(0)
	assert_int(Look.torn_panes(0.4, PANES, CFG)).is_equal(11)
	assert_int(Look.torn_panes(0.0, PANES, CFG)).is_equal(PANES)
	assert_int(Look.smoke_level(1.0, CFG)).is_equal(0)
	assert_int(Look.smoke_level(0.4, CFG)).is_equal(2)
	assert_int(Look.silhouette_stage(0.6, CFG)).is_equal(1)
	assert_int(Look.silhouette_stage(0.2, CFG)).is_equal(3)


func test_rune_tablets_light_at_each_quarter_of_the_rift() -> void:
	assert_int(Look.gauge_lit(0.5, CFG)).is_equal(0)
	assert_int(Look.gauge_lit(2.175, CFG)).is_equal(1)
	assert_int(Look.gauge_lit(3.85, CFG)).is_equal(2)
	assert_int(Look.gauge_lit(7.2, CFG)).is_equal(4)
	assert_bool(Look.is_overflowing(0.99)).is_false()
	assert_bool(Look.is_overflowing(1.0)).is_true()


# --- Données -----------------------------------------------------------------------------------------

func test_data_reads_from_afar_and_points_to_the_model() -> void:
	var cfg: Dictionary = deb["fanal_look"]
	assert_bool(ResourceLoader.exists(str(cfg["model"]))).is_true()
	# la flamme parcourt plus de 5 m entre 100 % et les derniers PV : sa hauteur suffit à lire les PV de loin
	assert_float(Look.flame_height(1.0, cfg) - Look.flame_height(0.05, cfg)).is_greater_equal(5.0)
	assert_float(Look.rift_height(1.0, cfg) - Look.rift_height(0.0, cfg)).is_greater_equal(5.0)


func test_flame_uses_no_reserved_gameplay_colour() -> void:
	var cfg: Dictionary = deb["fanal_look"]
	for key: String in ["flame_core", "flame_edge", "flame_light_color"]:
		var c := Color(str(cfg[key]))
		# flamme de veille pâle : saturation basse, donc ni orange de feu, ni or de récompense, ni violet de Faille
		assert_float(c.s).override_failure_message("%s trop saturée" % key).is_less(0.3)
	var fire := DangerPalette.role_color("fire", "none")
	assert_float(Color(str(cfg["flame_core"])).s).is_less(fire.s * 0.5)


# --- Scène -------------------------------------------------------------------------------------------

func test_model_has_the_named_parts_for_animation() -> void:
	var look: Node3D = _fanal().get("look")
	assert_object(look).is_not_null()
	assert_int((look.get("panes") as Array).size()).is_equal(PANES)
	for path: String in ["Fixe/tour", "Fixe/Tete/lanterne", "Fixe/Tete/fleche", "Fixe/nacelle", "Fixe/contrefort_0",
			"Fixe/pinacle_0", "Fixe/contrefort_0/jauge_0_0", "Fixe/gravats", "Flamme", "LueurFlamme", "LueurFaille"]:
		assert_object(look.get_node_or_null(path)).override_failure_message("pièce absente : " + path).is_not_null()


func test_tower_is_tall_under_the_triangle_budget() -> void:
	var look: Node3D = _fanal().get("look")
	var top := 0.0
	var tris := 0
	for mi: MeshInstance3D in (look.get_node("Fixe") as Node3D).find_children("*", "MeshInstance3D", true, false):
		for s in mi.mesh.get_surface_count():
			tris += (mi.mesh.surface_get_arrays(s)[Mesh.ARRAY_INDEX] as PackedInt32Array).size() / 3
		# hauteur réelle au-dessus du pied (tête et échelle du look comprises)
		var rel := look.get_parent_node_3d().global_transform.affine_inverse() * mi.global_transform
		top = maxf(top, (rel * mi.mesh.get_aabb()).end.y)
	assert_float(top).is_greater_equal(13.0)
	assert_int(tris).is_less(60000)


func test_flame_descends_in_the_tower_when_health_drops() -> void:
	var f := _fanal()
	var look: Node3D = f.get("look")
	_settle(look)
	var full := float(look.call("flame_y"))
	f.set("health", float(f.get("max_health")) * 0.3)
	f.call("_process", TICK)
	_settle(look)
	var low := float(look.call("flame_y"))
	var cfg: Dictionary = deb["fanal_look"]
	assert_float(full).is_equal_approx(float(cfg["flame_max_m"]), 0.01)
	assert_float(low).is_equal_approx(Look.flame_height(0.3, cfg), 0.01)
	# la nacelle et la flamme suivent dans la scène
	assert_float((look.get_node("Fixe/nacelle") as Node3D).position.y).is_equal_approx(low, 0.01)
	assert_float((look.get_node("Flamme") as Node3D).position.y).is_between(low, low + 0.2)
	assert_bool(bool(look.call("is_lit"))).is_true()


func test_rift_climbs_the_tower_with_pressure_in_the_scene() -> void:
	var f := _fanal()
	var look: Node3D = f.get("look")
	var cfg: Dictionary = deb["fanal_look"]
	f.call("set_pressure", 0.0)
	_settle(look)
	var low := float(look.call("rift_y"))
	f.call("set_pressure", 1.3)
	_settle(look)
	var high := float(look.call("rift_y"))
	assert_float(low).is_equal_approx(float(cfg["rift_min_m"]), 0.01)
	assert_float(high).is_equal_approx(float(cfg["rift_max_m"]), 0.01)
	var stone := look.call("_material", "pierre") as ShaderMaterial
	assert_float(float(stone.get_shader_parameter("rift_height"))).is_equal_approx(high, 0.01)


func test_panes_break_with_wear_and_repair_restores_them() -> void:
	var f := _fanal()
	var look: Node3D = f.get("look")
	# les vitraux ne cèdent qu'aux derniers PV (`wear_start`, juge du 2026-12-18 : pas de vitre tombée à 40 %)
	f.set("health", float(f.get("max_health")) * 0.2)
	f.call("_process", TICK)
	_settle(look)
	assert_int(int(look.get("torn"))).is_equal(Look.torn_panes(0.2, PANES, deb["fanal_look"]))
	assert_int(Look.torn_panes(0.4, PANES, deb["fanal_look"])).is_equal(0)
	assert_bool(bool(look.call("is_pane_torn", 0))).is_true()
	assert_bool(bool(look.call("is_pane_torn", PANES - 1))).is_false()
	f.set("health", float(f.get("max_health")))
	f.call("_process", TICK)
	_settle(look)
	assert_int(int(look.get("torn"))).is_equal(0)
	for p: Node3D in look.get("panes"):
		assert_bool(p.visible).is_true()


func test_pinnacles_break_and_the_spire_leans_at_low_health() -> void:
	var look: Node3D = _fanal().get("look")
	var pin := look.get_node("Fixe/pinacle_1") as Node3D
	var pin_rest := pin.transform
	var spire := look.get_node("Fixe/Tete/fleche") as Node3D
	var spire_rest := spire.transform
	look.call("set_health_ratio", 0.6, true)
	_settle(look)
	assert_bool(pin.transform.is_equal_approx(pin_rest)).is_false()
	assert_bool(spire.transform.is_equal_approx(spire_rest)).is_true()
	look.call("set_health_ratio", 0.2, true)
	_settle(look)
	assert_bool(spire.transform.basis.is_equal_approx(spire_rest.basis)).is_false()


func test_dead_fanal_puts_its_flame_out_and_drops_its_spire() -> void:
	var f := _fanal()
	var look: Node3D = f.get("look")
	f.call("lose", float(f.get("max_health")) * 2.0, 9999.0)
	f.call("_process", TICK)
	_settle(look)
	assert_bool(bool(f.get("is_dead"))).is_true()
	assert_bool(bool(look.get("collapsed"))).is_true()
	assert_bool(bool(look.call("is_lit"))).is_false()
	assert_bool((look.get_node("LueurFlamme") as OmniLight3D).visible).is_false()
	var spire := look.get_node("Fixe/Tete/fleche") as Node3D
	assert_float(rad_to_deg(spire.basis.y.angle_to(Vector3.UP))).is_greater_equal(20.0)
	assert_bool((look.get_node("ColonneFumee") as CPUParticles3D).emitting).is_true()


func test_fallen_spire_lies_on_its_side_on_the_ground_away_from_the_tower() -> void:
	# Arrange (juge v2 : la flèche plantée à moitié dans les dalles se lisait en éventail de tiges)
	var cfg: Dictionary = deb["fanal_look"]
	var rest: Dictionary = cfg["collapse_spire_rest"]
	# Act
	var xf := Look.fallen_spire_xf(cfg)
	# Assert : base posée (au-dessus du sol, sous son rayon), loin du pied, axe presque couché
	assert_float(xf.origin.y).is_between(0.0, float(rest["base_r_m"]))
	assert_float(Vector2(xf.origin.x, xf.origin.z).length()).is_equal_approx(float(rest["dist_m"]), 0.01)
	var rise := rad_to_deg(asin(clampf(xf.basis.y.normalized().y, -1.0, 1.0)))
	assert_float(rise).is_equal_approx(float(rest["rise_deg"]), 0.5)


func test_dead_fanal_leaves_rubble_and_grounded_pinnacles() -> void:
	# Arrange
	var f := _fanal()
	var look: Node3D = f.get("look")
	# Act
	look.call("collapse", true)
	_settle(look)
	# Assert : éboulis visibles ; pinacles à terre, plus en l'air (juge v2 : bloc flottant à 1,5 m)
	var rubble := look.find_children("Eboulis_*", "MeshInstance3D", false, false)
	assert_int(rubble.size()).is_equal((deb["fanal_look"]["collapse_rubble"] as Array).size())
	for r: Node in rubble:
		assert_bool((r as Node3D).visible).is_true()
	for i in 3:
		var pin := look.get_node("Fixe/pinacle_%d" % i) as Node3D
		assert_float(pin.position.y).override_failure_message("pinacle %d en l'air" % i).is_less(0.6)


func test_dead_fanal_breaks_its_shaft_and_the_lantern_sinks_onto_it() -> void:
	# Arrange (juge v7 : à 0 PV la tour restait debout à 90 %)
	var f := _fanal()
	var look: Node3D = f.get("look")
	var c: Dictionary = deb["fanal_look"]
	var tower := look.get_node("Fixe/tour") as MeshInstance3D
	var mat := tower.get_surface_override_material(0) as ShaderMaterial
	_settle(look)
	var alive_cut := float(mat.get_shader_parameter("ruin_cut"))
	var head := look.get_node("Fixe/Tete") as Node3D
	var head_y := head.position.y
	# Act
	look.call("collapse", true)
	_settle(look)
	# Assert : le fût seul est rompu à collapse_ruin_m[1] ; la lanterne garde sa matière entière et s'affaisse
	assert_float(alive_cut).is_greater(100.0)
	assert_float(float(mat.get_shader_parameter("ruin_cut"))).is_equal_approx(float(c["collapse_ruin_m"][1]), 0.01)
	var shared := (look.get("_mats") as Dictionary)["pierre"] as ShaderMaterial
	var shared_cut: Variant = shared.get_shader_parameter("ruin_cut")
	assert_bool(shared_cut == null or float(shared_cut) > 100.0).is_true()
	assert_float(head_y - head.position.y).is_equal_approx(float(c["collapse_head_drop_m"]), 0.01)


func test_dead_fanal_soots_only_its_lantern_head() -> void:
	# Arrange (juge v10 : la tête tombée restait pâle, on la lisait encore allumée)
	var f := _fanal()
	var look: Node3D = f.get("look")
	var c: Dictionary = deb["fanal_look"]
	var lantern := look.get_node("Fixe/Tete/lanterne") as MeshInstance3D
	var head_mat := lantern.get_surface_override_material(0) as ShaderMaterial
	var base := look.get_node("Fixe/tour") as MeshInstance3D
	var base_mat := base.get_surface_override_material(0) as ShaderMaterial
	_settle(look)
	var alive: Variant = head_mat.get_shader_parameter("soot")
	# Act
	look.call("collapse", true)
	_settle(look)
	# Assert : suie pleine sur la tête seule, le fût et le socle restent propres
	assert_bool(alive == null or float(alive) < 0.01).is_true()
	assert_float(float(head_mat.get_shader_parameter("soot"))).is_equal_approx(float(c["collapse_soot"]), 0.01)
	var base_soot: Variant = base_mat.get_shader_parameter("soot")
	assert_bool(base_soot == null or float(base_soot) < 0.01).is_true()


func test_spire_panels_are_slate_while_its_rafters_stay_stone() -> void:
	# Arrange (juge v11 : tombée, la flèche se lisait en dalle de pierre)
	var look: Node3D = _fanal().get("look")
	var c: Dictionary = deb["fanal_look"]
	# Act
	var pans := look.get_node("Fixe/Tete/fleche/Pans") as MeshInstance3D
	var m := pans.material_override as ShaderMaterial
	# Assert
	var key := str(c["spire_shell"]["material"])
	var tex := str(c["materials"][key]["tex"])
	assert_str((m.get_shader_parameter("albedo_tex") as Texture2D).resource_path).contains(tex)
	assert_bool(m != (look.get("_mats") as Dictionary)["pierre_fleche"]).is_true()


func test_both_teams_get_the_same_tower_facing_the_centre() -> void:
	var lr: Node3D = _fanal("rouge").get("look")
	var lb: Node3D = _fanal("bleu").get("look")
	assert_float((lr.basis * Vector3.BACK).normalized().x).is_equal_approx(1.0, 0.001)
	assert_float((lb.basis * Vector3.BACK).normalized().x).is_equal_approx(-1.0, 0.001)
	# même échelle des deux côtés (tour agrandie par look_scale)
	assert_bool(lr.basis.get_scale().is_equal_approx(lb.basis.get_scale())).is_true()
	assert_int((lr.get("panes") as Array).size()).is_equal((lb.get("panes") as Array).size())


func test_no_torus_and_no_plain_material_in_the_fanal() -> void:
	var f := _fanal()
	for mi: MeshInstance3D in f.find_children("*", "MeshInstance3D", true, false):
		assert_bool(mi.mesh is TorusMesh).is_false()
		assert_bool(mi.material_override is StandardMaterial3D).is_false()
	for path: String in ["res://src/gameplay/pvp/fanal.gd", "res://src/gameplay/pvp/fanal_look.gd"]:
		assert_bool(FileAccess.get_file_as_string(path).contains("TorusMesh")).is_false()


func test_smoke_is_lit_grey_never_black() -> void:
	var look: Node3D = _fanal().get("look")
	look.call("set_health_ratio", 0.4, true)
	_settle(look)
	var column := look.get_node("ColonneFumee") as CPUParticles3D
	assert_bool(column.emitting).is_true()
	var mat := (column.mesh as QuadMesh).material as StandardMaterial3D
	assert_int(mat.shading_mode).is_equal(BaseMaterial3D.SHADING_MODE_PER_PIXEL)
	assert_bool(mat.normal_enabled).is_true()
	assert_bool(mat.vertex_color_is_srgb).is_true()
	var lum := func(c: Color) -> float: return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b
	var young: float = lum.call(column.color_ramp.sample(0.15))
	var old: float = lum.call(column.color_ramp.sample(0.9))
	assert_float(young).is_greater(0.12)
	assert_float(old).is_greater(young)
	assert_float(old).is_less(0.6)


func test_billow_image_is_soft_and_empty_at_the_border() -> void:
	var img: Image = Look.billow_image(64)
	assert_float(img.get_pixel(0, 0).a).is_equal(0.0)
	assert_float(img.get_pixel(32, 32).a).is_greater(0.3)


func test_collision_is_unchanged_by_the_new_look() -> void:
	var f := _fanal()
	var base := f.get_node("Couronne") as CollisionShape3D
	assert_float((base.shape as CylinderShape3D).radius).is_equal_approx(float(layout["fanal_radius"]), 0.001)
	assert_int(f.find_children("Etrier*", "CollisionShape3D", true, false).size()).is_equal(
		(layout["fanal_stirrups"]["angles_deg"] as Array).size())
	assert_int(f.collision_layer).is_equal(1 | 4)
