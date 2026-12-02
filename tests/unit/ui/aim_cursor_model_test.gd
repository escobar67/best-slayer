extends GdUnitTestSuite
## Curseur de visée (GDD HUD de combat R2, 2026-12-02) : logique pure de `aim_cursor_model.gd`.

const AimModel := preload("res://src/ui/aim_cursor_model.gd")

const CFG := {
	"defaults": {"shape": "arc", "distance_mult": 1.0, "min_distance": 1.5, "alpha": 0.55, "alpha_finisher": 0.9,
		"alpha_blocked": 0.2, "finisher_scale": 1.2},
	"heroes": {
		"breche": {"shape": "brackets", "distance_mult": 0.8, "finisher_at_convergence": true},
		"severe": {"shape": "crescent"},
	},
}


func test_hero_cfg_merges_hero_block_over_defaults() -> void:
	# Act
	var c := AimModel.hero_cfg(CFG, "breche")
	# Assert
	assert_str(str(c["shape"])).is_equal("brackets")
	assert_float(float(c["distance_mult"])).is_equal(0.8)
	assert_float(float(c["alpha"])).is_equal(0.55)


func test_hero_cfg_unknown_hero_uses_defaults() -> void:
	assert_str(str(AimModel.hero_cfg(CFG, "inconnu")["shape"])).is_equal("arc")


func test_distance_is_reach_times_multiplier() -> void:
	# Arrange
	var c := AimModel.hero_cfg(CFG, "breche")
	# Act / Assert : 5,8 m × 0,8
	assert_float(AimModel.distance(c, 5.8, 3.1, false)).is_equal_approx(4.64, 0.001)


func test_breche_finisher_moves_cursor_to_convergence_point() -> void:
	var c := AimModel.hero_cfg(CFG, "breche")
	assert_float(AimModel.distance(c, 5.8, 3.1, true)).is_equal_approx(3.1, 0.001)


func test_finisher_without_convergence_keeps_reach() -> void:
	var c := AimModel.hero_cfg(CFG, "severe")
	assert_float(AimModel.distance(c, 6.4, 0.0, true)).is_equal_approx(6.4, 0.001)


func test_distance_never_below_minimum() -> void:
	var c := AimModel.hero_cfg(CFG, "fantassin")
	assert_float(AimModel.distance(c, 0.2, 0.0, false)).is_equal(1.5)


func test_world_point_is_flat_direction_times_distance_at_height() -> void:
	# Arrange : direction qui pique vers le bas, elle doit être aplatie
	var dir := Vector3(0.0, -0.5, -1.0)
	# Act
	var p := AimModel.world_point(Vector3(1.0, 0.0, 2.0), dir, 3.0, 1.0)
	# Assert
	assert_vector(p).is_equal_approx(Vector3(1.0, 1.0, -1.0), Vector3(0.001, 0.001, 0.001))


func test_alpha_is_stronger_on_finisher_and_faint_when_blocked() -> void:
	var c := AimModel.hero_cfg(CFG, "severe")
	assert_float(AimModel.target_alpha(c, 0, false)).is_equal(0.55)
	assert_float(AimModel.target_alpha(c, 2, true)).is_equal(0.9)
	assert_float(AimModel.target_alpha(c, -1, false)).is_equal(0.2)


func test_pixel_scale_follows_screen_height_hud_scale_and_finisher() -> void:
	var c := AimModel.hero_cfg(CFG, "fantassin")
	assert_float(AimModel.pixel_scale(c, 1080.0, 1.0, false)).is_equal_approx(1.0, 0.0001)
	assert_float(AimModel.pixel_scale(c, 2160.0, 1.25, false)).is_equal_approx(2.5, 0.0001)
	assert_float(AimModel.pixel_scale(c, 1080.0, 1.0, true)).is_equal_approx(1.2, 0.0001)


func test_smooth_snaps_on_large_jump() -> void:
	var p := AimModel.smooth(Vector2.ZERO, Vector2(500, 0), 28.0, 1.0 / 60.0, 220.0)
	assert_vector(p).is_equal(Vector2(500, 0))


func test_smooth_eases_small_moves() -> void:
	var p := AimModel.smooth(Vector2.ZERO, Vector2(100, 0), 28.0, 1.0 / 60.0, 220.0)
	assert_float(p.x).is_greater(0.0)
	assert_float(p.x).is_less(100.0)


func test_each_hero_shape_has_its_own_glyph() -> void:
	# Arrange
	var seen := {}
	# Act
	for shape: String in AimModel.SHAPES:
		var strokes := AimModel.glyph(shape, false)
		assert_int(strokes.size()).is_greater(0)
		seen[str(strokes)] = shape
	# Assert : quatre formes, quatre dessins différents
	assert_int(seen.size()).is_equal(AimModel.SHAPES.size())


func test_finisher_glyph_differs_from_normal_glyph() -> void:
	for shape: String in AimModel.SHAPES:
		assert_str(str(AimModel.glyph(shape, true))).is_not_equal(str(AimModel.glyph(shape, false)))


func test_glyph_stays_small_and_centered() -> void:
	# Discret : tout le dessin tient dans 60 px de côté à 1080p
	for shape: String in AimModel.SHAPES:
		for fin in [false, true]:
			for stroke: PackedVector2Array in AimModel.glyph(shape, fin):
				for pt in stroke:
					assert_float(absf(pt.x)).is_less_equal(30.0)
					assert_float(absf(pt.y)).is_less_equal(30.0)


func test_crescent_is_a_closed_outline() -> void:
	var s: PackedVector2Array = AimModel.glyph("crescent", false)[0]
	assert_vector(s[0]).is_equal_approx(s[s.size() - 1], Vector2(0.001, 0.001))


func test_unknown_shape_falls_back_to_arc() -> void:
	assert_str(str(AimModel.glyph("???", false))).is_equal(str(AimModel.glyph("arc", false)))


func test_blade_and_crescent_are_filled_shapes_and_marks_are_lines() -> void:
	# Relecture DA : formes pleines pour la lame et le croissant (un trait fin se perdait), lignes pour les autres
	assert_bool(AimModel.is_filled(AimModel.glyph("arc", false)[0])).is_true()
	assert_bool(AimModel.is_filled(AimModel.glyph("crescent", false)[0])).is_true()
	assert_bool(AimModel.is_filled(AimModel.glyph("brackets", false)[0])).is_false()
	assert_bool(AimModel.is_filled(AimModel.glyph("chevron", false)[0])).is_false()


func test_crescent_horns_point_forward_not_up_like_a_smile() -> void:
	# Arrange : centre de masse du contour
	var s: PackedVector2Array = AimModel.glyph("crescent", false)[0]
	var mean := Vector2.ZERO
	for p in s:
		mean += p
	mean /= float(s.size())
	# Assert : la masse est en bas à gauche, l'ouverture et les cornes regardent l'avant-droite
	assert_float(mean.x).is_less(0.0)
	assert_float(mean.y).is_greater(0.0)
