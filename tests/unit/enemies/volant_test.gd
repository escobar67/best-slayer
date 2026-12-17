extends GdUnitTestSuite
## Couvre : Volant (2026-12-17, GDD IA ennemie § Les types et § Volant) — étapes du cycle déduites de la phase
## (orbite → préparation → piqué → au sol → remontée), altitude voulue par étape, vitesse verticale bornée, seule
## l'étape du piqué blesse, point et vitesse d'orbite (sens, rayon, laisse de l'arène), fin et durée du piqué,
## déclenchement, déterminisme, données de `enemies.json > types > volant`, vagues, couleur et sons.

const Volant := preload("res://src/gameplay/enemies/volant.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const GameRng := preload("res://src/core/game_rng.gd")

const ORBIT := {"radius": 6.0, "lead_rad": 0.5, "arrive": 0.3, "leash_radius": 20.0, "center": Vector3.ZERO}


func _json(path: String) -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string(path))


func test_stage_follows_the_common_phases() -> void:
	assert_int(Volant.stage_of(P.SPAWN, 0.0, 1.3)).is_equal(Volant.Stage.ORBIT)
	assert_int(Volant.stage_of(P.MOVE, 5.0, 1.3)).is_equal(Volant.Stage.ORBIT)
	assert_int(Volant.stage_of(P.WINDUP, 0.2, 1.3)).is_equal(Volant.Stage.PREP)
	assert_int(Volant.stage_of(P.ACTIVE, 0.1, 1.3)).is_equal(Volant.Stage.DIVE)
	assert_int(Volant.stage_of(P.RECOVER, 0.0, 1.3)).is_equal(Volant.Stage.GROUND)
	assert_int(Volant.stage_of(P.RECOVER, 1.29, 1.3)).is_equal(Volant.Stage.GROUND)
	assert_int(Volant.stage_of(P.RECOVER, 1.3, 1.3)).is_equal(Volant.Stage.CLIMB)
	assert_int(Volant.stage_of(P.STUNNED, 0.0, 1.3)).is_equal(Volant.Stage.GROUND)   # étourdi : il tombe


func test_only_the_dive_hurts() -> void:
	for s: int in [Volant.Stage.ORBIT, Volant.Stage.PREP, Volant.Stage.GROUND, Volant.Stage.CLIMB]:
		assert_bool(Volant.is_damaging(s)).is_false()
	assert_bool(Volant.is_damaging(Volant.Stage.DIVE)).is_true()


func test_target_altitude_per_stage() -> void:
	assert_float(Volant.target_altitude(Volant.Stage.ORBIT, 1.4, 0.5)).is_equal_approx(1.4, 0.0001)
	assert_float(Volant.target_altitude(Volant.Stage.CLIMB, 1.4, 0.5)).is_equal_approx(1.4, 0.0001)
	assert_float(Volant.target_altitude(Volant.Stage.PREP, 1.4, 0.5)).is_equal_approx(1.9, 0.0001)
	assert_float(Volant.target_altitude(Volant.Stage.GROUND, 1.4, 0.5)).is_equal(0.0)


func test_vertical_speed_is_proportional_and_bounded() -> void:
	assert_float(Volant.vertical_speed(1.0, 1.4, 4.0, 5.0, 9.0)).is_equal_approx(1.6, 0.0001)
	assert_float(Volant.vertical_speed(0.0, 10.0, 4.0, 5.0, 9.0)).is_equal_approx(5.0, 0.0001)
	assert_float(Volant.vertical_speed(10.0, 0.0, 4.0, 5.0, 9.0)).is_equal_approx(-9.0, 0.0001)
	assert_float(Volant.vertical_speed(1.4, 1.4, 4.0, 5.0, 9.0)).is_equal(0.0)


func test_orbit_point_lies_on_the_circle_ahead_in_its_direction() -> void:
	var hero := Vector3(2.0, 0.0, 1.0)
	var at := hero + Vector3(6.0, 1.4, 0.0)   # angle 0 autour du héros
	var ccw := Volant.orbit_point(at, hero, 1.0, ORBIT)
	var cw := Volant.orbit_point(at, hero, -1.0, ORBIT)
	assert_float(Vector2(ccw.x - hero.x, ccw.z - hero.z).length()).is_equal_approx(6.0, 0.001)
	assert_float(ccw.z).is_greater(hero.z)   # +lead : vers +z
	assert_float(cw.z).is_less(hero.z)
	assert_float(ccw.y).is_equal(0.0)


func test_orbit_point_stays_on_the_arena_leash() -> void:
	var hero := Vector3(18.0, 0.0, 0.0)
	var p := Volant.orbit_point(Vector3(24.0, 0.0, 0.0), hero, 1.0, ORBIT)
	assert_float(Vector2(p.x, p.z).length()).is_less_equal(20.0 + 0.001)


func test_orbit_velocity_heads_to_the_point_at_speed_and_stops_on_it() -> void:
	var hero := Vector3.ZERO
	var v := Volant.orbit_velocity(Vector3(10.0, 1.4, 0.0), hero, 1.0, 5.0, ORBIT)
	assert_float(v.length()).is_equal_approx(5.0, 0.001)
	assert_float(v.y).is_equal(0.0)
	var cfg := ORBIT.duplicate()
	cfg["lead_rad"] = 0.0
	assert_vector(Volant.orbit_velocity(Vector3(6.0, 1.4, 0.0), hero, 1.0, 5.0, cfg)).is_equal(Vector3.ZERO)


func test_dive_end_is_the_aim_capped_at_max_distance() -> void:
	var from := Vector3(0.0, 1.9, 0.0)
	assert_vector(Volant.dive_end(from, Vector3(4.0, 0.0, 0.0), 10.0)).is_equal(Vector3(4.0, 0.0, 0.0))
	var far := Volant.dive_end(from, Vector3(0.0, 0.0, -20.0), 10.0)
	assert_float(far.z).is_equal_approx(-10.0, 0.001)
	assert_float(far.y).is_equal(0.0)


func test_dive_duration_from_speed_with_a_floor() -> void:
	assert_float(Volant.dive_duration(Vector3.ZERO, Vector3(0, 0, 17), 17.0, 0.2)).is_equal_approx(1.0, 0.0001)
	assert_float(Volant.dive_duration(Vector3.ZERO, Vector3(0, 0, 0.5), 17.0, 0.2)).is_equal_approx(0.2, 0.0001)


func test_dive_starts_only_ready_and_in_range() -> void:
	assert_bool(Volant.can_dive(0.0, 6.0, 3.0, 10.0)).is_true()
	assert_bool(Volant.can_dive(0.1, 6.0, 3.0, 10.0)).is_false()
	assert_bool(Volant.can_dive(0.0, 2.0, 3.0, 10.0)).is_false()
	assert_bool(Volant.can_dive(0.0, 11.0, 3.0, 10.0)).is_false()


func test_pure_rules_are_deterministic() -> void:
	var a := Volant.orbit_point(Vector3(3.3, 1.4, -2.1), Vector3(0.7, 0.0, 0.2), -1.0, ORBIT)
	var b := Volant.orbit_point(Vector3(3.3, 1.4, -2.1), Vector3(0.7, 0.0, 0.2), -1.0, ORBIT)
	assert_vector(a).is_equal(b)


func test_data_is_valid() -> void:
	var all := _json("res://assets/data/enemies.json")
	var d: Dictionary = all["types"]["volant"]
	for k: String in ["health", "speed", "damage", "windup", "attack_cooldown", "dive_speed", "dive_max_distance",
			"hit_radius", "ground_time", "climb_time", "fly_height", "orbit_radius", "leash_radius", "cost"]:
		assert_float(float(d[k])).override_failure_message("volant.%s" % k).is_greater(0.0)
	assert_float(float(d["windup"])).is_greater_equal(float(all["min_telegraph"]))
	assert_float(float(d["aim_lock"])).is_less(float(d["windup"]))
	# Corps en vol à hauteur de lame : bas de la forme (racine) sous 2,2 m (haut du secteur de mêlée des héros)
	assert_float(float(d["fly_height"])).is_between(1.0, 2.0)
	# L'orbite est hors de portée de mêlée mais dans la portée de déclenchement du piqué
	assert_float(float(d["orbit_radius"])).is_between(float(d["dive_min_distance"]), float(d["dive_trigger_range"]))
	assert_float(float(d["dive_trigger_range"])).is_less_equal(float(d["dive_max_distance"]))
	assert_float(float(d["grounded_damage_mult"])).is_between(1.0, 2.0)
	assert_float(float(d["health"])).is_less(float(all["types"]["tank"]["health"]))
	for k: String in d:
		if k.begins_with("_doc"):
			assert_int(str(d[k]).length()).override_failure_message(k).is_less_equal(300)


func test_dive_colour_is_melee_red_and_sounds_exist() -> void:
	var fb := _json("res://assets/data/feedback.json")
	assert_str(str(fb["telegraph"]["colors"]["volant"]).to_upper()).is_equal("#E0331F")
	var audio := _json("res://assets/data/audio.json")
	var events: Dictionary = audio["events"]
	assert_str(str(audio["enemy_telegraphs"]["volant"])).is_equal("telegraph_volant")
	for id: String in ["telegraph_volant", "volant_pique", "volant_impact"]:
		assert_bool(events.has(id)).override_failure_message(id).is_true()
		for f: String in events[id]["files"]:
			assert_bool(FileAccess.file_exists("res://assets/audio/sfx/" + f)).override_failure_message(f).is_true()


func test_waves_bring_few_flyers_from_a_middle_wave() -> void:
	var cfg := _json("res://assets/data/arena_waves.json")
	var enemy_cfg := _json("res://assets/data/enemies.json")
	assert_int(int(cfg["type_unlock_wave"]["volant"])).is_between(6, 10)
	var max_seen := 0
	for seed in 200:
		for e: Dictionary in WaveComposer.compose(5, "", 1, cfg, enemy_cfg, GameRng.new(seed), GameRng.new(seed + 7)):
			assert_bool(str(e["type"]) == "volant" and not bool(e["elite"])).is_false()
		var n := 0
		for e: Dictionary in WaveComposer.compose(12, "", 1, cfg, enemy_cfg, GameRng.new(seed), GameRng.new(seed + 7)):
			if str(e["type"]) == "volant" and not bool(e["elite"]):
				n += 1
		max_seen = maxi(max_seen, n)
	assert_int(max_seen).is_between(1, 3)
