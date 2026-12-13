extends GdUnitTestSuite
## Apparition R1 du Grand Recycleur (morceaux qui s'assemblent, 2026-12-11) : règles pures, places et données.

const GameData := preload("res://src/core/game_data.gd")
const BossAssembleArrival := preload("res://src/vfx/boss_assemble_arrival.gd")
const RecyclerScraps := preload("res://src/levels/recycler_scraps.gd")
const WaveManager := preload("res://src/gameplay/waves/wave_manager.gd")


func _boss() -> Dictionary:
	return GameData.get_domain("bosses")["grand_recycleur"]


func _always_free(_p: Vector2, _s: Vector3, _y: float) -> bool:
	return true


func test_big_scraps_follow_the_seed_and_keep_a_passage() -> void:
	# Arrange
	var c: Dictionary = _boss()["scraps"]
	# Act
	var a := RecyclerScraps.plan_big(1234, c, _always_free)
	var b := RecyclerScraps.plan_big(1234, c, _always_free)
	var other := RecyclerScraps.plan_big(98765, c, _always_free)
	# Assert : même graine ⇒ mêmes places (coop), autre graine ⇒ autres places ; 3 m de passage entre deux épaves
	assert_int(a.size()).is_equal(3)
	assert_bool(a[0]["pos"].is_equal_approx(b[0]["pos"])).is_true()
	assert_bool(a[0]["pos"].is_equal_approx(other[0]["pos"])).is_false()
	for i in a.size():
		var band: Array = (c["big"] as Array)[i]["radius"]
		assert_float((a[i]["pos"] as Vector2).length()).is_between(float(band[0]), float(band[1]))
		for j in range(i + 1, a.size()):
			var fi := Vector2((a[i]["size"] as Vector3).x, (a[i]["size"] as Vector3).z).length() * 0.5
			var fj := Vector2((a[j]["size"] as Vector3).x, (a[j]["size"] as Vector3).z).length() * 0.5
			assert_float((a[i]["pos"] as Vector2).distance_to(a[j]["pos"])).is_greater_equal(fi + fj + 3.0)


func test_big_scraps_are_low_enough_to_climb() -> void:
	# Act / Assert : ≤ 1 m, comme les socles (on monte dessus, la caméra et les télégraphes restent lisibles)
	for p: Dictionary in _boss()["scraps"]["big"]:
		assert_float(float((p["size"] as Array)[1])).is_less_equal(1.0)
		assert_bool(ResourceLoader.exists("res://assets/models/bosses/props/bos_prop_%s.glb" % p["model"])).is_true()


func test_decor_scraps_sit_high_beyond_the_edge() -> void:
	# Arrange : un mur haut de 4 m tout autour au-delà de 25 m
	var c: Dictionary = _boss()["scraps"]
	var top := func(p: Vector2) -> Variant:
		return Vector3(p.x, 4.0 if maxf(absf(p.x), absf(p.y)) > 25.0 else 0.0, p.y)
	# Act
	var spots := RecyclerScraps.plan_decor(77, c, top, 22.5)
	# Assert : 6 à 8, en hauteur, espacés
	assert_int(spots.size()).is_between(int(c["decor"]["count_min"]), int(c["decor"]["count_max"]))
	for s: Dictionary in spots:
		assert_float((s["pos"] as Vector3).y).is_equal(4.0)


func test_scatter_avoids_heroes() -> void:
	# Arrange
	var c: Dictionary = _boss()["scraps"]
	var hero := Vector2(10.0, 0.0)
	# Act
	var spots := RecyclerScraps.plan_big(5, c, _always_free, Vector2(10.0, 2.0), c["scatter_radius"], [hero],
			float(c["hero_clearance_m"]))
	# Assert
	assert_int(spots.size()).is_equal(3)
	for s: Dictionary in spots:
		assert_float((s["pos"] as Vector2).distance_to(hero)).is_greater(float(c["hero_clearance_m"]))
		assert_float((s["pos"] as Vector2).distance_to(Vector2(10.0, 2.0))).is_between(6.0, 18.0)


func test_arc_and_assembly_timing() -> void:
	# Arrange
	var a: Dictionary = _boss()["arrival"]
	# Act / Assert : arc fermé aux deux bouts ; envols échelonnés ; tout arrive avant la vapeur ; cri puis carte
	assert_vector(RecyclerScraps.arc(Vector3(10, 0, 0), Vector3.ZERO, 6.0, 0.5)).is_equal_approx(Vector3(5, 6, 0),
			Vector3.ONE * 0.001)
	assert_vector(RecyclerScraps.arc(Vector3(10, 0, 0), Vector3.ZERO, 6.0, 1.0)).is_equal_approx(Vector3.ZERO,
			Vector3.ONE * 0.001)
	# Act / Assert (2026-12-12) : un à un, à écart constant ; tout posé avant la vapeur ; cri puis carte, dans intro_time
	var c: Dictionary = _boss()["scraps"]
	var most := (c["big"] as Array).size() + int(c["floor"]["count_max"]) + int(c["decor"]["count_max"])
	for n in [1, 9, most]:
		var step := BossAssembleArrival.snap_step(n, a)
		for i in n:
			assert_float(BossAssembleArrival.land_time(i, n, a)).is_greater(BossAssembleArrival.lift_time(i, n, a))
			assert_float(BossAssembleArrival.land_time(i, n, a)).is_less(BossAssembleArrival.join_time(n, a))
			if i > 0:
				assert_float(BossAssembleArrival.land_time(i, n, a) - BossAssembleArrival.land_time(i - 1, n, a)) \
						.is_equal_approx(step, 0.0001)
		assert_float(BossAssembleArrival.roar_time(n, a)).is_greater(BossAssembleArrival.join_time(n, a))
		assert_float(BossAssembleArrival.reveal_time(n, a)).is_greater_equal(BossAssembleArrival.roar_time(n, a))
		assert_float(BossAssembleArrival.reveal_time(n, a)).is_less(float(_boss()["intro_time"]))
	# Assez d'écart pour voir et sentir chaque pièce se poser
	assert_float(BossAssembleArrival.snap_step(most, a)).is_greater_equal(0.2)


## Le boss se construit pièce par pièce (2026-12-12, « comme un Lego ») : chaque pièce a ses morceaux, dans l'ordre ;
## elle apparaît à la pose de son dernier morceau ; les scies sont les dernières.
func test_body_is_built_part_by_part() -> void:
	# Arrange
	var parts: int = (_boss()["arrival"]["lego"]["parts"] as Array).size()
	for n in [9, 16, 21, 23]:
		# Act / Assert : pièces dans l'ordre, sans trou, la dernière avec le dernier morceau
		var prev := 0
		for i in n:
			var p := BossAssembleArrival.part_of_piece(i, n, parts)
			assert_int(p).is_between(prev, prev + (1 if n >= parts else parts))
			prev = p
		assert_int(BossAssembleArrival.last_piece_of_part(parts - 1, n, parts)).is_equal(n - 1)
		for p in parts:
			var last := BossAssembleArrival.last_piece_of_part(p, n, parts)
			assert_int(last).is_between(0, n - 1)
			if p > 0:
				assert_int(last).is_greater_equal(BossAssembleArrival.last_piece_of_part(p - 1, n, parts))
	assert_array((_boss()["arrival"]["lego"]["parts"] as Array).back()).contains(["saw_R"])


## Les scies restent figées pendant la construction, puis montent en régime en accélérant jusqu'au plein régime ; le
## cri vient après le retour de la caméra, et tout tient dans intro_time.
func test_saws_spin_up_last_then_roar() -> void:
	# Arrange
	var a: Dictionary = _boss()["arrival"]
	var n := 21
	var s0 := BossAssembleArrival.spin_start(n, a)
	var s1 := BossAssembleArrival.spin_end(n, a)
	# Act / Assert
	assert_float(s0).is_greater(BossAssembleArrival.join_time(n, a))
	assert_float(BossAssembleArrival.spin_power(BossAssembleArrival.join_time(n, a), n, a)).is_equal(0.0)
	assert_float(BossAssembleArrival.spin_power(lerpf(s0, s1, 0.5), n, a)).is_between(0.05, 0.5)
	assert_float(BossAssembleArrival.spin_power(s1, n, a)).is_equal(1.0)
	assert_float(BossAssembleArrival.roar_time(n, a)).is_greater(s1)
	assert_float(BossAssembleArrival.drop_curve(0.0)).is_equal(1.0)
	assert_float(BossAssembleArrival.drop_curve(2.0)).is_equal(0.0)


## Les morceaux arrivent en faisant le tour de l'arène (tri par angle autour du boss, à partir de l'angle donné).
func test_arrival_order_sweeps_around_the_boss() -> void:
	# Arrange : quatre morceaux aux quatre points cardinaux, dans le désordre
	var homes := [Vector3(0, 0, -10), Vector3(10, 0, 0), Vector3(-10, 0, 0), Vector3(0, 0, 10)]
	# Act
	var order := BossAssembleArrival.arrival_order(homes, Vector3.ZERO, 0.0)
	# Assert : +X (0), +Z (π/2), −X (π), −Z (3π/2)
	assert_array(order).is_equal([1, 3, 2, 0])


func test_floor_scraps_spread_all_around_inside_the_play_area() -> void:
	# Arrange
	var c: Dictionary = _boss()["scraps"]
	var f: Dictionary = c["floor"]
	var clear := float(c["center_clear_m"])
	for seed_value in [1, 77, 1234]:
		# Act
		var spots := RecyclerScraps.plan_floor(seed_value, c, _always_free, [], clear)
		var again := RecyclerScraps.plan_floor(seed_value, c, _always_free, [], clear)
		# Assert : nombre voulu, même graine ⇒ mêmes places, dans la couronne hors du centre, espacés
		assert_int(spots.size()).is_between(int(f["count_min"]), int(f["count_max"]))
		assert_bool((spots[0]["pos"] as Vector2).is_equal_approx(again[0]["pos"])).is_true()
		for i in spots.size():
			var r := (spots[i]["pos"] as Vector2).length()
			assert_float(r).is_between(clear, float((f["radius"] as Array)[1]) + 0.01)
			for j in range(i + 1, spots.size()):
				assert_float((spots[i]["pos"] as Vector2).distance_to(spots[j]["pos"])).is_greater_equal(float(f["spacing_m"]))
		assert_int(_quadrants(spots.map(func(s: Dictionary) -> Vector2: return s["pos"]))).is_equal(4)


## Les morceaux du décor entourent l'arène : au moins un dans chaque quart.
func test_decor_scraps_surround_the_arena() -> void:
	# Arrange : un mur haut de 4 m tout autour au-delà de 25 m
	var c: Dictionary = _boss()["scraps"]
	var top := func(p: Vector2) -> Variant:
		return Vector3(p.x, 4.0 if maxf(absf(p.x), absf(p.y)) > 25.0 else 0.0, p.y)
	for seed_value in [3, 77, 4242]:
		# Act
		var spots := RecyclerScraps.plan_decor(seed_value, c, top, 22.5)
		# Assert
		assert_int(_quadrants(spots.map(func(s: Dictionary) -> Vector2:
			return Vector2((s["pos"] as Vector3).x, (s["pos"] as Vector3).z)))).is_equal(4)


func _quadrants(points: Array) -> int:
	var seen := {}
	for p: Vector2 in points:
		seen[int(p.x >= 0.0) * 2 + int(p.y >= 0.0)] = true
	return seen.size()


func test_final_boss_is_known_from_the_start() -> void:
	# Arrange
	var bosses: Dictionary = GameData.get_domain("bosses")
	var modes: Dictionary = GameData.get_domain("arena_waves")["modes"]
	# Act / Assert : partie complète = Recycleur ; tranche = tirage à graine, stable
	assert_str(WaveManager.final_boss_for(modes["complete"], bosses, 42)).is_equal("grand_recycleur")
	var drawn := WaveManager.final_boss_for(modes["tranche"], bosses, 42)
	assert_str(WaveManager.final_boss_for(modes["tranche"], bosses, 42)).is_equal(drawn)
	assert_array(bosses["final_boss_pool"]).contains([drawn])
	assert_bool(RecyclerScraps.wanted("grand_recycleur", false)).is_true()
	assert_bool(RecyclerScraps.wanted("contremaitre", false)).is_false()


func test_assembly_sounds_are_declared_and_exist() -> void:
	# Arrange
	var events: Dictionary = GameData.get_domain("audio")["events"]
	# Act / Assert
	for e: String in ["recycleur_envol", "recycleur_emboite", "recycleur_vapeur", "porte_grincement", "porte_chute"]:
		assert_bool(events.has(e)).override_failure_message(e).is_true()
		for f: String in (events[e] as Dictionary)["files"]:
			assert_bool(FileAccess.file_exists("res://assets/audio/sfx/" + f)).override_failure_message(f).is_true()


## Le centre de l'arène reste dégagé : aucune épave n'empiète sur `center_clear_m` (consignes des arènes).
func test_big_scraps_leave_the_arena_center_clear() -> void:
	# Arrange
	var c: Dictionary = _boss()["scraps"]
	var clear := float(c["center_clear_m"])
	for seed_value in [1, 77, 1234, 98765]:
		# Act
		var spots := RecyclerScraps.plan_big(seed_value, c, _always_free, Vector2.ZERO, [], [], 0.0, clear)
		# Assert
		assert_int(spots.size()).is_equal(3)
		for s: Dictionary in spots:
			var foot := Vector2((s["size"] as Vector3).x, (s["size"] as Vector3).z).length() * 0.5
			assert_float((s["pos"] as Vector2).length() - foot).is_greater_equal(clear)


## Même au sol (repli), un petit morceau reste hors de l'aire carrée, y compris dans les diagonales.
func test_decor_scraps_stay_outside_the_square_play_area() -> void:
	# Arrange : sol plat partout (aucune hauteur), aire de jeu carrée de ±22,5 m
	var c: Dictionary = _boss()["scraps"]
	var ground := func(p: Vector2) -> Variant:
		return Vector3(p.x, 0.0, p.y)
	for seed_value in [1, 77, 1234, 98765, 4242]:
		# Act
		var spots := RecyclerScraps.plan_decor(seed_value, c, ground, 22.5)
		# Assert
		for s: Dictionary in spots:
			var p := s["pos"] as Vector3
			assert_float(maxf(absf(p.x), absf(p.z))).is_greater_equal(22.5 + float((c["decor"]["beyond_edge_m"] as Array)[0]) - 0.01)
