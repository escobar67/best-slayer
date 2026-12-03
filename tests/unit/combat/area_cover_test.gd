extends GdUnitTestSuite
## Couvre : GDD Combat & dégâts, cas limite « Zone d'effet à travers un mur » — règles pures du couvert
## (`area_cover.gd` : quels paquets, quel segment, quels corps font couvert).

const AreaCover := preload("res://src/gameplay/combat/area_cover.gd")

const CFG := {"enabled": true, "origin_lift_m": 0.6, "target_lift_m": 0.9, "boss_target_lift_m": 2.0,
		"min_distance_m": 0.5, "exempt_tags": ["pendulum", "hazard"]}


func test_only_hard_area_packets_outside_the_exempt_list_need_cover() -> void:
	assert_bool(AreaCover.applies(true, false, "blast", CFG)).is_true()
	assert_bool(AreaCover.applies(false, false, "blast", CFG)).is_false()   # coup direct : pas de zone
	assert_bool(AreaCover.applies(true, true, "blast", CFG)).is_false()     # sol qui brûle
	assert_bool(AreaCover.applies(true, false, "pendulum", CFG)).is_false() # zone de boss à forme exacte
	var off := CFG.duplicate()
	off["enabled"] = false
	assert_bool(AreaCover.applies(true, false, "blast", off)).is_false()


func test_ray_goes_from_the_raised_center_to_the_bust() -> void:
	var pts := AreaCover.ray_points(Vector3(0, 0, 0), Vector3(0, 0, -3), false, CFG)
	assert_vector(pts[0]).is_equal(Vector3(0, 0.6, 0))
	assert_vector(pts[1]).is_equal(Vector3(0, 0.9, -3))


func test_boss_is_aimed_higher() -> void:
	var pts := AreaCover.ray_points(Vector3.ZERO, Vector3(4, 0, 0), true, CFG)
	assert_float(pts[1].y).is_equal(2.0)


func test_no_cover_when_the_target_stands_on_the_center() -> void:
	assert_array(AreaCover.ray_points(Vector3.ZERO, Vector3(0.3, 0, 0.2), false, CFG)).is_empty()


func test_only_fixed_decor_is_cover() -> void:
	var wall: StaticBody3D = auto_free(StaticBody3D.new())
	var fighter: CharacterBody3D = auto_free(CharacterBody3D.new())
	assert_bool(AreaCover.is_cover(wall)).is_true()
	assert_bool(AreaCover.is_cover(fighter)).is_false()
	assert_bool(AreaCover.is_cover(null)).is_false()


func test_data_block_is_read_from_enemies_json() -> void:
	var cfg := AreaCover.config()
	assert_bool(cfg["enabled"]).is_true()
	assert_bool((cfg["exempt_tags"] as Array).has("alignment")).is_true()
	assert_bool((cfg["exempt_tags"] as Array).has("blast")).is_false()
