extends GdUnitTestSuite
## GDD Vagues & apparitions R9b, F6b (portes des vagues, 2026-12-02) : nombre de portes, tirage (jamais les portes de
## la vague précédente, séparation, déterminisme), point d'arrivée d'un groupe à sa porte. Logique pure (`wave_gates.gd`)
## sur les vraies données (`arena_waves.json`, `arena_maps.json`).

const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const WaveGates := preload("res://src/gameplay/waves/wave_gates.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")

const MAPS := ["cour", "radome", "fonderie"]


func _cfg(map_id: String) -> Dictionary:
	return MapCatalog.arena_cfg(GameData.get_domain("arena_waves"), GameData.get_domain("arena_maps"), map_id)


func _always_free(_p: Vector3) -> bool:
	return true


func test_gates_are_enabled_on_both_maps_with_points_inside_the_arena() -> void:
	for map_id: String in MAPS:
		var cfg := _cfg(map_id)
		assert_bool(WaveGates.enabled(cfg)).override_failure_message(map_id).is_true()
		var pts := WaveGates.points(cfg)
		# quatre portes depuis l'avis extérieur du 2026-12-05 (une ou deux servent par vague)
		assert_int(pts.size()).override_failure_message(map_id).is_greater_equal(4)
		for p in pts:
			assert_bool(SpawnPlacer.in_arena(p, cfg)).override_failure_message("%s %s" % [map_id, p]).is_true()
			# 2026-12-20 : au bord ou à l'intérieur, mais jamais au centre (le héros y démarre)
			assert_float(Vector2(p.x, p.z).length()).is_greater(float(WaveGates.settings(cfg)["pick_hero_clearance"]))


## 2026-12-20 : trois portes dès la vague 1 en solo comme en coop, quatre à partir de `late_from_wave`.
func test_three_gates_early_four_later_and_three_in_coop() -> void:
	var cfg := _cfg("cour")
	var g := WaveGates.settings(cfg)
	var late := int(g["late_from_wave"])
	assert_int(WaveGates.count(1, 1, cfg)).is_equal(int(g["count"]))
	assert_int(WaveGates.count(late - 1, 1, cfg)).is_equal(3)
	assert_int(WaveGates.count(late, 1, cfg)).is_equal(4)
	assert_int(WaveGates.count(1, 2, cfg)).is_equal(3)


func test_no_gate_of_the_previous_wave_is_reused_over_200_waves() -> void:
	for map_id: String in MAPS:
		var cfg := _cfg(map_id)
		var pts := WaveGates.points(cfg)
		var rng := GameRng.new(20261202)
		var prev: Array[int] = []
		for w in range(1, 201):
			var ids := WaveGates.pick(pts, WaveGates.count(w, 1, cfg), prev, cfg, rng, _always_free)
			assert_int(ids.size()).is_equal(WaveGates.count(w, 1, cfg))
			for i in ids:
				assert_bool(prev.has(i)).override_failure_message("%s vague %d : porte %d reprise" % [map_id, w, i]).is_false()
			prev = ids


func test_two_gates_of_a_wave_are_far_apart() -> void:
	for map_id: String in MAPS:
		var cfg := _cfg(map_id)
		var pts := WaveGates.points(cfg)
		var min_sep := float(WaveGates.settings(cfg)["min_separation"])
		var rng := GameRng.new(77)
		var prev: Array[int] = []
		for w in 300:
			var ids := WaveGates.pick(pts, 2, prev, cfg, rng, _always_free)
			assert_int(ids.size()).is_equal(2)
			assert_int(ids[0]).is_not_equal(ids[1])
			assert_float(SpawnPlacer.flat_distance(pts[ids[0]], pts[ids[1]])).is_greater_equal(min_sep)
			prev = ids


func test_every_gate_gets_used_over_a_match() -> void:
	var cfg := _cfg("cour")
	var pts := WaveGates.points(cfg)
	var rng := GameRng.new(5)
	var seen := {}
	var prev: Array[int] = []
	for w in range(1, 21):
		prev = WaveGates.pick(pts, WaveGates.count(w, 1, cfg), prev, cfg, rng, _always_free)
		for i in prev:
			seen[i] = true
	assert_int(seen.size()).is_equal(pts.size())


func test_same_seed_same_gates() -> void:
	var cfg := _cfg("radome")
	var pts := WaveGates.points(cfg)
	var a: Array = []
	var b: Array = []
	for out: Array in [a, b]:
		var rng := GameRng.new(424242)
		var prev: Array[int] = []
		for w in range(1, 21):
			prev = WaveGates.pick(pts, WaveGates.count(w, 1, cfg), prev, cfg, rng, _always_free)
			out.append(prev.duplicate())
	assert_array(a).is_equal(b)


func test_unusable_gate_is_never_picked() -> void:
	var cfg := _cfg("cour")
	var pts := WaveGates.points(cfg)
	var blocked := pts[0]
	var usable := func(p: Vector3) -> bool: return p.distance_to(blocked) > 0.1
	var rng := GameRng.new(9)
	for i in 200:
		assert_bool(WaveGates.pick(pts, 2, [], cfg, rng, usable).has(0)).is_false()


func test_group_arrives_within_spread_of_its_gate_and_far_from_heroes() -> void:
	var cfg := _cfg("cour")
	var gate := WaveGates.points(cfg)[2]
	var spread := float(WaveGates.settings(cfg)["spread"])
	var hero := Vector3.ZERO
	var rng := GameRng.new(31)
	for i in 300:
		var p := WaveGates.spawn_at(gate, [hero], [], cfg, rng, _always_free)
		assert_bool(p == Vector3.INF).is_false()
		assert_float(SpawnPlacer.flat_distance(p, gate)).is_less_equal(spread + 0.001)
		assert_float(SpawnPlacer.flat_distance(p, hero)).is_greater_equal(float(cfg["spawn_min_distance"]))


func test_hero_camping_on_the_gate_blocks_it() -> void:
	var cfg := _cfg("cour")
	var gate := WaveGates.points(cfg)[2]
	var rng := GameRng.new(3)
	assert_bool(WaveGates.spawn_at(gate, [gate], [], cfg, rng, _always_free) == Vector3.INF).is_true()


func test_disabled_gates_mean_ring_only() -> void:
	var cfg := _cfg("cour")
	var g: Dictionary = (cfg["gates"] as Dictionary).duplicate()
	g["enabled"] = false
	cfg["gates"] = g
	assert_bool(WaveGates.enabled(cfg)).is_false()
	cfg.erase("gates")
	assert_bool(WaveGates.enabled(cfg)).is_false()


## Faille : une porte violette de plus tant que la vague n'en ouvre que 3 (2026-12-20 : 4 portes au total, le plafond) ;
## jamais plus de `max_count` (4).
func test_rift_wave_opens_one_more_gate_and_never_more_than_four() -> void:
	var cfg := _cfg("cour")
	var g := WaveGates.settings(cfg)
	assert_int(WaveGates.count(2, 1, cfg, true)).is_equal(int(g["rift_count"]))
	assert_int(WaveGates.count(2, 1, cfg, true)).is_equal(WaveGates.count(2, 1, cfg, false) + 1)
	assert_int(WaveGates.count(int(g["rift_late_from_wave"]), 1, cfg, true)).is_equal(int(g["max_count"]))
	var lots := cfg.duplicate(true)
	lots["gates"]["count_late"] = 9
	lots["gates"]["rift_count_late"] = 9
	for w in [1, 4, 12, 50, 200]:
		for heroes in [1, 4]:
			assert_int(WaveGates.count(w, heroes, lots, true)).is_less_equal(int(g["max_count"]))


## Les portes en plus d'une Faille complètent celles déjà annoncées, sans en reprendre une, et restent écartées.
func test_rift_extra_gates_complete_the_announced_ones() -> void:
	var cfg := _cfg("cour")
	var pts := WaveGates.points(cfg)
	for s in 20:
		var chosen := WaveGates.pick(pts, 2, [], cfg, GameRng.new(1000 + s), _always_free)
		var more := WaveGates.pick_more(pts, chosen, 3, [], cfg, GameRng.new(2000 + s), _always_free)
		assert_int(more.size()).is_equal(3)
		for i in chosen:
			assert_bool(more.has(i)).is_true()
		var uniq := {}
		for i in more:
			uniq[i] = true
		assert_int(uniq.size()).is_equal(3)


## Retour de Juan David (2026-12-20) : en solo, une seule porte sortait tous les monstres, on les alignait et la vague
## tombait trop vite. Dès la vague 1, chaque vague arrive par au moins 3 portes qui encerclent le centre : aucun
## demi-plan (vu du centre) ne contient toutes les portes, l'écart d'angle entre deux portes voisines reste ≤ 180°.
func test_solo_waves_come_from_three_gates_surrounding_the_centre() -> void:
	for map_id: String in MAPS:
		# Arrange
		var cfg := _cfg(map_id)
		var pts := WaveGates.points(cfg)
		var rng := GameRng.new(20261220)
		var prev: Array[int] = []
		for w in range(1, 41):
			# Act
			var n := WaveGates.count(w, 1, cfg)
			var ids := WaveGates.pick(pts, n, prev, cfg, rng, _always_free)
			# Assert
			assert_int(n).override_failure_message("%s vague %d : %d porte(s)" % [map_id, w, n]).is_greater_equal(3)
			assert_float(WaveGates.widest_gap_deg(pts, ids)).override_failure_message("%s vague %d : portes %s du même côté" % [map_id, w, ids]) \
				.is_less_equal(180.5)
			prev = ids



## Retour de Juan David (2026-12-20, 2e) : les portes ne sont pas seulement au bord, elles s'ouvrent « un peu partout ».
## Chaque carte a des points à l'intérieur de l'arène, et sur une partie on en voit s'ouvrir.
func test_gates_also_open_inside_the_arena() -> void:
	for map_id: String in MAPS:
		# Arrange
		var cfg := _cfg(map_id)
		var pts := WaveGates.points(cfg)
		var inner := float(cfg["gate_slabs"]["min_radius"])   # sous ce rayon : porte de l'intérieur, sans dalle
		var rng := GameRng.new(20261221)
		var prev: Array[int] = []
		var inside := 0
		# Act : 20 vagues en solo
		for w in range(1, 21):
			prev = WaveGates.pick(pts, WaveGates.count(w, 1, cfg), prev, cfg, rng, _always_free)
			for i in prev:
				if Vector2(pts[i].x, pts[i].z).length() < inner:
					inside += 1
		# Assert
		assert_int(pts.size()).override_failure_message(map_id).is_less_equal(16)   # 16 bits réseau par état
		assert_int(inside).override_failure_message("%s : aucune porte à l'intérieur" % map_id).is_greater(5)


## Une porte de l'intérieur ne s'annonce pas sous les pieds d'un héros (`pick_hero_clearance`).
func test_gate_too_close_to_a_hero_is_not_usable() -> void:
	var cfg := _cfg("cour")
	var clearance := float(WaveGates.settings(cfg)["pick_hero_clearance"])
	var gate := Vector3(4.59, 0.0, -11.09)
	assert_bool(WaveGates.clear_of_heroes(gate, [gate + Vector3(clearance - 0.5, 0.0, 0.0)], cfg)).is_false()
	assert_bool(WaveGates.clear_of_heroes(gate, [gate + Vector3(clearance + 0.5, 0.0, 0.0)], cfg)).is_true()
