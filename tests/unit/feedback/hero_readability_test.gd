# Voir son héros dans la mêlée (chantier lisibilité du 2026-11-23) : placement des chiffres sans recouvrement
# (`NumberLayout`), pression de la foule pour la caméra (`HeroReadability.crowd_weight`, `smooth`), silhouette du héros
# à travers les ennemis (`PlayerOutline` + `hero_xray.gdshader`) et effacement des barres de vie.
extends GdUnitTestSuite

const NumberLayout := preload("res://src/core/feedback/number_layout.gd")
const HeroReadability := preload("res://src/vfx/hero_readability.gd")
const PlayerOutline := preload("res://src/core/player_outline.gd")
const HealthBar := preload("res://src/ui/health_bar_3d.tscn")
const GameData := preload("res://src/core/game_data.gd")

## Chiffre de 60 × 40 px (taille d'un « 10 » à mi-distance en 1080p, ordre de grandeur).
const SIZE := Vector2(60, 40)
const ANCHOR := Vector2(800, 300)


# --- Chiffres --------------------------------------------------------------------------------------------------------

func test_a_number_alone_stays_on_its_target() -> void:
	var empty: Array[Rect2] = []
	assert_vector(NumberLayout.place(ANCHOR, SIZE, empty)).is_equal(Vector2.ZERO)


func test_five_numbers_born_at_the_same_spot_never_overlap() -> void:
	# Arrange : un coup qui touche cinq ennemis serrés (même point d'ancrage)
	var placed: Array[Rect2] = []
	# Act
	for i in 5:
		var off := NumberLayout.place(ANCHOR, SIZE, placed, 4.0)
		placed.append(Rect2(ANCHOR + off - SIZE * 0.5, SIZE))
	# Assert
	for i in placed.size():
		for j in range(i + 1, placed.size()):
			assert_bool(placed[i].intersects(placed[j])).override_failure_message("%d et %d se recouvrent" % [i, j]).is_false()


func test_numbers_avoid_the_hero() -> void:
	var hero := Rect2(ANCHOR - Vector2(50, 20), Vector2(100, 200))   # le héros sous le point d'ancrage
	var occupied: Array[Rect2] = [hero]
	var off := NumberLayout.place(ANCHOR, SIZE, occupied)
	assert_bool(Rect2(ANCHOR + off - SIZE * 0.5, SIZE).intersects(hero)).is_false()


func test_a_rising_number_does_not_catch_up_with_the_one_above() -> void:
	# Un chiffre posé juste sous un autre le rattraperait en montant : tout son couloir de montée doit être libre.
	var rise := 80.0
	var first := NumberLayout.sweep(Rect2(ANCHOR - SIZE * 0.5, SIZE), rise)
	var occupied: Array[Rect2] = [first]
	var off := NumberLayout.place(ANCHOR, SIZE, occupied, 4.0, rise)
	var second := NumberLayout.sweep(Rect2(ANCHOR + off - SIZE * 0.5, SIZE), rise)
	assert_bool(second.intersects(first)).is_false()


func test_placement_is_deterministic() -> void:
	var occupied: Array[Rect2] = [Rect2(ANCHOR - SIZE * 0.5, SIZE), Rect2(ANCHOR + Vector2(0, -40) - SIZE * 0.5, SIZE)]
	var a := NumberLayout.place(ANCHOR, SIZE, occupied, 4.0, 30.0)
	var b := NumberLayout.place(ANCHOR, SIZE, occupied, 4.0, 30.0)
	assert_vector(a).is_equal(b)


func test_full_screen_falls_back_to_the_least_covered_place() -> void:
	var wall: Array[Rect2] = [Rect2(0, 0, 1600, 900)]
	var off := NumberLayout.place(ANCHOR, SIZE, wall)
	assert_bool(NumberLayout.SLOTS.has(Vector2(off.x / SIZE.x, off.y / SIZE.y))).is_true()


func test_label_rect_grows_with_text_and_scale() -> void:
	var r1 := NumberLayout.label_rect(ANCHOR, "10", 42, 0.012, 1.0, 60.0)
	var r2 := NumberLayout.label_rect(ANCHOR, "100", 42, 0.012, 1.0, 60.0)
	var r3 := NumberLayout.label_rect(ANCHOR, "10", 42, 0.012, 1.5, 60.0)
	assert_float(r2.size.x).is_greater(r1.size.x)
	assert_float(r3.size.y).is_equal_approx(r1.size.y * 1.5, 0.001)
	assert_vector(r1.get_center()).is_equal_approx(ANCHOR, Vector2(0.001, 0.001))


# --- Caméra ----------------------------------------------------------------------------------------------------------

func test_no_crowd_means_no_camera_change() -> void:
	var far := PackedVector3Array([Vector3(10, 0, 0), Vector3(0, 0, -12)])
	assert_float(HeroReadability.crowd_weight(Vector3.ZERO, far, 4.5, 1.5, 4.5)).is_equal(0.0)


func test_a_ring_of_enemies_gives_full_pull_back() -> void:
	var ring := PackedVector3Array()
	for i in 8:
		ring.append(Vector3(1.2, 0, 0).rotated(Vector3.UP, TAU * i / 8.0))
	assert_float(HeroReadability.crowd_weight(Vector3.ZERO, ring, 4.5, 1.5, 4.5)).is_equal(1.0)


func test_crowd_weight_grows_with_closeness() -> void:
	var near := PackedVector3Array([Vector3(1, 0, 0), Vector3(-1, 0, 0), Vector3(0, 0, 1)])
	var mid := PackedVector3Array([Vector3(2.5, 0, 0), Vector3(-2.5, 0, 0), Vector3(0, 0, 2.5)])
	assert_float(HeroReadability.crowd_weight(Vector3.ZERO, near, 4.5, 1.0, 4.5)) \
		.is_greater(HeroReadability.crowd_weight(Vector3.ZERO, mid, 4.5, 1.0, 4.5))


func test_height_is_ignored_by_crowd_weight() -> void:
	var a := PackedVector3Array([Vector3(1, 0, 0), Vector3(-1, 0, 0), Vector3(0, 0, 1)])
	var b := PackedVector3Array([Vector3(1, 3, 0), Vector3(-1, 3, 0), Vector3(0, 3, 1)])
	assert_float(HeroReadability.crowd_weight(Vector3.ZERO, a, 4.5, 1.0, 4.5)) \
		.is_equal(HeroReadability.crowd_weight(Vector3.ZERO, b, 4.5, 1.0, 4.5))


func test_camera_comes_back_slower_than_it_goes() -> void:
	var up := HeroReadability.smooth(0.0, 1.0, 2.5, 0.8, 0.1)
	var down := 1.0 - HeroReadability.smooth(1.0, 0.0, 2.5, 0.8, 0.1)
	assert_float(up).is_greater(down)
	assert_float(up).is_between(0.0, 1.0)


func test_smoothing_is_frame_rate_independent() -> void:
	var one := HeroReadability.smooth(0.0, 1.0, 2.5, 0.8, 0.2)
	var two := HeroReadability.smooth(HeroReadability.smooth(0.0, 1.0, 2.5, 0.8, 0.1), 1.0, 2.5, 0.8, 0.1)
	assert_float(one).is_equal_approx(two, 0.0001)


# --- Recul en foule (audit AAA 2026-12-09, constat 3b) ----------------------------------------------------------------

## Fait avancer `crowd_step` de `seconds` s à 60 images/s vers `target` ; renvoie `Vector2(recul, below_s)`.
func _crowd_run(state: Vector2, target: float, seconds: float, cc: Dictionary) -> Vector2:
	for i in int(round(seconds * 60.0)):
		state = HeroReadability.crowd_step(state.x, target, state.y, float(cc["rise_k"]), float(cc["fall_k"]),
			float(cc.get("hold_s", 0.0)), 1.0 / 60.0)
	return state


func test_crowd_pull_back_reaches_most_of_its_course_within_a_third_of_a_second() -> void:
	# Arrange : réglages joués ; l'audit trouvait le recul trop tardif (rise_k 2,5 : 53 % en 0,3 s)
	var cc: Dictionary = (GameData.get_domain("feedback")["hero_readability"] as Dictionary)["camera_crowd"]
	# Act : encerclé d'un coup
	var s := _crowd_run(Vector2.ZERO, 1.0, 0.3, cc)
	# Assert
	assert_float(s.x).is_greater(0.8)


func test_crowd_pull_back_holds_before_coming_back() -> void:
	# Arrange
	var cc := {"rise_k": 6.0, "fall_k": 0.8, "hold_s": 0.5}
	# Act : la foule se desserre d'un coup
	var held := _crowd_run(Vector2(1.0, 0.0), 0.0, 0.4, cc)
	var after := _crowd_run(held, 0.0, 1.0, cc)
	# Assert : rien ne bouge pendant le maintien, puis le retour commence
	assert_float(held.x).is_equal(1.0)
	assert_float(after.x).is_less(0.9)


func test_a_flickering_crowd_does_not_pump_the_camera() -> void:
	# Arrange : réglages joués ; un ennemi entre et sort du rayon 2 fois par seconde (foule à 100 % puis 40 %)
	var cc: Dictionary = (GameData.get_domain("feedback")["hero_readability"] as Dictionary)["camera_crowd"]
	var s := _crowd_run(Vector2.ZERO, 1.0, 1.0, cc)
	var lo := 1.0
	var hi := 0.0
	# Act : 3 s de battement, mesurées après la première seconde
	for k in 6:
		s = _crowd_run(s, 1.0 if k % 2 == 0 else 0.4, 0.25, cc)
		lo = minf(lo, s.x)
		hi = maxf(hi, s.x)
	# Assert : le bras ne fait pas le yo-yo (sans maintien : ~0,1 d'écart, soit ~15 cm de bras à chaque battement)
	assert_float(hi - lo).is_less(0.02)


func test_scan_runs_on_its_period_and_not_in_between() -> void:
	# Arrange / Act : héros immobile
	var on_period := HeroReadability.needs_scan(12, 6, Vector3.ZERO, Vector3.ZERO, 0.75)
	var between := HeroReadability.needs_scan(13, 6, Vector3.ZERO, Vector3(0.2, 0.0, 0.0), 0.75)
	# Assert
	assert_bool(on_period).is_true()
	assert_bool(between).is_false()


func test_a_dash_triggers_a_scan_at_once() -> void:
	# Arrange / Act : 2 m parcourus depuis le dernier scan, hors période (audit AAA 2026-12-09, constat 3c)
	var dashed := HeroReadability.needs_scan(13, 6, Vector3.ZERO, Vector3(0.0, 0.0, -2.0), 0.75)
	var off := HeroReadability.needs_scan(13, 6, Vector3.ZERO, Vector3(0.0, 0.0, -2.0), 0.0)
	# Assert : relance, sauf si le réglage la coupe
	assert_bool(dashed).is_true()
	assert_bool(off).is_false()


func test_crowd_step_returns_like_smooth_after_the_hold() -> void:
	# Arrange : maintien déjà écoulé
	var s := HeroReadability.crowd_step(1.0, 0.0, 1.0, 6.0, 0.8, 0.5, 0.1)
	# Assert : même retour lent que `smooth`
	assert_float(s.x).is_equal_approx(HeroReadability.smooth(1.0, 0.0, 6.0, 0.8, 0.1), 0.0001)


func test_crowd_settings_follow_the_audit() -> void:
	# Arrange / Act
	var cc: Dictionary = (GameData.get_domain("feedback")["hero_readability"] as Dictionary)["camera_crowd"]
	# Assert : recul dès le premier ennemi au contact, rapide, héros recentré, retour retenu
	assert_float(float(cc["start"])).is_less_equal(1.0)
	assert_float(float(cc["rise_k"])).is_greater_equal(6.0)
	assert_float(float(cc["shoulder_center"])).is_equal(1.0)
	assert_float(float(cc["hold_s"])).is_greater(0.0)


# --- Silhouette ------------------------------------------------------------------------------------------------------

func test_xray_pass_is_chained_after_the_outline() -> void:
	var m := StandardMaterial3D.new()
	var mint := Color("#9fd8bf")
	PlayerOutline.apply([m], mint, 0.03, {"fill_alpha": 0.1, "rim_alpha": 0.6})
	assert_int(m.stencil_mode).is_equal(BaseMaterial3D.STENCIL_MODE_OUTLINE)
	var xray := PlayerOutline.xray_pass(m)
	assert_object(xray).is_not_null()
	assert_object(xray.shader).is_equal(PlayerOutline.XRAY_SHADER)
	assert_object(xray.get_shader_parameter("tint")).is_equal(mint)
	assert_float(float(xray.get_shader_parameter("fill_alpha"))).is_equal_approx(0.1, 0.0001)


func test_no_xray_without_settings_and_removed_with_the_outline() -> void:
	var m := StandardMaterial3D.new()
	PlayerOutline.apply([m], Color.WHITE, 0.03)
	assert_object(PlayerOutline.xray_pass(m)).is_null()
	PlayerOutline.apply([m], Color.WHITE, 0.03, {"fill_alpha": 0.1})
	PlayerOutline.apply([m], Color.WHITE, 0.0)
	assert_int(m.stencil_mode).is_equal(BaseMaterial3D.STENCIL_MODE_DISABLED)
	assert_object(PlayerOutline.xray_pass(m)).is_null()


func test_reapplying_keeps_a_single_xray_pass() -> void:
	var m := StandardMaterial3D.new()
	PlayerOutline.apply([m], Color.WHITE, 0.03, {"fill_alpha": 0.1})
	var first := PlayerOutline.xray_pass(m)
	PlayerOutline.apply([m], Color.RED, 0.03, {"fill_alpha": 0.1})
	assert_object(PlayerOutline.xray_pass(m)).is_same(first)
	assert_object(first.next_pass).is_null()


# --- Données et barres -----------------------------------------------------------------------------------------------

func test_settings_are_in_the_data_and_on_by_default() -> void:
	var cfg: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json"))
	var hr: Dictionary = cfg["hero_readability"]
	assert_bool(bool(hr["enabled"])).is_true()
	for key in ["xray", "camera_crowd", "bars", "numbers"]:
		assert_bool(hr.has(key)).override_failure_message("clé manquante : " + key).is_true()
	var cc: Dictionary = hr["camera_crowd"]
	assert_float(float(cc["full"])).is_greater(float(cc["start"]))
	assert_float(float(cc["fall_k"])).is_less(float(cc["rise_k"]))


func test_health_bar_fades_when_it_covers_the_hero() -> void:
	var bar := auto_free(HealthBar.instantiate()) as Node3D
	add_child(bar)
	bar.call("set_ratio", 0.5)
	bar.call("set_occluding", true, 0.2, 8.0)
	for i in 30:
		bar.call("_process", 1.0 / 60.0)
	assert_float(float(bar.get_meta(&"fade"))).is_equal_approx(0.2, 0.001)
	bar.call("set_occluding", false)
	for i in 30:
		bar.call("_process", 1.0 / 60.0)
	assert_float(float(bar.get_meta(&"fade"))).is_equal_approx(1.0, 0.001)


func test_numbers_never_go_further_above_their_target_than_the_limit() -> void:
	# Arrange : la place sur la cible et ses voisines immédiates sont prises
	var occupied: Array[Rect2] = []
	for dx in [-2.5, -1.5, -0.5, 0.5, 1.5, 2.5]:
		occupied.append(Rect2(ANCHOR + Vector2(dx * SIZE.x, 0) - SIZE * 0.5, SIZE))
	# Act
	var off := NumberLayout.place(ANCHOR, SIZE, occupied, 4.0, 0.0, 70.0)
	# Assert : jamais plus de 70 px au-dessus, même si une place libre existait plus haut
	assert_float(-off.y).is_less_equal(70.0)


## Feuille de route M1 (2026-12-02) : un chiffre qui recouvre le héros devient presque transparent.
func test_number_over_the_hero_becomes_transparent() -> void:
	# Arrange
	var hero := Rect2(100, 100, 40, 90)
	var on_hero := Rect2(110, 120, 50, 30)
	var away := Rect2(300, 100, 50, 30)
	# Act / Assert
	assert_float(NumberLayout.over_hero_transparency(on_hero, hero, 0.8)).is_equal(0.8)
	assert_float(NumberLayout.over_hero_transparency(away, hero, 0.8)).is_equal(0.0)


func test_number_transparency_needs_a_hero_on_screen() -> void:
	# Arrange : héros hors champ (rectangle vide)
	var none := Rect2()
	# Act / Assert
	assert_float(NumberLayout.over_hero_transparency(Rect2(0, 0, 50, 30), none, 0.8)).is_equal(0.0)


func test_data_makes_numbers_over_the_hero_mostly_transparent() -> void:
	# Arrange
	var nc: Dictionary = (GameData.get_domain("feedback")["hero_readability"] as Dictionary)["numbers"]
	# Assert : assez transparent pour que la silhouette reste lisible (seuil de couverture M1)
	assert_float(float(nc.get("over_hero_transparency", 0.0))).is_greater_equal(0.6)
