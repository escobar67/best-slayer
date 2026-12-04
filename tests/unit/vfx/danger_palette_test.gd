extends GdUnitTestSuite
## Couvre : audit point 37 — mode daltonien des codes danger (`DangerPalette`, feedback.json > colorblind) : la
## couleur des télégraphes d'ennemis change selon le mode, sans toucher aux couleurs hors codes danger ; la couleur
## transmise au réseau reste celle d'origine ; la vie basse du HUD suit le mode.

const DangerPalette := preload("res://src/core/danger_palette.gd")
const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
const HudModel := preload("res://src/ui/combat_hud_model.gd")
const GameData := preload("res://src/core/game_data.gd")

var _saved_mode := ""


func before() -> void:
	GameData.load_all()


func before_test() -> void:
	_saved_mode = str(Settings.gameplay.get("colorblind_mode", "none"))


func after_test() -> void:
	Settings.gameplay["colorblind_mode"] = _saved_mode


func _telegraph(enemy_id: String) -> Color:
	var colors: Dictionary = (GameData.get_domain("feedback")["telegraph"] as Dictionary)["colors"]
	return Color(str(colors[enemy_id]))


func test_every_mode_has_every_role_in_data() -> void:
	var cfg := DangerPalette.config()
	for role: String in DangerPalette.ROLES:
		assert_bool((cfg["base"] as Dictionary).has(role)).is_true()
	for mode: String in DangerPalette.MODES:
		if mode == DangerPalette.MODE_NONE:
			continue
		for role: String in DangerPalette.ROLES:
			assert_bool(((cfg["palettes"] as Dictionary)[mode] as Dictionary).has(role)) \
				.override_failure_message("%s sans %s" % [mode, role]).is_true()


func test_none_keeps_art_bible_colors() -> void:
	var red := _telegraph("faucheur")
	assert_that(DangerPalette.adapt(red, "none")).is_equal(red)


func test_enemy_telegraph_color_changes_with_mode() -> void:
	var cfg := DangerPalette.config()
	for enemy_id: String in ["faucheur", "tireur", "petard"]:
		var base := _telegraph(enemy_id)
		var role := DangerPalette.role_of(base, cfg)
		assert_str(role).is_not_empty()
		for mode: String in ["protanopia", "deuteranopia", "tritanopia"]:
			var expected := Color(str(((cfg["palettes"] as Dictionary)[mode] as Dictionary)[role]))
			var got := DangerPalette.adapt(base, mode)
			assert_that(got).override_failure_message("%s en %s" % [enemy_id, mode]).is_equal(expected)
			assert_that(got).is_not_equal(base)


func test_alpha_kept_and_unrelated_colors_unchanged() -> void:
	var red := Color(_telegraph("faucheur"), 0.3)
	assert_float(DangerPalette.adapt(red, "protanopia").a).is_equal_approx(0.3, 0.0001)
	var gold := Color("#FFC93C")      # récompense : pas un code danger
	var turquoise := Color("#40F2D9") # énergie du Fantassin
	assert_that(DangerPalette.adapt(gold, "protanopia")).is_equal(gold)
	assert_that(DangerPalette.adapt(turquoise, "tritanopia")).is_equal(turquoise)


func test_ground_telegraph_follows_settings_mode_but_keeps_source_color() -> void:
	var red := Color(_telegraph("faucheur"), 0.3)
	Settings.gameplay["colorblind_mode"] = "protanopia"
	var mat := TelegraphDecal.sector(red, 0.0, 3.0)
	var tint: Color = mat.get_shader_parameter("tint")
	var expected := DangerPalette.role_color("melee", "protanopia")
	assert_that(Color(tint.r, tint.g, tint.b)).is_equal(Color(expected.r, expected.g, expected.b))
	# Couleur transmise aux invités : celle d'origine (chaque joueur applique sa palette)
	var sent := TelegraphDecal.color_of(mat)
	assert_that(Color(sent.r, sent.g, sent.b)).is_equal(Color(red.r, red.g, red.b))
	assert_float(sent.a).is_equal_approx(0.3, 0.0001)
	Settings.gameplay["colorblind_mode"] = "none"
	var plain: Color = TelegraphDecal.sector(red, 0.0, 3.0).get_shader_parameter("tint")
	assert_that(Color(plain.r, plain.g, plain.b)).is_equal(Color(red.r, red.g, red.b))


func test_low_health_color_follows_mode() -> void:
	assert_that(HudModel.hp_color(0.1, 0.3, 0.6, "none")).is_equal(HudModel.HP_LOW_COLOR)
	assert_that(HudModel.hp_color(0.1, 0.3, 0.6, "deuteranopia")).is_equal(DangerPalette.role_color("melee", "deuteranopia"))
	assert_that(HudModel.hp_color(0.9, 0.3, 0.6, "deuteranopia")).is_equal(HudModel.HP_HIGH_COLOR)
