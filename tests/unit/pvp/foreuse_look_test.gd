extends GdUnitTestSuite
## Aspect de la Foreuse du Débordement (Story PVP-LOT3, carottier « La Remontée », `foreuse_look.gd`) : la carotte
## monte avec la pression (hauteur mini à pression 0, maxi au débordement, par crans, sans va-et-vient), l'usure de la
## coque suit les PV (plaques arrachées, fumée), l'effondrement à 0 PV, et aucun anneau plat (TorusMesh).

const GameData := preload("res://src/core/game_data.gd")
const Look := preload("res://src/gameplay/pvp/foreuse_look.gd")
const Foreuse := preload("res://src/gameplay/pvp/foreuse.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")

## Réglages d'essai indépendants des données : seules les règles d'aspect sont vérifiées.
const CFG := {"core_min_m": 1.0, "core_max_m": 6.0, "core_notches": 10, "notch_hysteresis": 0.35, "notch_rise_s": 0.3,
	"spin_idle_tps": 0.04, "spin_max_tps": 0.22, "wear_start": 0.9, "wear_full": 0.15, "smoke_at": [0.7, 0.4, 0.2],
	"faille_energy": [0.35, 3.0]}
const PLATES := 24
const TICK := 0.1
const SETTLE_TICKS := 60

var deb: Dictionary
var layout: Dictionary


func before_test() -> void:
	deb = GameData.get_domain("pvp")["modes"]["debordement"]
	layout = GameData.get_domain("arena_debordement")["layout"]


func _foreuse(team := "bleu") -> StaticBody3D:
	var f := StaticBody3D.new()
	f.set_script(Foreuse)
	add_child(f)
	auto_free(f)
	f.call("setup", team, layout, deb)
	return f


func _settle(look: Node3D) -> void:
	for i in SETTLE_TICKS:
		look.call("tick", TICK)


func test_core_height_goes_from_min_at_zero_pressure_to_max_at_overflow() -> void:
	assert_float(Look.core_height(0.0, CFG)).is_equal(1.0)
	assert_float(Look.core_height(0.5, CFG)).is_equal_approx(3.5, 0.001)
	assert_float(Look.core_height(1.0, CFG)).is_equal(6.0)
	assert_float(Look.core_height(1.8, CFG)).is_equal(6.0)   # au-delà du seuil : plafonnée


func test_core_height_never_decreases_when_pressure_rises() -> void:
	var prev := 0.0
	for i in 41:
		var h := Look.core_height(float(i) / 40.0, CFG)
		assert_float(h).is_greater_equal(prev)
		prev = h


func test_notch_rises_at_once_and_only_drops_past_the_hysteresis() -> void:
	assert_int(Look.notch_for(0.52, 4, CFG)).is_equal(5)
	assert_int(Look.notch_for(0.48, 5, CFG)).is_equal(5)   # juste sous le cran : il tient
	assert_int(Look.notch_for(0.44, 5, CFG)).is_equal(4)
	assert_int(Look.notch_for(0.0, 7, CFG)).is_equal(0)


func test_spin_is_faster_under_pressure() -> void:
	assert_float(Look.spin_tps(0.0, CFG)).is_equal(0.04)
	assert_float(Look.spin_tps(1.0, CFG)).is_equal(0.22)
	assert_float(Look.spin_tps(0.5, CFG)).is_between(0.04, 0.22)


func test_wear_and_torn_plates_follow_health() -> void:
	assert_float(Look.wear(1.0, CFG)).is_equal(0.0)
	assert_float(Look.wear(0.0, CFG)).is_equal(1.0)
	assert_int(Look.torn_plates(1.0, PLATES, CFG)).is_equal(0)
	assert_int(Look.torn_plates(0.4, PLATES, CFG)).is_equal(16)
	assert_int(Look.torn_plates(0.0, PLATES, CFG)).is_equal(PLATES)
	var prev := 0
	for i in 21:
		var n := Look.torn_plates(1.0 - float(i) / 20.0, PLATES, CFG)
		assert_int(n).is_greater_equal(prev)
		prev = n


func test_smoke_sources_light_up_at_each_health_threshold() -> void:
	assert_int(Look.smoke_level(1.0, CFG)).is_equal(0)
	assert_int(Look.smoke_level(0.65, CFG)).is_equal(1)
	assert_int(Look.smoke_level(0.4, CFG)).is_equal(2)
	assert_int(Look.smoke_level(0.1, CFG)).is_equal(3)


func test_faille_light_is_discreet_at_rest_and_strong_at_overflow() -> void:
	assert_float(Look.faille_energy(0.0, CFG)).is_equal(0.35)
	assert_float(Look.faille_energy(1.0, CFG)).is_equal(3.0)
	assert_float(Look.faille_energy(0.5, CFG)).is_between(0.35, 3.0)


func test_pressure_rule_is_alive_over_threshold() -> void:
	assert_float(Rules.pressure(11.0, 22.0)).is_equal(0.5)
	assert_float(Rules.pressure(33.0, 22.0)).is_equal(1.5)
	assert_float(Rules.pressure(0.0, 0.0)).is_equal(0.0)
	assert_float(Rules.pressure(3.0, 0.0)).is_equal(1.0)   # seuil tombé à 0 en mort subite


func test_data_core_range_is_readable_from_afar() -> void:
	var cfg: Dictionary = deb["foreuse_look"]
	assert_float(Look.core_height(0.0, cfg)).is_between(1.0, 2.0)
	assert_float(Look.core_height(1.0, cfg)).is_greater_equal(6.0)
	assert_bool(ResourceLoader.exists(str(cfg["model"]))).is_true()


func test_model_has_the_named_parts_for_animation() -> void:
	var f := _foreuse()
	var look: Node3D = f.get("look")
	assert_object(look).is_not_null()
	assert_int((look.get("plates") as Array).size()).is_equal(PLATES)
	assert_int((look.get("segments") as Array).size()).is_equal(8)
	assert_object(look.get_node_or_null("Couronne/couronne")).is_not_null()
	assert_object(look.get_node_or_null("Fixe/etrier_0")).is_not_null()
	assert_object(look.get_node_or_null("Fixe/etrier_0/fleche_0")).is_not_null()
	assert_object(look.get_node_or_null("Fixe/etrier_0/jauge_0_0")).is_not_null()
	assert_object(look.get_node_or_null("Fixe/dalles")).is_not_null()
	assert_object(look.get_node_or_null("Carotte/faille")).is_not_null()


func test_silhouette_is_at_least_six_metres_tall_under_the_triangle_budget() -> void:
	var f := _foreuse()
	var look: Node3D = f.get("look")
	var top := 0.0
	var tris := 0
	for mi: MeshInstance3D in look.find_children("*", "MeshInstance3D", true, false):
		for s in mi.mesh.get_surface_count():
			tris += (mi.mesh.surface_get_arrays(s)[Mesh.ARRAY_INDEX] as PackedInt32Array).size() / 3
		if mi.get_parent().name != "Carotte":
			top = maxf(top, (mi.transform * mi.mesh.get_aabb()).end.y)
	assert_float(top).is_greater_equal(6.0)
	assert_int(tris).is_less(60000)


func test_core_rises_with_pressure_in_the_scene() -> void:
	var f := _foreuse()
	var look: Node3D = f.get("look")
	var cfg: Dictionary = deb["foreuse_look"]
	f.call("set_pressure", 0.0)
	_settle(look)
	var low := float(look.call("core_top_m"))
	f.call("set_pressure", 0.5)
	_settle(look)
	var mid := float(look.call("core_top_m"))
	f.call("set_pressure", 1.3)
	_settle(look)
	var high := float(look.call("core_top_m"))
	assert_float(low).is_equal_approx(float(cfg["core_min_m"]), 0.01)
	assert_float(mid).is_between(low + 1.0, high - 1.0)
	assert_float(high).is_equal_approx(float(cfg["core_max_m"]), 0.01)
	# le sommet du tronçon du haut est bien à cette hauteur dans la scène
	var seg: MeshInstance3D = (look.get("segments") as Array)[0]
	var world_top := (look.get_node("Carotte") as Node3D).position.y + (seg.transform * seg.mesh.get_aabb()).end.y
	assert_float(world_top).is_between(high - 0.1, high + 1.0)   # sommet en cône brisé : sa pointe dépasse


func test_hull_wear_follows_health_and_repair_restores_it() -> void:
	var f := _foreuse()
	var look: Node3D = f.get("look")
	f.set("health", float(f.get("max_health")) * 0.4)
	f.call("_process", TICK)
	_settle(look)
	var torn_at_40 := int(look.get("torn"))
	assert_int(torn_at_40).is_equal(Look.torn_plates(0.4, PLATES, deb["foreuse_look"]))
	assert_bool(bool(look.call("is_plate_torn", 0))).is_true()
	assert_bool(bool(look.call("is_plate_torn", PLATES - 1))).is_false()
	f.set("health", float(f.get("max_health")))
	f.call("_process", TICK)
	_settle(look)
	assert_int(int(look.get("torn"))).is_equal(0)
	for p: Node3D in look.get("plates"):
		assert_bool(p.visible).is_true()


func test_dead_foreuse_collapses_its_crown() -> void:
	var f := _foreuse()
	var look: Node3D = f.get("look")
	f.call("lose", float(f.get("max_health")) * 2.0, 9999.0)
	f.call("_process", TICK)
	_settle(look)
	assert_bool(bool(f.get("is_dead"))).is_true()
	assert_bool(bool(look.get("collapsed"))).is_true()
	assert_float(absf((look.get_node("Couronne") as Node3D).rotation.z)).is_greater(0.1)


func test_collision_follows_the_new_silhouette() -> void:
	var f := _foreuse()
	var crown := f.get_node("Couronne") as CollisionShape3D
	assert_float((crown.shape as CylinderShape3D).radius).is_equal_approx(float(layout["foreuse_radius"]), 0.001)
	var boxes := f.find_children("Etrier*", "CollisionShape3D", true, false)
	assert_int(boxes.size()).is_equal((layout["foreuse_stirrups"]["angles_deg"] as Array).size())
	assert_int(f.collision_layer).is_equal(1 | 4)


func test_both_teams_get_the_same_machine_facing_the_centre() -> void:
	var red := _foreuse("rouge")
	var blue := _foreuse("bleu")
	var lr: Node3D = red.get("look")
	var lb: Node3D = blue.get("look")
	# l'avant du modèle (+Z) regarde le centre : +X pour rouge (x < 0), −X pour bleu
	assert_float((lr.basis * Vector3.BACK).x).is_equal_approx(1.0, 0.001)
	assert_float((lb.basis * Vector3.BACK).x).is_equal_approx(-1.0, 0.001)
	assert_int((lr.get("plates") as Array).size()).is_equal((lb.get("plates") as Array).size())


func test_no_torus_and_no_team_ring_in_the_foreuse() -> void:
	var f := _foreuse()
	f.call("set_ring_color", Color("#ff6fd8"))
	for mi: MeshInstance3D in f.find_children("*", "MeshInstance3D", true, false):
		assert_bool(mi.mesh is TorusMesh).is_false()
		assert_bool(mi.material_override is StandardMaterial3D).is_false()
	for path: String in ["res://src/gameplay/pvp/foreuse.gd", "res://src/gameplay/pvp/foreuse_look.gd"]:
		assert_bool(FileAccess.get_file_as_string(path).contains("TorusMesh")).is_false()


func test_gauge_bands_light_as_the_core_passes_each_quarter() -> void:
	assert_int(Look.gauge_lit(1.0, CFG)).is_equal(0)
	assert_int(Look.gauge_lit(2.25, CFG)).is_equal(1)
	assert_int(Look.gauge_lit(3.5, CFG)).is_equal(2)
	assert_int(Look.gauge_lit(5.9, CFG)).is_equal(3)
	assert_int(Look.gauge_lit(6.0, CFG)).is_equal(4)


func test_overflow_is_a_state_of_its_own_from_pressure_one() -> void:
	assert_bool(Look.is_overflowing(0.99)).is_false()
	assert_bool(Look.is_overflowing(1.0)).is_true()


func test_silhouette_breaks_at_each_health_tier() -> void:
	assert_int(Look.silhouette_stage(1.0, CFG)).is_equal(0)
	assert_int(Look.silhouette_stage(0.75, CFG)).is_equal(1)
	assert_int(Look.silhouette_stage(0.5, CFG)).is_equal(2)
	assert_int(Look.silhouette_stage(0.2, CFG)).is_equal(3)


func test_spires_break_and_a_pylon_bends_in_the_scene() -> void:
	var f := _foreuse()
	var look: Node3D = f.get("look")
	var spire := look.get_node("Fixe/etrier_1/fleche_1") as Node3D
	var rest := spire.transform
	look.call("set_health_ratio", 0.6, true)
	_settle(look)
	assert_bool(spire.transform.is_equal_approx(rest)).is_false()
	assert_bool((look.get_node("Fixe/etrier_2/fleche_2") as Node3D).transform.basis.is_equal_approx(
		(look.get_node("Fixe/etrier_0/fleche_0") as Node3D).transform.basis)).is_true()
	var pylon := look.get_node("Fixe/etrier_1") as Node3D
	var pylon_rest := pylon.transform
	look.call("set_health_ratio", 0.2, true)
	_settle(look)
	assert_bool(pylon.transform.basis.is_equal_approx(pylon_rest.basis)).is_false()


# --- Lot 3c (2026-12-16) : six défauts relevés sur les captures ------------------------------------

## Luminance relative d'une couleur (0 noir, 1 blanc).
func _luma(c: Color) -> float:
	return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b


func test_pit_glows_with_the_rift_even_at_zero_pressure() -> void:
	var look: Node3D = _foreuse().get("look")
	look.call("set_pressure", 0.0)
	_settle(look)
	var glow := look.get_node_or_null("LueurPuitsBrume") as CPUParticles3D
	assert_object(glow).is_not_null()
	assert_bool(glow.emitting).is_true()
	var light := look.get_node("LueurPuits") as OmniLight3D
	assert_bool(light.visible).is_true()
	# assez forte et assez large pour teinter les dalles soulevées autour du puits (à 0,9 sur 4,5 m elle ne se voyait pas)
	assert_float(light.light_energy).is_greater_equal(2.0)
	assert_float(light.omni_range).is_greater_equal(6.0)


func test_black_smoke_is_dark_dense_and_untouched_by_the_fog() -> void:
	var look: Node3D = _foreuse().get("look")
	look.call("set_health_ratio", 0.4, true)
	_settle(look)
	var column := look.get_node("ColonneFumee") as CPUParticles3D
	assert_bool(column.emitting).is_true()
	var mat := (column.mesh as QuadMesh).material as StandardMaterial3D
	# le brouillard de l'arène éclaircissait la fumée en beige : elle l'ignore désormais
	assert_bool(mat.disable_fog).is_true()
	var mid := column.color_ramp.sample(0.5)
	assert_float(_luma(mid)).is_less(0.06)
	assert_float(mid.a).is_greater_equal(0.5)
	# pied de la colonne chauffé par les braises (brun sombre), jamais gris clair
	var foot := column.color_ramp.sample(0.15)
	assert_float(foot.r).is_greater(foot.b)


func test_core_reads_at_half_pressure() -> void:
	var cfg: Dictionary = deb["foreuse_look"]
	# joints de Faille déjà nets à mi-pression, roche plus claire que la fonte de la couronne, joints qui éclairent
	assert_float(Look.faille_energy(0.5, cfg)).is_greater_equal(1.4)
	var rock: Dictionary = (cfg["materials"] as Dictionary)["roche"]
	var iron: Dictionary = (cfg["materials"] as Dictionary)["fonte"]
	assert_float(_luma(Color(str(rock["rock_light"])))).is_greater(_luma(Color(str(iron["tint"]))) * 2.5)
	assert_float(float(rock.get("seam_glow", 0.0))).is_greater_equal(0.5)
	var look: Node3D = _foreuse().get("look")
	look.call("set_pressure", 0.5)
	_settle(look)
	# la carotte dépasse nettement la couronne (2,7 m) : au moins un mètre de colonne visible
	assert_float(float(look.call("core_top_m"))).is_greater_equal(3.7)


func test_rim_is_a_cold_steel_edge_not_a_white_outline() -> void:
	var cfg: Dictionary = deb["foreuse_look"]
	var rim := Color(str(cfg["rim_color"]))
	assert_float(rim.v).is_less(0.8)
	assert_float(float(cfg["rim_amount"])).is_less_equal(0.16)
	assert_float(float(cfg["edge_glow"])).is_less_equal(0.04)
	for key: String in ["fonte", "acier"]:
		var m: Dictionary = (cfg["materials"] as Dictionary)[key]
		assert_float(Color(str(m["edge_color"])).v).is_less(0.52)


func test_steam_jets_are_puffs_not_straight_lines() -> void:
	var look: Node3D = _foreuse().get("look")
	look.call("set_pressure", 1.0)
	_settle(look)
	var jets := look.find_children("JetVapeur*", "CPUParticles3D", true, false)
	assert_int(jets.size()).is_greater_equal(3)
	for j: CPUParticles3D in jets:
		assert_bool(j.emitting).is_true()
		# un trait = jet serré, rapide, sans frein ; une bouffée s'ouvre, ralentit et sort par à-coups
		assert_float(j.spread).is_greater_equal(14.0)
		assert_float(j.damping_min).is_greater_equal(1.0)
		assert_float(j.initial_velocity_max).is_less_equal(3.0)
		assert_float(j.explosiveness).is_greater_equal(0.3)


func test_collapse_pose_drops_the_core_and_splays_the_machine() -> void:
	var f := _foreuse()
	var look: Node3D = f.get("look")
	var cfg: Dictionary = deb["foreuse_look"]
	look.call("set_pressure", 1.0)
	_settle(look)
	look.call("set_health_ratio", 0.0, true)
	look.call("collapse", true)
	look.call("tick", TICK)
	# la carotte retombe dans son puits : son tronçon cassé ne flotte plus à 6 m au travers d'un pylône
	assert_float(float(look.call("core_top_m"))).is_less_equal(float(cfg["collapse_core_m"]) + 0.01)
	assert_float(float(cfg["collapse_core_m"])).is_less_equal(2.6)
	# couronne franchement couchée, toutes les flèches à terre, tous les pylônes ouverts vers l'extérieur
	var crown := look.get_node("Couronne") as Node3D
	assert_float(rad_to_deg(crown.basis.y.angle_to(Vector3.UP))).is_greater_equal(12.0)
	for t: float in look.get("_spire_t"):
		assert_float(t).is_equal(1.0)
	var rest: Array = look.get("_stirrup_rest")
	var stirrups: Array = look.get("_stirrups")
	for i in stirrups.size():
		var lean := (stirrups[i] as Node3D).basis.y.angle_to((rest[i] as Transform3D).basis.y)
		assert_float(rad_to_deg(lean)).is_greater_equal(3.0)
	assert_bool((look.get_node("LueurPuits") as OmniLight3D).visible).is_false()


func test_particle_colours_are_read_as_srgb_so_soot_stays_black() -> void:
	var look: Node3D = _foreuse().get("look")
	var column := look.get_node("ColonneFumee") as CPUParticles3D
	# lue en linéaire, la suie #0B0A09 s'affichait beige (capture du lot 3b)
	assert_bool(((column.mesh as QuadMesh).material as StandardMaterial3D).vertex_color_is_srgb).is_true()


## Régression 2026-12-17 (lot 3c, lecture de la carotte à 50 %) : le shader de la carotte centrait la texture sur un
## gris fixe de 0,45 alors que la dalle de cour vaut ≈ 0,2 : le ton restait à 0, la carotte sortait noire, illisible.
## Le gris moyen de l'albédo est passé au shader (`tex_mid`).
func test_core_rock_tone_is_centred_on_its_texture_mean() -> void:
	var f := _foreuse()
	var look: Node3D = f.get("look")
	var m := look.call("_material", "roche") as ShaderMaterial
	var tex := m.get_shader_parameter("albedo_tex") as Texture2D
	assert_object(tex).is_not_null()
	var mid: Variant = m.get_shader_parameter("tex_mid")
	assert_bool(mid is float).override_failure_message("carotte : pas de gris moyen passé au shader").is_true()
	if mid is float and tex != null:
		var img := tex.get_image()
		if img.is_compressed():
			img.decompress()
		img.convert(Image.FORMAT_RGB8)
		img.resize(8, 8, Image.INTERPOLATE_BILINEAR)
		var mean := 0.0
		for y in 8:
			for x in 8:
				var c := img.get_pixel(x, y).srgb_to_linear()
				mean += (c.r * 0.299 + c.g * 0.587 + c.b * 0.114) / 64.0
		assert_float(float(mid)).is_between(mean * 0.75, mean * 1.33)
