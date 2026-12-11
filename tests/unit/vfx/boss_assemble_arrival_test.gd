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
	assert_float(BossAssembleArrival.lift_time(1, a)).is_greater(BossAssembleArrival.lift_time(0, a))
	for i in 11:
		assert_float(BossAssembleArrival.land_time(i, 11, a)).is_greater(BossAssembleArrival.lift_time(i, a))
		assert_float(BossAssembleArrival.land_time(i, 11, a)).is_less_equal(float(a["join_t"]))
	assert_float(float(a["roar_t"])).is_greater(float(a["join_t"]))
	assert_float(float(a["reveal_t"])).is_greater_equal(float(a["roar_t"]))
	assert_float(float(a["reveal_t"])).is_less(float(_boss()["intro_time"]))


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
