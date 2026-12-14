extends GdUnitTestSuite
## Audit AAA 2026-12-09, constat 6 (« éclairage plat, arènes vides ») pour le Radôme : îlots de props bas à
## mi-distance, projecteurs du bord de piste, contre-jour froid, brouillard de hauteur et courbe en S, tout lu dans
## `arena_radome.json` et `arena_grade.json` ; le jour céleste reste (télégraphes du profil « day »).

const RadomeLook := preload("res://src/levels/radome/radome_look.gd")
const SCENE := "res://src/levels/radome/radome_arena.tscn"
const ArenaIslands := preload("res://src/levels/fonderie/fonderie_islands.gd")
const RadomeLayout := preload("res://src/levels/radome/radome_layout.gd")
const ArenaGrade := preload("res://src/levels/arena/arena_grade.gd")
const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
const GameData := preload("res://src/core/game_data.gd")

var arena: Node3D


func before_test() -> void:
	MatchSettings.mutators = "off"
	arena = (load(SCENE) as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _data() -> Dictionary:
	return GameData.get_domain("arena_radome")


func _rules() -> Dictionary:
	return _data()["islands"]


func _half_diag(i: Dictionary) -> float:
	return Vector2((i["size"] as Vector3).x, (i["size"] as Vector3).z).length() * 0.5


func test_three_or_four_low_islands_between_the_clear_centre_and_15_m() -> void:
	var isl := ArenaIslands.islands_from(_data())
	assert_int(isl.size()).is_between(3, 4)
	var r := _rules()
	assert_float(float(r["min_center_dist"])).is_greater_equal(5.0)
	for i in isl:
		assert_float(ArenaIslands.footprint_distance(i, Vector2.ZERO)) \
			.override_failure_message("%s trop près du centre" % i["kind"]).is_greater_equal(float(r["min_center_dist"]))
		assert_float((i["pos"] as Vector2).length()).is_less_equal(float(r["max_center_dist"]))
		assert_float((i["size"] as Vector3).y).is_less_equal(float(r["max_height"]))
		assert_float((i["size"] as Vector3).y).is_less(float(GameData.get_domain("enemies")["ai"]["skirt_max_height"]))


func test_islands_stay_clear_of_gates_hero_spawns_and_enemy_spawns() -> void:
	var clear := float(_rules()["spawn_clear"])
	var layout := RadomeLayout.build(_data())
	var points: Array[Vector2] = []
	for g: Array in GameData.get_domain("arena_maps")["maps"]["radome"]["arena_overrides"]["gate_points"]:
		points.append(Vector2(float(g[0]), float(g[1])))
	for h: Variant in layout["hero_spawns"]:
		points.append(h as Vector2)
	for i in ArenaIslands.islands_from(_data()):
		for p in points:
			assert_float(ArenaIslands.footprint_distance(i, p)) \
				.override_failure_message("%s sur un point d'apparition %s" % [i["kind"], p]).is_greater_equal(clear)
		for e: Variant in layout["enemy_spawns"]:
			assert_float(ArenaIslands.footprint_distance(i, e as Vector2)).is_greater_equal(1.5)


func test_islands_leave_three_metre_passages_with_barriers_and_each_other() -> void:
	var passage := float(_rules()["min_passage"])
	var layout := RadomeLayout.build(_data())
	var isl := ArenaIslands.islands_from(_data())
	for i in isl:
		for b: Dictionary in layout["barriers"]:
			var bs: Vector3 = b["size"]
			var gap := ArenaIslands.footprint_distance(i, b["pos"]) - Vector2(bs.x, bs.z).length() * 0.5
			assert_float(gap).override_failure_message("%s trop près d'un bloc" % i["kind"]).is_greater_equal(passage)
		for j in isl:
			if j != i:
				assert_float(ArenaIslands.footprint_distance(i, j["pos"]) - _half_diag(j)).is_greater_equal(passage)
		# muret : l'îlot reste loin du bord de la piste
		assert_float(float(layout["play_radius"]) - (i["pos"] as Vector2).length() - _half_diag(i)).is_greater_equal(passage)


func test_island_bodies_are_built_from_data_and_block_spawns() -> void:
	var isl := ArenaIslands.islands_from(_data())
	assert_int(get_tree().get_nodes_in_group(ArenaIslands.GROUP).size()).is_equal(isl.size())
	var waves := arena.get_node("WaveManager")
	for k in isl.size():
		var b := arena.find_child("Ilot%d" % k, true, false) as StaticBody3D
		assert_object(b).is_not_null()
		assert_float(b.global_position.x).is_equal_approx((isl[k]["pos"] as Vector2).x, 0.001)
		assert_float(b.global_position.z).is_equal_approx((isl[k]["pos"] as Vector2).y, 0.001)
		assert_bool(bool(waves.call("_spawn_floor_free", b.global_position))).is_false()


func test_floodlights_rim_and_fog_take_their_values_from_data() -> void:
	await get_tree().process_frame
	# profil effectif : celui du jour, recouvert par look_<heure> hors du jour (crépuscule doré, 2026-12-14)
	var c: Dictionary = _data()["look_aaa"]
	var tod := RadomeLook.time_of_day(_data())
	if tod != "day":
		c = RadomeLook.merged_look(c, _data().get("look_" + tod, {}))
	var lights := arena.find_children("Projecteur*", "OmniLight3D", true, false)
	assert_int(lights.size()).is_between(4, 8)
	var r := float(_data()["play_radius"])
	var q := clampi(int(Settings.video.get("fx_quality", 2)), 0, 2)
	for n: Node in lights:
		var l := n as OmniLight3D
		# au bord : au-dessus du muret, jamais au-dessus du centre
		assert_float(Vector2(l.global_position.x, l.global_position.z).length()).is_greater(r - 2.0)
		assert_float(l.omni_range).is_equal_approx(float(c["accent_range"]), 0.001)
		assert_float(l.light_energy).is_equal_approx(float(c["accent_energy"]) if q >= 1 else float(c["accent_energy_low"]), 0.001)
	var rim := arena.find_child("ContreJour", true, false) as DirectionalLight3D
	assert_object(rim).is_not_null()
	assert_float(rim.light_energy).is_equal_approx(float(c["rim_energy"]), 0.001)
	assert_bool(rim.shadow_enabled).is_false()
	var env := (arena.get_node("WorldEnvironment") as WorldEnvironment).environment
	assert_bool(env.fog_enabled).is_true()
	assert_float(env.fog_height_density).is_equal_approx(float(c["fog_height_density"]), 0.0001)


func test_s_curve_keeps_the_celestial_day_and_its_telegraphs() -> void:
	var tod := RadomeLook.time_of_day(_data())
	if tod != "day":
		# Radôme au crépuscule (2026-12-14) : son profil d'étalonnage existe, a sa courbe en S et garde les
		# télégraphes du jour (scène encore claire)
		var hour_id := str(_data()["grade_profile_" + tod])
		var hp := ArenaGrade.profile(hour_id)
		assert_bool((hp.get("s_stops", []) as Array).size() >= 3).is_true()
		assert_str(str(hp.get("telegraph_profile", hour_id))).is_equal("day")
		assert_str(TelegraphDecal.light_profile).is_equal("day")
		return
	var id := str(_data()["grade_profile"])
	var p := ArenaGrade.profile(id)
	var day := ArenaGrade.profile("day")
	# jour céleste : mêmes extrémités, même gris moyen, même brume que le profil du jour
	for k in ["shadow", "mid", "highlight", "fog_color", "saturation_cap"]:
		assert_str(str(p[k])).is_equal(str(day[k]))
	var g := ArenaGrade.curve(p).gradient
	assert_int(g.get_point_count()).is_equal((p["s_stops"] as Array).size())
	var lo := Color(str(p["shadow"])).lerp(Color(str(p["mid"])), 0.22 / float(p["mid_at"]))
	assert_float(g.sample(0.22).get_luminance()).is_less(lo.get_luminance())
	var hi := Color(str(p["mid"])).lerp(Color(str(p["highlight"])), (0.75 - float(p["mid_at"])) / (1.0 - float(p["mid_at"])))
	assert_float(g.sample(0.75).get_luminance()).is_greater(hi.get_luminance())
	# les télégraphes gardent le profil du jour
	assert_str(TelegraphDecal.light_profile).is_equal("day")
