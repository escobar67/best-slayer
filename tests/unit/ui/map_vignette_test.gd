extends GdUnitTestSuite
## Vignette illustrée de la carte, écran de préparation (audit visuel du 2026-12-03, axe 8 : panneau à moitié vide).

const MapVignette := preload("res://src/ui/map_vignette.gd")
const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")


func test_every_launch_map_has_its_own_existing_illustration() -> void:
	# Arrange
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg := MapVignette.config()
	var maps: Dictionary = GameData.get_domain("arena_maps")
	# Act / Assert
	for id: String in MapCatalog.ids(maps):
		var path := MapVignette.art_path(id, cfg)
		assert_str(path).override_failure_message("carte %s sans vignette" % id).is_not_equal(str(cfg["fallback"]))
		assert_bool(ResourceLoader.exists(path)).override_failure_message(path).is_true()


func test_unknown_map_falls_back_to_the_default_illustration() -> void:
	# Arrange
	var cfg := MapVignette.config()
	# Act
	var path := MapVignette.art_path("carte_inconnue", cfg)
	# Assert
	assert_str(path).is_equal(str(cfg["fallback"]))
	assert_bool(ResourceLoader.exists(path)).is_true()


func test_show_map_sets_image_and_texts() -> void:
	# Arrange
	var v: Control = auto_free(MapVignette.new())
	add_child(v)
	# Act
	v.call("show_map", "radome", "Radôme 12", "jour", "Station d'écoute.")
	# Assert
	assert_str(str(v.get("map_id"))).is_equal("radome")
	assert_str(str(v.get("title_text"))).is_equal("Radôme 12")
	assert_object((v.get_node("Art") as TextureRect).texture).is_not_null()
