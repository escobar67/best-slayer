extends GdUnitTestSuite
## HUD de combat unifié (audit visuel du 2026-12-03, axes 3 et 6) : un seul cadre, un seul lexique (« Éliminations »),
## une couleur de vie tirée de la palette, aide des touches écrite d'après les liaisons et réservée aux premières parties.

const UiTheme := preload("res://src/ui/ui_theme.gd")
const CelestePlate := preload("res://src/ui/celeste_plate.gd")
const Model := preload("res://src/ui/combat_hud_model.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const Hud := preload("res://src/ui/hud.gd")
const SettingsModel := preload("res://src/core/settings_model.gd")
## Couleurs réservées du combat (art bible § 4) que la vie ne doit pas imiter
const ACID_GREEN := Color("#6cff4f")
const FANTASSIN_TURQUOISE := Color("#40f2d9")

var _style_before := ""


func before_test() -> void:
	_style_before = UiTheme.style


func after_test() -> void:
	UiTheme.set_style(_style_before)


func test_hud_plate_is_one_celeste_plate_for_every_slot() -> void:
	UiTheme.set_style("celeste")
	for side in [-1, 0, 1]:
		var sb := UiTheme.hud_plate(side)
		assert_object(sb.get_script()).is_equal(CelestePlate)
		assert_float(float(sb.get("fill_alpha"))).is_greater_equal(0.88)


func test_hud_plate_takes_the_requested_accent() -> void:
	UiTheme.set_style("celeste")
	assert_object(UiTheme.hud_plate(0, UiTheme.GOLD).get("accent")).is_equal(UiTheme.GOLD)


func test_hud_plate_falls_back_to_the_classic_plate() -> void:
	UiTheme.set_style("classique")
	assert_bool(UiTheme.hud_plate(0) is StyleBoxTexture).is_true()


func test_high_health_is_not_pure_green_nor_a_reserved_combat_color() -> void:
	var c := Model.HP_HIGH_COLOR
	assert_float(c.s).is_less(0.65)   # plus de vert franc saturé
	assert_float(_distance(c, ACID_GREEN)).is_greater(0.3)
	assert_float(_distance(c, FANTASSIN_TURQUOISE)).is_greater(0.3)


func test_kills_counter_and_end_summary_say_eliminations() -> void:
	assert_str(Model.kills_text(5)).is_equal("Éliminations : 5")
	var lines := str(Model.end_summary(false, "time", 60.0, 12, 3, 2))
	assert_str(lines).contains("Éliminations : 12")
	assert_str(lines.to_lower()).not_contains("kill")


func test_streak_source_is_named_with_eliminations() -> void:
	assert_str(HudModel.source_label("streak", {})).is_equal("Série d'éliminations")


func test_controls_hint_only_for_first_matches() -> void:
	assert_bool(Hud.show_controls_hint(0, 3)).is_true()
	assert_bool(Hud.show_controls_hint(2, 3)).is_true()
	assert_bool(Hud.show_controls_hint(3, 3)).is_false()


func test_controls_hint_rows_follow_bindings_not_hardcoded_keys() -> void:
	var tutorial := {"keys": [{"label": "move", "actions": ["move_forward", "move_left", "move_back", "move_right"]},
		{"label": "ult", "actions": ["ultimate"]}]}
	var keys := {"move_forward": "Z", "move_left": "Q", "move_back": "S", "move_right": "D", "ultimate": "F"}
	var rows := Hud.controls_hint_rows(tutorial, func(k: String) -> String: return k,
		func(a: String) -> String: return str(keys[a]))
	assert_int(rows.size()).is_equal(2)
	assert_str(rows[0][1]).is_equal("Z Q S D")
	assert_str(rows[1][1]).is_equal("F")


## Sans écran (tests) : le nom QWERTY de la touche physique ; en jeu, la disposition du joueur (AZERTY : Z).
func test_key_label_without_display_is_the_physical_name() -> void:
	assert_str(SettingsModel.key_label(KEY_W)).is_equal("W")
	assert_str(SettingsModel.label_of({"t": "key", "c": KEY_E})).is_equal("E")


func _distance(a: Color, b: Color) -> float:
	return Vector3(a.r - b.r, a.g - b.g, a.b - b.b).length()


func test_space_key_is_named_in_french() -> void:
	assert_str(SettingsModel.key_label(KEY_SPACE)).is_equal("Espace")
