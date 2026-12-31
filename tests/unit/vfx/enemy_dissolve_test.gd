extends GdUnitTestSuite
## Couvre : dissolution de la dépouille d'un ennemi (2026-12-02 ; GDD Feedback & juice « Mort d'un ennemi :
## dissolution » ; feedback.json > enemy_dissolve). Logique pure (calendrier, seuil, teinte) et branchement sur la
## dépouille de enemy_animator.gd.

const Rng := preload("res://src/core/rng.gd")
const EnemyDissolve := preload("res://src/vfx/enemy_dissolve.gd")
const GameData := preload("res://src/core/game_data.gd")
const FAUCHEUR := "res://src/gameplay/enemies/enemy.tscn"


func before_test() -> void:
	Rng.authority_override = 1
	Rng.begin_match(7)


func after_test() -> void:
	Rng.authority_override = -1
	Rng.end_match()


func _cfg() -> Dictionary:
	return EnemyDissolve.config(GameData.get_domain("feedback"))


func test_config_reads_the_data_block_and_fills_missing_keys() -> void:
	var cfg := EnemyDissolve.config({"enemy_dissolve": {"duration_s": 2.0, "_doc": "note"}})
	assert_float(float(cfg["duration_s"])).is_equal(2.0)
	assert_float(float(cfg["edge_width"])).is_equal(float(EnemyDissolve.DEFAULTS["edge_width"]))
	assert_bool(cfg.has("_doc")).is_false()
	assert_bool(EnemyDissolve.config({}).is_empty()).is_false()


func test_project_data_has_the_dissolve_block() -> void:
	var block: Variant = GameData.get_domain("feedback").get("enemy_dissolve")
	assert_bool(block is Dictionary).is_true()
	assert_bool(bool((block as Dictionary).get("enabled", false))).is_true()


func test_timeline_starts_during_the_fall_and_ends_after_the_duration() -> void:
	var plan := EnemyDissolve.timeline({"start_frac": 0.55, "duration_s": 1.1}, 1.0)
	assert_float(float(plan["start"])).is_equal_approx(0.55, 0.0001)
	assert_float(float(plan["end"])).is_equal_approx(1.65, 0.0001)
	# Bornes : fraction ramenée dans [0, 1], durée jamais nulle
	var odd := EnemyDissolve.timeline({"start_frac": 3.0, "duration_s": 0.0}, 0.8)
	assert_float(float(odd["start"])).is_equal_approx(0.8, 0.0001)
	assert_float(float(odd["duration"])).is_greater(0.0)


func test_corpse_is_gone_sooner_than_with_the_old_sink_for_every_enemy() -> void:
	# Ancien calendrier (enemy_animator.gd avant le 2026-12-02) : clip + 0,35 s au sol + 0,45 s d'enfoncement
	var cfg := _cfg()
	for death_len: float in [0.93, 1.03, 1.13, 1.33]:   # Pétard, Faucheur, Tireur, Tank
		var plan := EnemyDissolve.timeline(cfg, death_len)
		assert_float(float(plan["end"])).is_less_equal(death_len + 0.35 + 0.45)
		assert_float(float(plan["start"])).is_less(death_len)   # la dissolution se voit pendant la chute


func test_nothing_burns_at_zero_and_everything_is_gone_at_one() -> void:
	var cfg := _cfg()
	for v: float in [0.0, 0.5, 1.0]:
		var c := EnemyDissolve.threshold(0.0, float(cfg["edge_width"]), float(cfg["char_width"]))
		# à 0 : seuil sous le liseré et la bande calcinée, donc aucun point n'est en train de brûler
		assert_float(v - c).is_greater_equal(float(cfg["edge_width"]) + float(cfg["char_width"]))
		assert_bool(EnemyDissolve.is_visible(v, 0.0, cfg)).is_true()
	assert_bool(EnemyDissolve.is_visible(0.999, 1.0, cfg)).is_false()


func test_top_of_the_body_dissolves_first() -> void:
	var cfg := _cfg()
	var bias := float(cfg["height_bias"])
	var head := EnemyDissolve.point_value(0.5, 1.0, bias)
	var feet := EnemyDissolve.point_value(0.5, 0.0, bias)
	assert_float(head).is_less(feet)
	# à mi-parcours, au même bruit, la tête a déjà disparu quand les pieds sont encore là
	var mid := 0.0
	while EnemyDissolve.is_visible(head, mid, cfg) and mid < 1.0:
		mid += 0.01
	assert_bool(EnemyDissolve.is_visible(feet, mid, cfg)).is_true()


func test_edge_is_pale_and_tinted_by_the_body_color() -> void:
	var cfg := {"edge_color": "#FFE9C4", "body_mix": 0.3}
	var red := EnemyDissolve.edge_tint(Color(0.40, 0.13, 0.10), cfg)
	var green := EnemyDissolve.edge_tint(Color(0.22, 0.38, 0.15), cfg)
	assert_float(red.r - red.g).is_greater(green.r - green.g)
	assert_float(red.get_luminance()).is_greater(0.6)   # liseré clair, jamais une couleur de danger saturée
	assert_float(red.a).is_equal(1.0)


func test_apply_replaces_every_surface_and_keeps_the_painted_texture() -> void:
	var mi: MeshInstance3D = auto_free(MeshInstance3D.new())
	mi.mesh = BoxMesh.new()
	var src := StandardMaterial3D.new()
	src.albedo_texture = PlaceholderTexture2D.new()
	src.albedo_color = Color(0.8, 0.7, 0.6)
	mi.set_surface_override_material(0, src)
	var mats := EnemyDissolve.apply(mi, _cfg(), Color.WHITE, 1.0)
	assert_int(mats.size()).is_equal(1)
	var mat := mi.get_surface_override_material(0) as ShaderMaterial
	assert_object(mat).is_not_null()
	assert_object(mat.shader).is_same(EnemyDissolve.SHADER)
	assert_object(mat.get_shader_parameter("albedo_tex")).is_same(src.albedo_texture)
	assert_float(float(mat.get_shader_parameter("progress"))).is_equal(0.0)
	EnemyDissolve.set_progress(mats, 0.4)
	assert_float(float(mat.get_shader_parameter("progress"))).is_equal_approx(0.4, 0.0001)
	EnemyDissolve.set_progress(mats, 3.0)
	assert_float(float(mat.get_shader_parameter("progress"))).is_equal(1.0)


func test_body_axis_points_from_the_feet_to_the_head_and_follows_a_fall() -> void:
	var holder: Node3D = auto_free(Node3D.new())
	add_child(holder)
	var model := (load("res://assets/models/enemies/enm_faucheur_rig.glb") as PackedScene).instantiate() as Node3D
	holder.add_child(model)
	var skeleton := model.find_children("*", "Skeleton3D", true, false)[0] as Skeleton3D
	var axis := EnemyDissolve.body_axis(skeleton, holder.global_position)
	assert_float(axis.normalized().dot(Vector3.UP)).override_failure_message("debout : tête en haut").is_greater(0.8)
	assert_float(axis.length()).is_between(1.0, 2.5)
	holder.rotation_degrees.x = 90.0   # corps couché
	var lying := EnemyDissolve.body_axis(skeleton, holder.global_position)
	assert_float(absf(lying.normalized().dot(Vector3.UP))).override_failure_message("couché : axe horizontal").is_less(0.3)
	assert_float(lying.length()).is_equal_approx(axis.length(), 0.01)
	assert_object(EnemyDissolve.body_axis(null, Vector3.ZERO)).is_equal(Vector3.ZERO)


func test_set_axis_orients_the_gradient_and_ignores_a_null_axis() -> void:
	var mats: Array = [EnemyDissolve.make_material(null, _cfg(), Color.WHITE, 0.0)]
	EnemyDissolve.set_axis(mats, Vector3(0.0, 0.0, 1.6))
	var m := mats[0] as ShaderMaterial
	assert_object(m.get_shader_parameter("up_dir")).is_equal(Vector3(0.0, 0.0, 1.0))
	assert_float(float(m.get_shader_parameter("height_m"))).is_equal_approx(1.6, 0.0001)
	EnemyDissolve.set_axis(mats, Vector3.ZERO)
	assert_float(float(m.get_shader_parameter("height_m"))).is_equal_approx(1.6, 0.0001)


func test_dying_enemy_corpse_dissolves_then_is_freed() -> void:
	var world: Node3D = auto_free(Node3D.new())
	add_child(world)
	var e := (load(FAUCHEUR) as PackedScene).instantiate() as Node3D
	world.add_child(e)
	await get_tree().physics_frame
	var player := e.get_node("Body/Model").get("player") as AnimationPlayer
	var plan := EnemyDissolve.timeline(_cfg(), player.get_animation("death").length)
	e.call("_die", true)
	await get_tree().create_timer(float(plan["start"]) + 0.2).timeout
	var corpse := world.get_node_or_null("Depouilles/Depouille")
	assert_object(corpse).override_failure_message("la dépouille doit exister pendant la dissolution").is_not_null()
	var dissolving := 0
	for mi: MeshInstance3D in corpse.find_children("*", "MeshInstance3D", true, false):
		for i in mi.mesh.get_surface_count():
			var m := mi.get_surface_override_material(i) as ShaderMaterial
			if m != null and m.shader == EnemyDissolve.SHADER:
				dissolving += 1
				assert_float(float(m.get_shader_parameter("progress"))).is_greater(0.0)
	assert_int(dissolving).override_failure_message("aucune surface en dissolution").is_greater(0)
	await get_tree().create_timer(float(plan["duration"]) + 0.3).timeout
	assert_object(world.get_node_or_null("Depouilles/Depouille")).override_failure_message("dépouille non libérée").is_null()


## Un corps peint au sommet (Soigneur, ailes du Volant) garde ses couleurs quand il se dissout : sans cela il blanchissait
## d'un coup, une image après être tombé.
func test_vertex_painted_bodies_keep_their_colours() -> void:
	var src := StandardMaterial3D.new()
	src.vertex_color_use_as_albedo = true
	src.vertex_color_is_srgb = true
	var m := EnemyDissolve.make_material(src, EnemyDissolve.config({}), Color.WHITE, 1.0)
	assert_bool(m.get_shader_parameter("use_vertex_color")).is_true()
	assert_bool(m.get_shader_parameter("vertex_color_srgb")).is_true()
	assert_bool(EnemyDissolve.make_material(StandardMaterial3D.new(), EnemyDissolve.config({}), Color.WHITE, 1.0)
		.get_shader_parameter("use_vertex_color")).is_false()
