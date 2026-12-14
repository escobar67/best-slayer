extends GdUnitTestSuite
## Cartes proposées au lancement (arena_maps.json, 2026-11-25) : ordre, carte inconnue, scène, coop en ligne et
## réglages d'arène propres à la carte.

const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")

var maps: Dictionary


func before_test() -> void:
	maps = GameData.get_domain("arena_maps")


func test_four_maps_in_display_order() -> void:
	assert_array(MapCatalog.ids(maps)).is_equal(["cour", "cour_jour", "radome", "fonderie"])


## Demande de Juan David (2026-11-23) : le jour ou la nuit dépend de la carte choisie avant la partie.
func test_each_map_has_a_time_of_day_matching_its_label() -> void:
	assert_str(MapCatalog.time_of_day(maps, "cour")).is_equal("night")
	assert_str(MapCatalog.time_of_day(maps, "cour_jour")).is_equal("day")
	assert_str(MapCatalog.time_of_day(maps, "radome")).is_equal("dusk")  # crépuscule doré, 2026-12-14
	for id: String in MapCatalog.ids(maps):
		var m := MapCatalog.entry(maps, id)
		assert_str(str(m["time_key"])).is_equal("map.time." + MapCatalog.time_of_day(maps, id))


func test_time_of_day_defaults_to_night_without_the_field() -> void:
	var data := {"default": "a", "maps": {"a": {"scene": "x"}, "b": {"time": "day"}}}
	assert_str(MapCatalog.time_of_day(data, "a")).is_equal("night")
	assert_str(MapCatalog.time_of_day(data, "b")).is_equal("day")


func test_unknown_map_falls_back_to_default() -> void:
	assert_str(MapCatalog.resolve(maps, "inconnue")).is_equal("cour")
	assert_str(MapCatalog.resolve(maps, "radome")).is_equal("radome")


func test_each_map_has_a_loadable_scene_and_texts() -> void:
	for id: String in MapCatalog.ids(maps):
		assert_bool(ResourceLoader.exists(MapCatalog.scene(maps, id))).is_true()
		var m := MapCatalog.entry(maps, id)
		for key: String in ["label_key", "sub_key", "time_key"]:
			assert_str(tr(str(m[key]))).is_not_equal(str(m[key]))


func test_online_coop_plays_every_map_since_the_map_is_sent_to_guests() -> void:
	# Depuis le 2026-12-05, l'hôte transmet la carte aux invités (`net_session.gd > setup.map`)
	for id: String in ["cour", "cour_jour", "radome", "fonderie"]:
		assert_str(MapCatalog.online_id(maps, id)).is_equal(id)


func test_online_coop_plays_the_default_map_for_an_offline_only_map() -> void:
	var data := {"default": "a", "order": ["a", "b"], "maps": {"a": {"online": true}, "b": {"online": false}}}
	assert_str(MapCatalog.online_id(data, "b")).is_equal("a")
	assert_str(MapCatalog.online_id(data, "a")).is_equal("a")


func test_arena_cfg_applies_overrides_without_touching_the_data() -> void:
	var waves := GameData.get_domain("arena_waves")
	var radome := MapCatalog.arena_cfg(waves, maps, "radome")
	assert_float(float(radome["arena_radius"])).is_greater(0.0)
	assert_str(str(radome["map"])).is_equal("radome")
	assert_bool(waves.has("arena_radius")).is_false()
	var cour := MapCatalog.arena_cfg(waves, maps, "cour")
	assert_bool(cour.has("arena_radius")).is_false()
	assert_float(float(cour["arena_half_size"])).is_equal(float(waves["arena_half_size"]))


## Les boss qui raisonnent en carré restent dans le disque du Radôme (carré inscrit, coins compris).
func test_radome_boss_square_fits_inside_the_wall() -> void:
	var radome := MapCatalog.arena_cfg(GameData.get_domain("arena_waves"), maps, "radome")
	var cfg_r := JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/arena_radome.json")) as Dictionary
	assert_float(float(radome["boss_arena_edge"]) * sqrt(2.0)).is_less(float(cfg_r["play_radius"]))


## Filets du HUD (DA globale 2026-12-14, choix D) : chaque carte proposée a le froid de sa paire de lumière ; une carte
## sans couleur ou à couleur illisible garde la couleur de repli.
func test_ui_line_reads_the_arena_cold_and_falls_back() -> void:
	# Arrange
	var fake := {"maps": {"a": {"ui_line": "#D8E4F0"}, "b": {}, "c": {"ui_line": "pas une couleur"}}, "order": ["a", "b", "c"]}
	# Act / Assert
	assert_str(MapCatalog.ui_line(fake, "a", Color.CYAN).to_html(false)).is_equal("d8e4f0")
	assert_object(MapCatalog.ui_line(fake, "b", Color.CYAN)).is_equal(Color.CYAN)
	assert_object(MapCatalog.ui_line(fake, "c", Color.CYAN)).is_equal(Color.CYAN)
	for id in MapCatalog.ids(maps):
		assert_bool(str(MapCatalog.entry(maps, id).get("ui_line", "")) != "").override_failure_message(id).is_true()
