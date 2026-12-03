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
	assert_str(MapCatalog.time_of_day(maps, "radome")).is_equal("day")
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


func test_online_coop_plays_the_default_map_for_offline_only_maps() -> void:
	assert_str(MapCatalog.online_id(maps, "radome")).is_equal("cour")
	assert_str(MapCatalog.online_id(maps, "fonderie")).is_equal("cour")   # pas encore transmise aux invités
	assert_str(MapCatalog.online_id(maps, "cour")).is_equal("cour")
	# La Cour de jour n'est pas encore transmise aux invités : la coop en ligne joue la Cour de nuit
	assert_str(MapCatalog.online_id(maps, "cour_jour")).is_equal("cour")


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
