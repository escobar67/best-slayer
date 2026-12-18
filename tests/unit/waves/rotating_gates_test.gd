extends GdUnitTestSuite
## Portails tournants (PROTOTYPE 2026-12-17, `rotating_gates.gd`) : graine partagée, plafond visible, lueur avant la
## sortie, distance aux héros, porte qui attend, pas de point répété dans la vague ni deux vagues de suite.
## Données : la carte cachée `proto_portails` de `arena_maps.json`.

const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const RotatingGates := preload("res://src/gameplay/waves/rotating_gates.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")

const STEP := 1.0 / 60.0
const CENTER := Vector3.ZERO

var cfg: Dictionary


func before_test() -> void:
	cfg = MapCatalog.arena_cfg(GameData.get_domain("arena_waves"), GameData.get_domain("arena_maps"), "proto_portails")


func _s(key: String) -> float:
	return float(RotatingGates.settings(cfg)[key])


## Joue `seconds` s de vague : un groupe sort dès qu'il peut, au plus un toutes les `group_interval` s (comme
## WaveManager). Renvoie l'historique des sorties.
func _play(rot: RotatingGates, rng: GameRng, heroes: Array, seconds: float) -> Array[int]:
	var exits: Array[int] = []
	var t := 0.0
	var timer := 0.0
	var interval := float(cfg.get("group_interval", 0.7))
	while t < seconds:
		rot.tick(STEP, heroes, rng)
		timer -= STEP
		if timer <= 0.0:
			var g := rot.ready_gate(heroes)
			if g >= 0:
				exits.append(g)
				rot.note_group(g)
				timer = interval
		t += STEP
	return exits


func test_proto_map_enables_rotating_gates_and_real_maps_do_not() -> void:
	# Arrange
	var maps: Dictionary = GameData.get_domain("arena_maps")
	var waves: Dictionary = GameData.get_domain("arena_waves")
	# Act / Assert
	assert_bool(RotatingGates.enabled(cfg)).is_true()
	assert_int((cfg["gate_points"] as Array).size()).is_equal(14)
	for id: String in MapCatalog.ids(maps):
		assert_bool(RotatingGates.enabled(MapCatalog.arena_cfg(waves, maps, id))).is_false()
	assert_bool(MapCatalog.ids(maps).has("proto_portails")).is_false()


func test_same_seed_same_heroes_gives_same_portals() -> void:
	# Arrange
	var a := RotatingGates.new(cfg)
	var b := RotatingGates.new(cfg)
	var ra := GameRng.new(77)
	var rb := GameRng.new(77)
	# Act
	a.begin_wave([CENTER], ra)
	b.begin_wave([CENTER], rb)
	var ea := _play(a, ra, [CENTER], 40.0)
	var eb := _play(b, rb, [CENTER], 40.0)
	# Assert
	assert_array(ea).is_equal(eb)
	assert_array(a.used_wave).is_equal(b.used_wave)


func test_two_to_three_alive_and_never_more_than_three_visible() -> void:
	for seed in 30:
		# Arrange
		var rot := RotatingGates.new(cfg)
		var rng := GameRng.new(seed)
		# Act
		rot.begin_wave([CENTER], rng, Callable(), 5)
		# Assert
		assert_int(rot.target).is_between(2, 3)
		var t := 0.0
		while t < 30.0:
			rot.tick(STEP, [CENTER], rng)
			var g := rot.ready_gate([CENTER])
			if g >= 0:
				rot.note_group(g)
			assert_int(rot.visible_count()).is_less_equal(3)
			t += STEP


func test_no_exit_before_the_glow_has_shown_for_warn_time() -> void:
	# Arrange
	var rot := RotatingGates.new(cfg)
	var rng := GameRng.new(5)
	rot.begin_wave([CENTER], rng)
	var t := 0.0
	# Act : juste avant la fin de la lueur
	while t < _s("warn_time") - 2.0 * STEP:
		rot.tick(STEP, [CENTER], rng)
		assert_int(rot.ready_gate([CENTER])).is_equal(-1)
		t += STEP
	rot.tick(4.0 * STEP, [CENTER], rng)
	# Assert : la lueur passée, un portail est prêt
	assert_int(rot.ready_gate([CENTER])).is_greater_equal(0)


func test_portals_open_at_least_ten_meters_from_every_hero() -> void:
	# Arrange : un héros collé au point 2 (23, 0), l'autre au point 7 (-23, 0)
	var heroes := [Vector3(22.0, 0.0, 0.0), Vector3(-22.0, 0.0, 0.0)]
	var pts := RotatingGates.new(cfg).points()
	for seed in 30:
		var rot := RotatingGates.new(cfg)
		var rng := GameRng.new(seed)
		# Act
		rot.begin_wave(heroes, rng)
		_play(rot, rng, heroes, 20.0)
		# Assert
		for id in rot.used_wave:
			for h: Vector3 in heroes:
				assert_float(SpawnPlacer.flat_distance(pts[id], h)).is_greater_equal(_s("hero_min_distance"))


func test_door_waits_when_a_hero_stands_near_it_then_relocates() -> void:
	# Arrange : vague ouverte, lueur passée
	var rot := RotatingGates.new(cfg)
	var rng := GameRng.new(11)
	rot.begin_wave([CENTER], rng)
	rot.tick(_s("warn_time") + STEP, [CENTER], rng)
	var pts := rot.points()
	# Act : un héros sur chaque portail ouvert
	var campers: Array = []
	for id in rot.active_ids():
		campers.append(pts[id])
	var blocked_ids := rot.active_ids()
	# Assert : aucune sortie tant qu'ils y restent
	assert_int(rot.ready_gate(campers)).is_equal(-1)
	# Act : ils y restent plus que blocked_close_time → les portails se relogent ailleurs
	var t := 0.0
	while t < _s("blocked_close_time") + _s("close_time") + _s("warn_time") + 0.5:
		rot.tick(STEP, campers, rng)
		t += STEP
	# Assert
	for id in blocked_ids:
		assert_int(rot.state_of(id)).is_equal(-1)
	assert_int(rot.ready_gate(campers)).is_greater_equal(0)


func test_point_not_reused_in_wave_nor_next_wave_while_points_remain() -> void:
	# Arrange : vague courte (≤ 5 ouvertures sur 14 points)
	var rot := RotatingGates.new(cfg)
	var rng := GameRng.new(3)
	rot.begin_wave([CENTER], rng)
	_play(rot, rng, [CENTER], 4.0)
	var first := rot.used_wave.duplicate()
	assert_int(first.size()).is_less_equal(5)
	# Act
	rot.stop()
	rot.tick(1.0, [CENTER], rng)
	rot.begin_wave([CENTER], rng)
	_play(rot, rng, [CENTER], 4.0)
	# Assert : aucun doublon dans une vague, aucun point de la vague précédente
	for wave: Array in [first, rot.used_wave]:
		var seen := {}
		for id: int in wave:
			assert_bool(seen.has(id)).is_false()
			seen[id] = true
	for id in rot.used_wave:
		assert_bool(first.has(id)).is_false()


func test_long_wave_keeps_spawning_when_points_run_out() -> void:
	# Arrange : 60 s de sorties, plus d'ouvertures que de points
	var rot := RotatingGates.new(cfg)
	var rng := GameRng.new(9)
	rot.begin_wave([CENTER], rng)
	# Act
	var exits := _play(rot, rng, [CENTER], 60.0)
	# Assert : les sorties continuent ; jamais deux portails au même point en même temps
	assert_int(rot.used_wave.size()).is_greater(14)
	assert_int(exits.size()).is_greater(60)
	var ids := rot.active_ids()
	var uniq := {}
	for id in ids:
		uniq[id] = true
	assert_int(uniq.size()).is_equal(ids.size())


func test_stop_closes_everything_and_nothing_reopens() -> void:
	# Arrange
	var rot := RotatingGates.new(cfg)
	var rng := GameRng.new(1)
	rot.begin_wave([CENTER], rng)
	# Act
	rot.stop()
	rot.tick(_s("close_time") + STEP, [CENTER], rng)
	# Assert
	assert_int(rot.visible_count()).is_equal(0)
	assert_int(rot.ready_gate([CENTER])).is_equal(-1)


func test_four_coop_heroes_spread_on_the_ring_still_leave_a_free_portal() -> void:
	# Arrange : 4 héros (coop au plus) chacun à mi-chemin de deux points, le pire placement sur l'anneau
	var pts := RotatingGates.new(cfg).points()
	var heroes: Array = []
	for k: int in [0, 4, 7, 11]:
		heroes.append((pts[k] + pts[(k + 1) % pts.size()]) * 0.5)
	for seed in 20:
		var rot := RotatingGates.new(cfg)
		var rng := GameRng.new(seed)
		# Act
		rot.begin_wave(heroes, rng)
		rot.tick(_s("warn_time") + STEP, heroes, rng)
		# Assert : au moins un portail ouvert et prêt, loin de tous les héros
		assert_int(rot.ready_gate(heroes)).is_greater_equal(0)


func test_more_portals_as_waves_go_up_to_seven() -> void:
	# Arrange
	var targets := {}
	for w: int in [1, 4, 8, 12, 16, 20, 60]:
		var top := 0
		var visible_top := 0
		for seed in 20:
			var rot := RotatingGates.new(cfg)
			var rng := GameRng.new(seed)
			# Act
			rot.begin_wave([CENTER], rng, Callable(), w)
			top = maxi(top, rot.target)
			visible_top = maxi(visible_top, rot.max_visible())
			# Assert : plafond (7) demandé par Juan David le 2026-12-17
			assert_int(rot.visible_count()).is_less_equal(7)
		targets[w] = top
		assert_int(visible_top).is_less_equal(7)
	# Assert : le nombre de portails ne baisse jamais au fil de la partie
	assert_int(targets[1]).is_equal(2)
	assert_int(targets[4]).is_greater_equal(targets[1])
	for pair: Array in [[4, 8], [8, 12], [12, 16], [16, 20]]:
		assert_int(targets[pair[1]]).is_greater_equal(targets[pair[0]])
	assert_int(targets[20]).is_equal(7)
	assert_int(targets[60]).is_equal(7)


func test_late_wave_with_seven_portals_keeps_rotating_away_from_hero() -> void:
	# Arrange : vague 25, héros au bord de l'anneau
	var hero := Vector3(0.0, 0.0, 20.0)
	var pts := RotatingGates.new(cfg).points()
	var rot := RotatingGates.new(cfg)
	var rng := GameRng.new(42)
	rot.begin_wave([hero], rng, Callable(), 25)
	# Act
	var exits := _play(rot, rng, [hero], 30.0)
	# Assert : 7 au plus, jamais ouvert à moins de hero_min_distance, ça tourne
	assert_int(rot.visible_count()).is_less_equal(7)
	assert_int(exits.size()).is_greater(20)
	for id in rot.used_wave:
		assert_float(SpawnPlacer.flat_distance(pts[id], hero)).is_greater_equal(_s("hero_min_distance"))


func test_endless_mode_climbs_to_fifteen_portals_on_its_own_ring() -> void:
	# Arrange : mode infini, vague 60 et au-delà
	for w: int in [60, 200]:
		var rot := RotatingGates.new(cfg, true)
		var rng := GameRng.new(w)
		# Act
		rot.begin_wave([CENTER], rng, Callable(), w)
		var exits := _play(rot, rng, [CENTER], 20.0)
		# Assert : 20 points, 14 à 15 portails visés, jamais plus de 15 à l'écran
		assert_int(rot.points().size()).is_equal(20)
		assert_int(rot.target).is_between(14, 15)
		assert_int(rot.visible_count()).is_less_equal(15)
		assert_int(exits.size()).is_greater(10)


func test_classic_mode_stays_at_seven_even_on_wave_sixty() -> void:
	# Arrange
	var rot := RotatingGates.new(cfg)
	# Act
	rot.begin_wave([CENTER], GameRng.new(1), Callable(), 60)
	# Assert
	assert_int(rot.target).is_less_equal(7)
	assert_int(rot.points().size()).is_equal(14)
