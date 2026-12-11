extends GdUnitTestSuite
## Couvre : audit AAA du 2026-12-09, constat 10 « clones synchronisés » (2026-12-11) — variantes d'aspect, réaction
## au coup dans son sens, manière de frapper et façon de mourir propres à chaque ennemi (src/vfx/enemy_variety.gd,
## enemy_animator.gd, enemy_shapes.gd ; feedback.json > crowd_variety). Présentation seule.

const EnemyVariety := preload("res://src/vfx/enemy_variety.gd")
const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const P := preload("res://src/gameplay/enemies/enemy_phases.gd").Phase
const FAUCHEUR := "res://src/gameplay/enemies/enemy.tscn"
const TYPES: Array[String] = ["faucheur", "tireur", "tank", "petard", "fissureur"]


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(7)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _cfg() -> Dictionary:
	return CrowdVariety.config(GameData.get_domain("feedback"))


func test_each_type_has_several_looks_and_a_crowd_mixes_them() -> void:
	var cfg := _cfg()
	for type in TYPES:
		var names := {}
		for id in range(2000, 2030):
			names[EnemyVariety.look(cfg, id, type)["name"]] = true
		assert_int(names.size()).override_failure_message("%s : une foule de 30 doit mélanger les variantes" % type) \
			.is_greater_equal(2)


func test_looks_stay_desaturated_and_close_to_the_model() -> void:
	# Bible §4 : les grandes surfaces restent désaturées ; les couleurs de rôle ne passent jamais par la teinte
	var looks: Dictionary = (_cfg().get("looks", {}) as Dictionary).get("types", {})
	for type: String in looks:
		for v: Dictionary in looks[type]:
			var c := Color(str(v["tint"]))
			assert_float(c.s).override_failure_message("%s/%s trop saturé" % [type, v["id"]]).is_less_equal(0.3)
			assert_float(c.v).override_failure_message("%s/%s trop sombre" % [type, v["id"]]).is_greater_equal(0.55)
	for id in range(1, 80):
		var s: Vector3 = EnemyVariety.look(_cfg(), id, "tank")["scale"]
		assert_float(s.y).is_between(0.85, 1.15)   # la silhouette du type reste reconnaissable


func test_no_looks_config_means_neutral_model() -> void:
	var v := EnemyVariety.look({}, 42, "tank")
	assert_str(str(v["name"])).is_empty()
	assert_object(v["tint"]).is_equal(Color.WHITE)
	assert_vector(v["scale"] as Vector3).is_equal(Vector3.ONE)


func test_flinch_follows_the_hit_direction() -> void:
	var cfg := _cfg()
	# coup venu de devant : poussé vers l'arrière (+Z local) -> buste en arrière (x > 0), pas de roulis
	var front := EnemyVariety.flinch_kick(cfg, Vector3(0, 0, 1), false, false)
	assert_float((front["spin"] as Vector2).x).is_greater(0.0)
	assert_float(absf((front["spin"] as Vector2).y)).is_less(0.001)
	# coup venu de la gauche : poussé vers la droite (+X) -> le haut part à droite (z < 0)
	var side := EnemyVariety.flinch_kick(cfg, Vector3(1, 0, 0), false, false)
	assert_float((side["spin"] as Vector2).y).is_less(0.0)
	assert_float(absf((side["spin"] as Vector2).x)).is_less(0.001)


func test_heavy_hit_staggers_more_and_steps_back() -> void:
	var cfg := _cfg()
	var light := EnemyVariety.flinch_kick(cfg, Vector3(0, 0, 1), false, false)
	var heavy := EnemyVariety.flinch_kick(cfg, Vector3(0, 0, 1), true, false)
	assert_float((heavy["spin"] as Vector2).length()).is_greater((light["spin"] as Vector2).length() * 1.5)
	assert_bool(bool(heavy["soft"])).is_true()
	assert_float((heavy["step"] as Vector3).z).is_greater(0.1)
	assert_vector(light["step"] as Vector3).is_equal(Vector3.ZERO)


func test_flinch_is_damped_during_the_telegraph() -> void:
	var cfg := _cfg()
	var free := EnemyVariety.flinch_kick(cfg, Vector3(0, 0, 1), true, false)
	var tele := EnemyVariety.flinch_kick(cfg, Vector3(0, 0, 1), true, true)
	assert_float((tele["spin"] as Vector2).length()).is_less((free["spin"] as Vector2).length() * 0.3)
	assert_vector(tele["step"] as Vector3).is_equal(Vector3.ZERO)   # le corps ne quitte pas son télégraphe


func test_flinch_spring_returns_to_rest_and_stays_bounded() -> void:
	var cfg := _cfg()
	for soft in [false, true]:
		var x := Vector2.ZERO
		var v := (EnemyVariety.flinch_kick(cfg, Vector3(0.3, 0, 1), soft, false)["spin"]) as Vector2
		var peak := 0.0
		for i in 120:   # 2 s à 60 i/s
			var r := EnemyVariety.flinch_step(cfg, x, v, 1.0 / 60.0, soft)
			x = r[0]
			v = r[1]
			peak = maxf(peak, x.length())
		assert_float(peak).is_greater(deg_to_rad(4.0))
		assert_float(peak).is_less_equal(deg_to_rad(float((cfg["flinch"] as Dictionary)["max_deg"])) * 1.42)
		assert_float(x.length()).override_failure_message("le corps doit revenir au repos").is_less(deg_to_rad(1.0))


func test_strike_styles_differ_and_never_touch_timing() -> void:
	var cfg := _cfg()
	var sides := {}
	for id in range(300, 340):
		var st := EnemyVariety.strike_style(cfg, id)
		sides[st["side"]] = true
		assert_float(float(st["depth"])).is_between(0.7, 1.35)
		# enroulé à la fin de la préparation, déroulé de l'autre côté au coup, revenu au repos à la fin
		var wind := EnemyVariety.strike_yaw(st, cfg, P.WINDUP, 1.0, P.WINDUP, P.ACTIVE, P.RECOVER)
		var hit := EnemyVariety.strike_yaw(st, cfg, P.ACTIVE, 0.0, P.WINDUP, P.ACTIVE, P.RECOVER)
		assert_float(wind * hit).is_less(0.0)
		assert_float(EnemyVariety.strike_yaw(st, cfg, P.RECOVER, 1.0, P.WINDUP, P.ACTIVE, P.RECOVER)).is_equal(0.0)
		assert_float(EnemyVariety.strike_yaw(st, cfg, P.MOVE, 0.5, P.WINDUP, P.ACTIVE, P.RECOVER)).is_equal(0.0)
	assert_int(sides.size()).override_failure_message("droitiers et gauchers attendus").is_equal(2)


func test_death_styles_vary_and_heavy_hits_throw_bodies() -> void:
	var cfg := _cfg()
	var normal := {}
	var heavy := {}
	for id in range(700, 760):
		normal[EnemyVariety.death_style(cfg, id, false)] = true
		heavy[EnemyVariety.death_style(cfg, id, true)] = true
	assert_int(normal.size()).override_failure_message("au moins 3 morts différentes").is_greater_equal(3)
	assert_bool(heavy.has("projete")).is_true()
	assert_bool(normal.has("projete")).override_failure_message("projeté réservé aux coups lourds").is_false()
	assert_str(EnemyVariety.death_style({}, 5, true)).is_equal("chute")


func test_enemy_with_model_gets_a_look_and_reacts_to_a_hit() -> void:
	var e: Node3D = auto_free((load(FAUCHEUR) as PackedScene).instantiate())
	add_child(e)
	await await_idle_frame()
	var holder := e.find_child("Model", true, false) as Node3D
	if holder == null or not holder.has_method("setup"):
		return   # modèle statique (repli) : pas d'animateur
	assert_bool(e.has_meta(&"look")).is_true()
	e.set_physics_process(false)
	e.set("ai_phase", P.MOVE)
	e.set("last_hit_origin", e.global_position + Vector3(0, 0, -3))
	e.set("last_hit_heavy", true)
	e.set("health", float(e.get("health")) - 1.0)
	var moved := 0.0
	for i in 12:
		await get_tree().process_frame
		moved = maxf(moved, absf(holder.rotation.x) + absf(holder.rotation.z))
	assert_float(moved).override_failure_message("le corps doit réagir au coup").is_greater(deg_to_rad(3.0))
