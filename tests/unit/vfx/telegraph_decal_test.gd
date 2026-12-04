extends GdUnitTestSuite
## Télégraphes au sol (audit visuel du 2026-12-03, axe 2) : matière `TelegraphDecal` posée par les marques des boss,
## les flaques d'ennemis et les entraînements. Le rendu se juge en capture (production/qa/evidence/telegraphes-2026-12-03) ;
## ici : la forme passée au shader, la jauge bornée, la force tirée de l'opacité, les réglages lus dans les données.

const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const GameData := preload("res://src/core/game_data.gd")

const RED := Color(1.0, 0.15, 0.1, 0.3)


func before() -> void:
	GameData.load_all()


func test_sector_and_corridor_carry_their_shape_in_meters() -> void:
	var ring := TelegraphDecal.sector(RED, 4.0, 9.0, 0.5, PI)
	assert_int(int(ring.get_shader_parameter("shape"))).is_equal(TelegraphDecal.SHAPE_SECTOR)
	assert_float(float(ring.get_shader_parameter("r_in"))).is_equal(4.0)
	assert_float(float(ring.get_shader_parameter("r_out"))).is_equal(9.0)
	assert_float(float(ring.get_shader_parameter("a0"))).is_equal(0.5)
	assert_float(float(ring.get_shader_parameter("arc"))).is_equal_approx(PI, 0.0001)
	var lane := TelegraphDecal.corridor(RED, 14.0, 1.4)
	assert_int(int(lane.get_shader_parameter("shape"))).is_equal(TelegraphDecal.SHAPE_CORRIDOR)
	assert_float(float(lane.get_shader_parameter("length_m"))).is_equal(14.0)
	assert_float(float(lane.get_shader_parameter("half_w"))).is_equal_approx(0.7, 0.0001)


func test_progress_starts_empty_and_stays_between_0_and_1() -> void:
	var mat := TelegraphDecal.sector(RED, 0.0, 3.5)
	assert_float(TelegraphDecal.progress_of(mat)).is_equal(0.0)
	TelegraphDecal.set_progress(mat, 0.6)
	assert_float(TelegraphDecal.progress_of(mat)).is_equal_approx(0.6, 0.0001)
	TelegraphDecal.set_progress(mat, 1.7)
	assert_float(TelegraphDecal.progress_of(mat)).is_equal(1.0)
	TelegraphDecal.set_progress(mat, -0.3)
	assert_float(TelegraphDecal.progress_of(mat)).is_equal(0.0)


func test_strength_follows_the_caller_opacity_relative_to_the_reference() -> void:
	var cfg := {"reference_alpha": 0.3, "max_strength": 2.2}
	assert_float(TelegraphDecal.strength_of(0.3, cfg)).is_equal_approx(1.0, 0.0001)
	assert_float(TelegraphDecal.strength_of(0.15, cfg)).is_equal_approx(0.5, 0.0001)
	assert_float(TelegraphDecal.strength_of(0.95, cfg)).is_equal(2.2)   # bornée : jamais un aplat
	assert_float(TelegraphDecal.strength_of(-1.0, cfg)).is_equal(0.0)


func test_opacity_changes_keep_the_gauge_and_the_color() -> void:
	var mat := TelegraphDecal.corridor(RED, 10.0, 2.0)
	TelegraphDecal.set_progress(mat, 0.5)
	TelegraphDecal.set_opacity(mat, 0.15)
	assert_float(TelegraphDecal.progress_of(mat)).is_equal_approx(0.5, 0.0001)
	assert_bool(TelegraphDecal.color_of(mat).is_equal_approx(Color(RED, 0.15))).is_true()


func test_look_comes_from_the_data() -> void:
	var cfg := TelegraphDecal.config()
	assert_bool(cfg.has("edge_m") and cfg.has("filled_alpha") and cfg.has("max_alpha")).is_true()
	var mat := TelegraphDecal.sector(RED, 0.0, 3.0)
	for key: String in TelegraphDecal.LOOK_KEYS:
		if cfg.has(key):
			assert_float(float(mat.get_shader_parameter(key))).is_equal_approx(float(cfg[key]), 0.0001)
	# Le plafond d'opacité laisse toujours voir le sol (l'aplat rouge de l'audit était opaque)
	assert_float(float(cfg["max_alpha"])).is_less(1.0)


func test_boss_marks_use_the_decal_and_their_gauge_moves() -> void:
	var parent: Node3D = auto_free(Node3D.new())
	add_child(parent)
	var mark := BossZones.mark_corridor(parent, Vector3.ZERO, Vector3.FORWARD, 12.0, 1.4, RED)
	assert_bool(TelegraphDecal.is_decal(mark.material_override)).is_true()
	BossZones.set_progress(mark, 0.25)
	assert_float(TelegraphDecal.progress_of(mark.material_override)).is_equal_approx(0.25, 0.0001)


func test_training_disc_fills_then_frees_itself() -> void:
	var parent: Node3D = auto_free(Node3D.new())
	add_child(parent)
	var disc := TelegraphDecal.spawn_disc(parent, Vector3(1.0, 0.0, 2.0), 2.5, Color(0.88, 0.2, 0.12), 0.2)
	assert_bool(disc.is_in_group(&"fx")).is_true()
	assert_float(TelegraphDecal.progress_of(disc.material_override)).is_equal(0.0)
	await get_tree().create_timer(0.12).timeout
	var mid := TelegraphDecal.progress_of(disc.material_override)
	assert_float(mid).is_greater(0.0)
	assert_float(mid).is_less(1.0)
	await get_tree().create_timer(0.4).timeout
	assert_bool(is_instance_valid(disc)).is_false()


## Audit du 2026-12-04, point 26 : de jour, le télégraphe virait au rose saumon (bord blanchi et surexposé, voile
## trop léger sur le sol clair). Le profil « day » doit garder un vrai rouge danger : bord saturé, bande colorée
## (voile + remplissage) rouge et saturée sur le sol de référence du Radôme.
func test_day_profile_keeps_a_saturated_danger_red() -> void:
	# Arrange
	var melee := Color(str(((GameData.get_domain("feedback").get("telegraph", {}) as Dictionary)["colors"] as Dictionary)["faucheur"]))
	var day := ((TelegraphDecal.base_config().get("profiles", {}) as Dictionary).get("day", {}) as Dictionary)
	assert_bool(day.has("reference_floor")).is_true()
	# Act
	TelegraphDecal.set_light_profile("day")
	var cfg := TelegraphDecal.config()
	TelegraphDecal.set_light_profile("")
	var edge := TelegraphDecal.edge_color(Color(melee, 0.3), cfg)
	var band := TelegraphDecal.band_over(Color(melee, 0.3), Color(str(day.get("reference_floor", "#405161"))), cfg)
	# Assert
	_assert_danger_red(edge, 0.7)
	_assert_danger_red(band, 0.4)


func test_light_profile_overrides_only_while_it_is_set() -> void:
	var base := TelegraphDecal.config()
	TelegraphDecal.set_light_profile("day")
	var day := TelegraphDecal.config()
	TelegraphDecal.set_light_profile("night")
	var night := TelegraphDecal.config()
	TelegraphDecal.set_light_profile("")
	assert_float(float(day["whiten"])).is_less(float(base["whiten"]))
	assert_float(float(night["whiten"])).is_equal(float(base["whiten"]))
	assert_bool(day.has("profiles")).is_false()


func _assert_danger_red(c: Color, min_sat: float) -> void:
	var hue_deg := c.h * 360.0
	assert_bool(hue_deg <= 15.0 or hue_deg >= 345.0).override_failure_message("teinte %.0f° hors du rouge" % hue_deg).is_true()
	assert_float(c.s).override_failure_message("saturation %.2f < %.2f" % [c.s, min_sat]).is_greater_equal(min_sat)
