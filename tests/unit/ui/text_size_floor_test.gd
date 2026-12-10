extends GdUnitTestSuite
## Audit 2026-12-04, point 20 : planchers de taille de texte (base 1920×1080) dans les écrans cités.
## Texte courant ≥ UiTheme.TEXT_MIN (18 px), secondaire ≥ UiTheme.TEXT_SECONDARY_MIN (18 px depuis l'audit AAA du 2026-12-09) ; Label3D plus grands.

const UiTheme := preload("res://src/ui/ui_theme.gd")
const LevelupCard := preload("res://src/ui/levelup_card.gd")

## Écrans cités par l'audit : aucune taille littérale sous le plancher secondaire.
const FILES := [
	"res://src/ui/hud_ability_icon.gd",
	"res://src/ui/hud.gd",
	"res://src/ui/levelup_card.gd",
	"res://src/ui/hud_extra.gd",
	"res://src/levels/tutorial/tutorial.gd",
	"res://src/ui/hero_sheet_view.gd",
	"res://src/ui/levelup_ui.gd",
]
## Valeur limite exacte du Label3D du mannequin (l'audit demande « plus grand » que 48).
const DUMMY_LABEL_MIN := 64


func _literal_sizes(path: String) -> Array:
	var src := FileAccess.get_file_as_string(path)
	var re := RegEx.new()
	# add_theme_font_size_override("font_size", 13) et _label("…", 15, …)
	re.compile("font_size\"\\s*,\\s*(\\d+)\\s*\\)|_label\\(\"[^\"]*\"\\s*,\\s*(\\d+)\\s*,")
	var out: Array = []
	for m in re.search_all(src):
		var v := m.get_string(1) if m.get_string(1) != "" else m.get_string(2)
		out.append(int(v))
	return out


func test_floors_are_18_and_18() -> void:
	assert_int(UiTheme.TEXT_MIN).is_equal(18)
	assert_int(UiTheme.TEXT_SECONDARY_MIN).is_equal(18)


## Audit AAA 2026-12-09 constat 23 : chiffres de vie du HUD à 22 px.
func test_hud_health_text_is_22() -> void:
	assert_int(UiTheme.HUD_HEALTH_TEXT).is_equal(22)
	assert_bool(FileAccess.get_file_as_string("res://src/ui/hud.gd").contains("UiTheme.HUD_HEALTH_TEXT")).is_true()


func test_cited_screens_have_no_literal_size_below_secondary_floor() -> void:
	for path: String in FILES:
		for v: int in _literal_sizes(path):
			assert_int(v).override_failure_message("%s : taille %d < %d" % [path, v, UiTheme.TEXT_SECONDARY_MIN]) \
				.is_greater_equal(UiTheme.TEXT_SECONDARY_MIN)


func test_levelup_card_body_text_reaches_body_floor() -> void:
	assert_int(LevelupCard.BODY).is_greater_equal(UiTheme.TEXT_MIN)
	assert_int(LevelupCard.BAND_BODY).is_greater_equal(UiTheme.TEXT_MIN)


func test_training_dummy_label3d_is_larger() -> void:
	var dummy: Node3D = auto_free(load("res://src/levels/hub/training_dummy.gd").new())
	add_child(dummy)
	var label := dummy.find_children("*", "Label3D", true, false)
	assert_int(label.size()).is_greater(0)
	assert_int((label[0] as Label3D).font_size).is_greater_equal(DUMMY_LABEL_MIN)


## Audit AAA 2026-12-09 constat 23, suite (lot 3, 2026-12-10) : le plancher de 18 px vaut pour tous les écrans
## (accueil, chargement, salon, hub, marchand, crédits…), pas seulement le HUD. Seul l'outil de débogage réseau
## (jamais vu par le joueur) est exempté.
const FLOOR_EXEMPT := ["res://src/ui/net_debug_overlay.gd"]


func _all_screen_files() -> Array:
	var out: Array = ["res://src/levels/hub/hub.gd"]
	for f: String in DirAccess.get_files_at("res://src/ui"):
		if f.ends_with(".gd"):
			out.append("res://src/ui/" + f)
	return out


func _literal_sizes_wide(path: String) -> Array:
	var src := FileAccess.get_file_as_string(path)
	var out: Array = []
	for pattern: String in [
		"font_size\"\\s*,\\s*(\\d+)\\s*\\)",
		"\\b_label\\(\\s*(\\d+)\\s*,",
		"\\b_label\\((?:[^,()\\n]|\\([^()\\n]*\\))*,\\s*(\\d+)\\s*[,)]",
	]:
		var re := RegEx.new()
		re.compile(pattern)
		for m in re.search_all(src):
			var v := int(m.get_string(1))
			if v >= 8:   # 0-7 : marges ou indices passés au même assistant, pas des tailles de texte
				out.append(v)
	return out


func test_every_screen_has_no_literal_size_below_secondary_floor() -> void:
	for path: String in _all_screen_files():
		if path in FLOOR_EXEMPT:
			continue
		for v: int in _literal_sizes_wide(path):
			assert_int(v).override_failure_message("%s : taille %d < %d" % [path, v, UiTheme.TEXT_SECONDARY_MIN]) \
				.is_greater_equal(UiTheme.TEXT_SECONDARY_MIN)


func test_arena_scene_items_label_reaches_floor() -> void:
	var tscn := FileAccess.get_file_as_string("res://src/levels/arena/arena.tscn")
	var re := RegEx.new()
	re.compile("theme_override_font_sizes/font_size = (\\d+)")
	for m in re.search_all(tscn):
		assert_int(int(m.get_string(1))).is_greater_equal(UiTheme.TEXT_SECONDARY_MIN)
