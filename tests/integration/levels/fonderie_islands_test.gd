extends GdUnitTestSuite
## Audit AAA 2026-12-09, constat 6 (« éclairage plat, arènes vides ») pour La Fonderie : îlots de props à mi-distance
## et plan d'éclairage en couches. Les îlots restent bas, hors du centre, loin des portes de vague et du héros, se
## contournent ; les lumières (feux de forge, haut-fourneau, brouillard de hauteur, courbe en S) viennent des données.

const SCENE := "res://src/levels/fonderie/fonderie_arena.tscn"
const FonderieIslands := preload("res://src/levels/fonderie/fonderie_islands.gd")
const ArenaGrade := preload("res://src/levels/arena/arena_grade.gd")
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
	return GameData.get_domain("arena_fonderie")


func _rules() -> Dictionary:
	return _data()["islands"]


func _gates() -> Array:
	return (GameData.get_domain("arena_maps")["maps"]["fonderie"]["arena_overrides"] as Dictionary)["gate_points"]


func test_three_or_four_low_islands_between_5_and_15_m_from_the_centre() -> void:
	var isl := FonderieIslands.islands_from(_data())
	assert_int(isl.size()).is_between(3, 4)
	var r := _rules()
	for i in isl:
		var near := FonderieIslands.footprint_distance(i, Vector2.ZERO)
		var far := (i["pos"] as Vector2).length() + Vector2((i["size"] as Vector3).x, (i["size"] as Vector3).z).length() * 0.5
		assert_float(near).override_failure_message("%s à moins de 5 m du centre" % i["kind"]) \
			.is_greater_equal(float(r["min_center_dist"]))
		assert_float((i["pos"] as Vector2).length()).is_less_equal(float(r["max_center_dist"]))
		assert_float(far).is_less(22.5)
		assert_float((i["size"] as Vector3).y).is_less_equal(float(r["max_height"]))


func test_islands_stay_clear_of_wave_gates_and_hero_start() -> void:
	var clear := float(_rules()["spawn_clear"])
	var hero := arena.get_node("Player") as Node3D
	var points: Array[Vector2] = [Vector2(hero.global_position.x, hero.global_position.z)]
	for g: Array in _gates():
		points.append(Vector2(float(g[0]), float(g[1])))
	for i in FonderieIslands.islands_from(_data()):
		for p in points:
			assert_float(FonderieIslands.footprint_distance(i, p)) \
				.override_failure_message("%s sur un point d'apparition %s" % [i["kind"], p]).is_greater_equal(clear)


func test_islands_leave_three_metre_passages_and_low_enough_to_skirt() -> void:
	var passage := float(_rules()["min_passage"])
	var isl := FonderieIslands.islands_from(_data())
	var plinths := preload("res://src/levels/fonderie/fonderie_terrain.gd").plinths_from(_data())
	for i in isl:
		for p in plinths:
			var gap := FonderieIslands.footprint_distance(i, p["pos"]) - float(p["radius"])
			assert_float(gap).is_greater_equal(passage)
		for j in isl:
			if j != i:
				var gap := FonderieIslands.footprint_distance(i, j["pos"]) \
					- Vector2((j["size"] as Vector3).x, (j["size"] as Vector3).z).length() * 0.5
				assert_float(gap).is_greater_equal(passage)
	# plus bas que la hauteur de contournement des ennemis (enemy_base.gd > _skirt_obstacles)
	var skirt := float(GameData.get_domain("enemies")["ai"]["skirt_max_height"])
	for i in isl:
		assert_float((i["size"] as Vector3).y).is_less(skirt)


func test_island_bodies_are_built_from_data_and_block_spawns() -> void:
	var bodies := get_tree().get_nodes_in_group(FonderieIslands.GROUP)
	var isl := FonderieIslands.islands_from(_data())
	assert_int(bodies.size()).is_equal(isl.size())
	for k in isl.size():
		var b := arena.find_child("Ilot%d" % k, true, false) as StaticBody3D
		assert_object(b).is_not_null()
		var want: Vector2 = isl[k]["pos"]
		assert_float(b.global_position.x).is_equal_approx(want.x, 0.001)
		assert_float(b.global_position.z).is_equal_approx(want.y, 0.001)
		assert_int(b.collision_layer & 1).is_equal(1)
		# le test « sol libre » des apparitions (wave_manager.gd > _spawn_floor_free) voit l'îlot
		var waves := arena.get_node("WaveManager")
		assert_bool(bool(waves.call("_spawn_floor_free", b.global_position))).is_false()
	# centre dégagé : un corps de 3 m posé au centre ne touche rien
	var q := PhysicsShapeQueryParameters3D.new()
	var cyl := CylinderShape3D.new()
	cyl.radius = 4.5
	cyl.height = 1.6
	q.shape = cyl
	q.transform = Transform3D(Basis.IDENTITY, Vector3(0, 0.85, 0))
	q.collision_mask = 1
	assert_array(arena.get_world_3d().direct_space_state.intersect_shape(q, 4)).is_empty()


func test_forge_fires_sit_on_the_edge_and_take_their_light_from_data() -> void:
	await get_tree().process_frame
	var c: Dictionary = _data()["lighting_peint"]
	var lights := arena.find_children("Brasero*", "OmniLight3D", true, false)
	assert_int(lights.size()).is_between(4, 8)
	var half := float(_data()["half"])
	var look := arena.get_node("ArenaLook")
	var on := int(look.get("look")) == 1 and int(look.get("quality")) >= 1
	for n: Node in lights:
		var l := n as OmniLight3D
		var p := l.global_position
		assert_float(maxf(absf(p.x), absf(p.z))).is_greater(half - float(_data()["forges"]["light_forward"]) - 0.01)
		assert_float(l.omni_range).is_equal_approx(float(c["brazier_range"]), 0.001)
		assert_float(float(l.get_meta(&"base_energy"))) \
			.is_equal_approx(float(c["brazier_energy"]) if on else float(c["brazier_energy_low"]), 0.001)
		assert_bool(l.light_color.is_equal_approx(Color(str(c["brazier_color"])))).is_true()
	var focal := arena.find_child("LueurFocale", true, false) as OmniLight3D
	assert_object(focal).is_not_null()
	assert_float(focal.omni_range).is_equal_approx(float(c["focal_range"]), 0.001)


func test_height_fog_and_s_curve_come_from_data() -> void:
	var c: Dictionary = _data()["lighting_peint"]
	var look := arena.get_node("ArenaLook")
	var before: Variant = Settings.video.get("render_look", 1)
	look.set("_applied_key", "")
	Settings.video["render_look"] = 1
	look.call("apply_look")
	Settings.video["render_look"] = before
	var env := (arena.get_node("WorldEnvironment") as WorldEnvironment).environment
	assert_bool(env.fog_enabled).is_true()
	assert_float(env.fog_height_density).is_equal_approx(float(c["fog_height_density"]), 0.0001)
	assert_float(env.fog_height).is_equal_approx(float(c["fog_height"]), 0.0001)
	var p := ArenaGrade.profile("fonderie")
	var stops: Array = p["s_stops"]
	var g := ArenaGrade.curve(p).gradient
	assert_int(g.get_point_count()).is_equal(stops.size())
	# courbe en S : bas-médium sous la droite noir → gris moyen, haut-médium au-dessus de la droite gris → blanc
	var lo := Color(str(p["shadow"])).lerp(Color(str(p["mid"])), 0.2 / float(p["mid_at"]))
	assert_float(g.sample(0.2).get_luminance()).is_less(lo.get_luminance())
	var hi := Color(str(p["mid"])).lerp(Color(str(p["highlight"])), (0.72 - float(p["mid_at"])) / (1.0 - float(p["mid_at"])))
	assert_float(g.sample(0.72).get_luminance()).is_greater(hi.get_luminance())
