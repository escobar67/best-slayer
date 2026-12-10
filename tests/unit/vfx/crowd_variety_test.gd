extends GdUnitTestSuite
## Couvre : fil « Casser la monotonie » (2026-12-08) — variété de la foule et penché du héros
## (src/vfx/crowd_variety.gd, enemy_animator.gd, hero_lean.gd ; feedback.json > crowd_variety). Présentation seule.

const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")
const HeroLean := preload("res://src/gameplay/player/hero_lean.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase
const FAUCHEUR := "res://src/gameplay/enemies/enemy.tscn"


func _cfg() -> Dictionary:
	return {"enabled": true, "loops": {"phase_offset": true, "rate_jitter": 0.1},
		"death": {"yaw_jitter_deg": 20.0, "slide_m": 0.3, "slide_heavy_m": 0.8, "slide_s": 0.2,
			"tip_min_deg": 3.0, "tip_max_deg": 14.0, "heavy_tip_mult": 1.5},
		"hero_lean": {"accel_k": 0.005, "run_pitch_deg": 5.0, "run_speed": 6.0, "max_pitch_deg": 11.0,
			"max_roll_deg": 9.0}}


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(7)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func test_unit_is_stable_and_in_range() -> void:
	for id in [1, 7, 123456789, 99999999999]:
		var v := CrowdVariety.unit(id, 3)
		assert_float(v).is_greater_equal(0.0).is_less(1.0)
		assert_float(CrowdVariety.unit(id, 3)).is_equal(v)


func test_disabled_config_is_empty_so_nothing_varies() -> void:
	assert_dict(CrowdVariety.config({"crowd_variety": {"enabled": false}})).is_empty()
	assert_float(CrowdVariety.rate_mult({}, 42, "move")).is_equal(1.0)
	assert_float(CrowdVariety.loop_start({}, 42, "move", 1.0)).is_equal(0.0)


func test_telegraphed_clips_never_change_speed() -> void:
	for id in range(1, 60):
		assert_float(CrowdVariety.rate_mult(_cfg(), id, "attack_windup")).is_equal(1.0)
		assert_float(CrowdVariety.rate_mult(_cfg(), id, "attack")).is_equal(1.0)


func test_loop_speed_stays_within_jitter_and_differs_between_enemies() -> void:
	var seen := {}
	for id in range(1000, 1020):
		var r := CrowdVariety.rate_mult(_cfg(), id, "move")
		assert_float(r).is_between(0.9, 1.1)
		seen[snappedf(r, 0.001)] = true
	assert_int(seen.size()).override_failure_message("chaque ennemi doit avoir son allure").is_greater(10)


func test_loop_phase_is_spread_across_the_clip() -> void:
	var lo := INF
	var hi := -INF
	for id in range(500, 540):
		var t := CrowdVariety.loop_start(_cfg(), id, "move", 0.8)
		assert_float(t).is_between(0.0, 0.8)
		lo = minf(lo, t)
		hi = maxf(hi, t)
	assert_float(hi - lo).override_failure_message("phases groupées : la vague marcherait au pas").is_greater(0.5)


func test_death_faces_the_killer_and_slides_away_from_it() -> void:
	var cfg := _cfg()
	(cfg["death"] as Dictionary)["yaw_jitter_deg"] = 0.0
	# ennemi en (0,0,0) qui regarde −Z ; tueur à l'est (+X) : il doit se tourner vers +X et glisser vers −X
	var plan := CrowdVariety.death_plan(cfg, 77, Vector3.ZERO, Vector3(3, 0, 0), Vector3.FORWARD, false)
	var facing := Basis(Vector3.UP, float(plan["yaw"])) * Vector3.FORWARD
	assert_vector(facing).is_equal_approx(Vector3.RIGHT, Vector3.ONE * 0.001)
	assert_vector(plan["push"] as Vector3).is_equal_approx(Vector3.LEFT, Vector3.ONE * 0.001)
	assert_float(float(plan["slide_m"])).is_between(0.2, 0.36)


func test_heavy_kill_slides_further_and_tips_more() -> void:
	var light := CrowdVariety.death_plan(_cfg(), 9, Vector3.ZERO, Vector3(0, 0, 2), Vector3.FORWARD, false)
	var heavy := CrowdVariety.death_plan(_cfg(), 9, Vector3.ZERO, Vector3(0, 0, 2), Vector3.FORWARD, true)
	assert_float(float(heavy["slide_m"])).is_greater(float(light["slide_m"]) * 2.0)
	assert_float(float(heavy["tip"])).is_greater(float(light["tip"]))


func test_deaths_do_not_all_look_alike() -> void:
	var tips := {}
	for id in range(200, 220):
		tips[snappedf(float(CrowdVariety.death_plan(_cfg(), id, Vector3.ZERO, Vector3(0, 0, 2), Vector3.FORWARD,
			false)["tip"]), 0.001)] = true
	assert_int(tips.size()).is_greater(10)


func test_hero_leans_forward_when_running_and_into_turns() -> void:
	var lean: Dictionary = _cfg()["hero_lean"]
	assert_vector(CrowdVariety.lean_target(lean, Vector3.ZERO, 0.0)).is_equal(Vector2.ZERO)
	var run := CrowdVariety.lean_target(lean, Vector3.ZERO, 6.0)
	assert_float(run.x).is_equal_approx(deg_to_rad(5.0), 0.001)
	var brake := CrowdVariety.lean_target(lean, Vector3(0, 0, 40), 6.0)   # décélération : accélération vers l'arrière
	assert_float(brake.x).is_less(0.0)
	var turn_right := CrowdVariety.lean_target(lean, Vector3(30, 0, 0), 6.0)
	assert_float(turn_right.y).is_greater(0.0)
	var huge := CrowdVariety.lean_target(lean, Vector3(-9999, 0, -9999), 6.0)
	assert_float(huge.x).is_equal_approx(deg_to_rad(11.0), 0.001)
	assert_float(huge.y).is_equal_approx(-deg_to_rad(9.0), 0.001)


func test_lean_basis_tips_the_top_toward_the_lean() -> void:
	var up_fwd := HeroLean.lean_basis(Vector2(0.2, 0.0)) * Vector3.UP
	assert_float(up_fwd.z).override_failure_message("penché avant : la tête va vers −Z").is_less(0.0)
	var up_right := HeroLean.lean_basis(Vector2(0.0, 0.2)) * Vector3.UP
	assert_float(up_right.x).override_failure_message("penché droite : la tête va vers +X").is_greater(0.0)


func test_shipped_data_enables_the_variety() -> void:
	GameData.load_all()
	var cfg := CrowdVariety.config(GameData.get_domain("feedback"))
	assert_dict(cfg).is_not_empty()
	assert_float(float((cfg["loops"] as Dictionary)["rate_jitter"])).is_between(0.03, 0.15)


## Régression du constat en jeu : une vague qui se met en marche au même instant marchait au pas (le clip `move`
## repartait de 0 pour tous). Vu en échec avant la correction (écart de phase nul).
## Graines 1000 à 1005 : écart attendu ≈ 0,6 s sur un clip de 0,67 s.
func test_enemies_starting_to_walk_together_are_out_of_step() -> void:
	GameData.load_all()
	var world: Node3D = auto_free(Node3D.new())
	add_child(world)
	var players: Array[AnimationPlayer] = []
	for i in 6:
		var e := (load(FAUCHEUR) as PackedScene).instantiate() as Node3D
		world.add_child(e)
		e.set_physics_process(false)
		# Graine de variété fixe : l'identifiant d'instance change d'une exécution à l'autre (CI : un tirage à 0,132 s
		# selon l'ordre des suites précédentes) ; le test reste déterministe et passe par le vrai animateur.
		e.get_node("Body/Model").set("_vid", 1000 + i)
		e.set("ai_phase", P.MOVE)
		e.set("velocity", Vector3(0, 0, -float(e.get("move_speed"))))
		players.append(e.get_node("Body/Model").get("player") as AnimationPlayer)
	await get_tree().process_frame
	await get_tree().process_frame
	var lo := INF
	var hi := -INF
	for p in players:
		assert_str(p.current_animation).is_equal("move")
		lo = minf(lo, p.current_animation_position)
		hi = maxf(hi, p.current_animation_position)
	assert_float(hi - lo).override_failure_message("la vague marche au pas (écart %.3f s)" % (hi - lo)).is_greater(0.15)
