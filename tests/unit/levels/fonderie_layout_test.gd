extends GdUnitTestSuite
## La Fonderie jouable (2026-12-03) : règles du GDD Arène procédurale appliquées aux vraies données
## (`arena_fonderie.json`, `arena_maps.json > fonderie`) : surface (F1, arènes fixes ≤ 3 000 m²), passages ≥ 3 m
## (règle 4b), obstacles bas (règle 7), portes de vague ≥ 5 sur sol libre (Dependencies), réglages de vagues cohérents
## avec le muret.

const GameData := preload("res://src/core/game_data.gd")
const MapCatalog := preload("res://src/core/map_catalog.gd")
const WaveGates := preload("res://src/gameplay/waves/wave_gates.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")
const FonderieTerrain := preload("res://src/levels/fonderie/fonderie_terrain.gd")

const MIN_PASSAGE := 3.0
const MAX_OBSTACLE_HEIGHT := 2.5

var data: Dictionary
var cfg: Dictionary
var half: float
var plinths: Array[Dictionary]


func before_test() -> void:
	data = GameData.get_domain("arena_fonderie")
	cfg = MapCatalog.arena_cfg(GameData.get_domain("arena_waves"), GameData.get_domain("arena_maps"), "fonderie")
	half = float(data["half"])
	plinths = FonderieTerrain.plinths_from(data)


func test_court_surface_fits_the_fixed_arena_budget() -> void:
	var area := (half * 2.0) * (half * 2.0)
	assert_float(area).is_between(1400.0, 3000.0)


func test_plinths_are_low_and_leave_passages_to_the_wall_and_between_them() -> void:
	assert_int(plinths.size()).is_equal(2)
	for p: Dictionary in plinths:
		var pos: Vector2 = p["pos"]
		var r := float(p["radius"])
		assert_float(float(p["height"])).is_less_equal(MAX_OBSTACLE_HEIGHT)
		assert_float(half - maxf(absf(pos.x), absf(pos.y)) - r).is_greater_equal(MIN_PASSAGE)
	var a: Dictionary = plinths[0]
	var b: Dictionary = plinths[1]
	var gap := (a["pos"] as Vector2).distance_to(b["pos"]) - float(a["radius"]) - float(b["radius"])
	assert_float(gap).is_greater_equal(MIN_PASSAGE)


func test_centre_stays_clear_for_the_hero_spawn() -> void:
	for p: Dictionary in plinths:
		# règle 4e : rien à moins de 1,5 m du point d'apparition du héros (0, 9) ni du centre
		assert_float((p["pos"] as Vector2).distance_to(Vector2(0, 9)) - float(p["radius"])).is_greater(1.5)
		assert_float((p["pos"] as Vector2).length() - float(p["radius"])).is_greater(1.5)


func test_at_least_five_gates_inside_the_wall_away_from_the_plinths() -> void:
	var pts := WaveGates.points(cfg)
	assert_int(pts.size()).is_greater_equal(5)
	for g: Vector3 in pts:
		assert_bool(SpawnPlacer.in_arena(g, cfg)).override_failure_message(str(g)).is_true()
		assert_float(maxf(absf(g.x), absf(g.z))).is_less(half)
		for p: Dictionary in plinths:
			assert_float(Vector2(g.x, g.z).distance_to(p["pos"]) - float(p["radius"])).is_greater(MIN_PASSAGE)


func test_spawn_square_stays_inside_and_escape_lies_behind_the_wall() -> void:
	var inner := float(cfg["arena_half_size"])
	assert_float(inner).is_less(half)
	# un ennemi collé à la face du muret n'est pas « échappé » ; derrière le muret, il l'est
	assert_bool(SpawnPlacer.escaped(Vector3(half - 0.3, 0, 0), cfg)).is_false()
	assert_bool(SpawnPlacer.escaped(Vector3(half + float(data["wall"]["thickness"]) + 0.5, 0, 0), cfg)).is_true()
	# bug du 2026-12-04 : un ennemi enfoncé dans le muret (centre 0,5 m dans la collision) est ramené lui aussi ;
	# un ennemi plaqué contre la face (centre à un rayon, 0,45 m, devant) ne l'est pas
	assert_bool(SpawnPlacer.escaped(Vector3(half + 0.5, 0, 0), cfg)).is_true()
	assert_bool(SpawnPlacer.escaped(Vector3(0, 0, -(half - 0.45)), cfg)).is_false()
	# muret assez épais pour qu'une mêlée repoussée fort ne le traverse pas (1 m était traversé dès 70 m/s)
	assert_float(float(data["wall"]["thickness"])).is_greater_equal(3.0)
	assert_float(float(cfg["boss_arena_edge"])).is_equal(half)
	# cohérence avec le muret (relecture du 2026-12-03) : apparitions au moins 1,5 m devant la face du muret ; le filet
	# « échappé » commence au plus tard au dos du muret
	assert_float(half - inner).is_greater_equal(1.5)
	assert_float(inner + float(cfg["escape_margin"])).is_less_equal(half + float(data["wall"]["thickness"]))
	assert_bool(bool(cfg.get("respawn_probe", false))).is_true()


func test_plinths_from_skips_entries_without_position() -> void:
	var out := FonderieTerrain.plinths_from({"plinths": [{"radius": 2.0}, {"pos": [1, 2]}]})
	assert_int(out.size()).is_equal(1)
	assert_vector(out[0]["pos"]).is_equal(Vector2(1, 2))
	assert_float(float(out[0]["height"])).is_equal(0.6)
