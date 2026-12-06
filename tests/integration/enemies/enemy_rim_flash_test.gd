extends GdUnitTestSuite
## Liseré lumineux des ennemis (visuels du combat, 2026-11-15) : la passe additive n'existe que pendant une
## préparation d'attaque ou un coup reçu, prend la couleur du télégraphe, et ne reste jamais sur un cadavre.

const RimFlash := preload("res://src/vfx/rim_flash.gd")
const GameData := preload("res://src/core/game_data.gd")
const Enemy := preload("res://src/gameplay/enemies/enemy.tscn")
const Ranged := preload("res://src/gameplay/enemies/enemy_ranged.tscn")
const Rng := preload("res://src/core/rng.gd")
const HitSquash := preload("res://src/vfx/hit_squash.gd")

var _root: Node3D


func before_test() -> void:
	Rng.begin_match(11)   # l'IA des ennemis tire dans son flux à l'apparition
	_root = Node3D.new()
	add_child(_root)


func after_test() -> void:
	_root.queue_free()
	await get_tree().process_frame


func _spawn(scene: PackedScene) -> Node3D:
	var e := scene.instantiate() as Node3D
	_root.add_child(e)
	e.set_physics_process(false)
	return e


func _passes(enemy: Node) -> int:
	var n := 0
	for m: BaseMaterial3D in enemy.get("_model_mats"):
		if m.next_pass != null:
			n += 1
	return n


func test_rim_attaches_only_while_needed() -> void:
	var mat := StandardMaterial3D.new()
	var rim := RimFlash.new(_root, [mat])
	assert_object(mat.next_pass).is_null()
	rim.hold(Color.RED, 0.8)
	assert_object(mat.next_pass).is_same(rim.material())
	assert_float(float(rim.material().get_shader_parameter("strength"))).is_equal_approx(0.8, 0.0001)
	rim.hold(Color.RED, 0.0)
	assert_object(mat.next_pass).is_null()
	assert_bool(rim.is_attached()).is_false()


func test_rim_never_replaces_an_existing_next_pass() -> void:
	var other := StandardMaterial3D.new()
	var mat := StandardMaterial3D.new()
	mat.next_pass = other
	var rim := RimFlash.new(_root, [mat])
	rim.hold(Color.WHITE, 1.0)
	assert_object(mat.next_pass).is_same(other)
	rim.clear()
	assert_object(mat.next_pass).is_same(other)


func test_windup_glow_uses_the_telegraph_color_of_the_type() -> void:
	var tireur := _spawn(Ranged)
	await get_tree().process_frame
	assert_int(_passes(tireur)).is_equal(0)
	tireur.call("set_glow", 4.0)
	assert_int(_passes(tireur)).is_greater(0)
	var rim: RefCounted = tireur.get("_rim")
	var c: Vector3 = rim.call("material").get_shader_parameter("color")
	assert_float(c.y).is_greater(c.x)   # vert acide des tirs, pas le rouge du corps à corps
	tireur.call("set_glow", 0.0)
	assert_int(_passes(tireur)).is_equal(0)


func test_hit_pulses_then_death_clears_the_rim() -> void:
	var faucheur := _spawn(Enemy)
	await get_tree().process_frame
	faucheur.call("_flash")
	assert_int(_passes(faucheur)).is_greater(0)
	faucheur.call("_die", true)
	assert_int(_passes(faucheur)).is_equal(0)


## Code couleur (2026-11-23) : un coup reçu pendant une préparation d'attaque n'en délave pas la couleur ; seule
## l'intensité monte. Sans préparation, la pulsation garde sa propre couleur.
func test_hit_during_windup_keeps_telegraph_color() -> void:
	var mat := StandardMaterial3D.new()
	var rim := RimFlash.new(_root, [mat])
	rim.hold(Color.RED, 0.3)
	rim.pulse(Color(1.0, 0.9, 0.8), 2.0, 0.2)
	var c: Vector3 = rim.material().get_shader_parameter("color")
	assert_object(c).is_equal(Vector3(1.0, 0.0, 0.0))
	assert_float(float(rim.material().get_shader_parameter("strength"))).is_greater(0.3)
	rim.hold(Color.RED, 0.0)
	rim.pulse(Color(1.0, 0.9, 0.8), 2.0, 0.2)
	c = rim.material().get_shader_parameter("color")
	assert_float(c.y).is_equal_approx(0.9, 0.001)
	rim.clear()


## Écrasement du corps (2026-12-03) : seul le corps visuel s'écrase sur un coup de héros, puis revient à son échelle.
func test_hit_squash_is_visual_and_returns_to_rest() -> void:
	var faucheur := _spawn(Enemy)
	await get_tree().process_frame
	var body := faucheur.get("body") as Node3D
	var rest := float(faucheur.get("_visual_scale"))
	faucheur.call("_set_pop", 1.0)   # pop d'apparition terminé
	var p := _hero_packet()
	faucheur.call("play_hit_squash", p)
	faucheur.call("_set_squash", 1.0)
	assert_float(body.scale.y).is_less(rest)
	assert_float(body.scale.x).is_greater(rest)
	faucheur.call("_set_squash", 0.0)
	assert_vector(body.scale).is_equal_approx(Vector3.ONE * rest, Vector3.ONE * 0.0001)
	await get_tree().create_timer(0.3).timeout
	assert_vector(body.scale).is_equal_approx(Vector3.ONE * rest, Vector3.ONE * 0.0001)


func _hero_packet() -> RefCounted:
	var p := preload("res://src/gameplay/combat/damage_packet.gd").make(5.0, Vector3.ZERO, 0.0)
	p.team = "hero"
	p.final_damage = 5
	return p


## Revue 2026-12-03 (a) : un coup pendant un écrasement repart du facteur courant, sans repasser par l'échelle de repos.
func test_hit_squash_retrigger_keeps_current_squash() -> void:
	var faucheur := _spawn(Enemy)
	await get_tree().process_frame
	var body := faucheur.get("body") as Node3D
	faucheur.call("_set_pop", 1.0)
	faucheur.call("play_hit_squash", _hero_packet())
	faucheur.call("_set_squash", 0.5)   # à mi-retour
	var now := float(faucheur.get("_squash_now"))
	var y_before := body.scale.y
	faucheur.call("play_hit_squash", _hero_packet())
	assert_float(float(faucheur.get("_squash_amount"))).is_greater_equal(now)
	for i in 3:
		await get_tree().process_frame
		assert_float(body.scale.y).is_less_equal(y_before + 0.0001)


## Revue 2026-12-03 (b) : un coup pendant le pop d'apparition écrase l'échelle du pop, sans saut à pleine taille.
func test_hit_squash_during_spawn_pop_keeps_pop_scale() -> void:
	var faucheur := _spawn(Enemy)
	await get_tree().process_frame
	var body := faucheur.get("body") as Node3D
	var rest := float(faucheur.get("_visual_scale"))
	faucheur.call("_set_pop", 0.3)
	faucheur.call("play_hit_squash", _hero_packet())
	faucheur.call("_set_squash", 1.0)
	var a := float(faucheur.get("_squash_amount"))
	assert_vector(body.scale).is_equal_approx(HitSquash.body_scale(rest, 0.3, a), Vector3.ONE * 0.0001)
	assert_float(body.scale.x).is_less(rest * 0.5)


## Revue 2026-12-03 (c) : tué en plein écrasement, le corps repart de son échelle sans écrasement.
func test_death_mid_squash_resets_squash() -> void:
	var faucheur := _spawn(Enemy)
	await get_tree().process_frame
	var body := faucheur.get("body") as Node3D
	var rest := float(faucheur.get("_visual_scale"))
	faucheur.call("_set_pop", 1.0)
	faucheur.call("play_hit_squash", _hero_packet())
	faucheur.call("_set_squash", 1.0)
	assert_float(body.scale.y).is_less(rest)
	faucheur.call("_die", false)
	assert_vector(body.scale).is_equal_approx(Vector3.ONE * rest, Vector3.ONE * 0.0001)
	assert_float(float(faucheur.get("_squash_now"))).is_equal(0.0)
	await get_tree().process_frame
	assert_float(body.scale.y).is_greater_equal(rest - 0.0001)   # l'animation de mort gonfle, n'écrase pas

func test_crit_hit_flash_is_stronger() -> void:
	var faucheur := _spawn(Enemy)
	await get_tree().process_frame
	var rim: RefCounted = faucheur.get("_rim")
	faucheur.call("_flash", false)
	var normal := float(rim.call("material").get_shader_parameter("strength"))
	faucheur.call("_flash", true)
	var crit := float(rim.call("material").get_shader_parameter("strength"))
	assert_float(crit).is_greater(normal)
	rim.call("clear")


## Rendu AAA du 2026-12-06 : en préparation, le liseré est plus fin qu'au coup reçu (feedback.json > rim >
## telegraph_sharpness) ; à l'ancienne finesse 3, il couvrait tout le corps des Faucheurs.
func test_telegraph_rim_is_sharper_than_hit_rim() -> void:
	var mat := StandardMaterial3D.new()
	var rim := RimFlash.new(_root, [mat])
	rim.configure({"telegraph_sharpness": 6.0, "hit_sharpness": 3.0})
	rim.hold(Color.RED, 1.0)
	assert_float(float(rim.material().get_shader_parameter("sharpness"))).is_equal_approx(6.0, 0.0001)
	rim.hold(Color.RED, 0.0)
	rim.pulse(Color.WHITE, 1.0, 0.2)
	assert_float(float(rim.material().get_shader_parameter("sharpness"))).is_equal_approx(3.0, 0.0001)
	rim.clear()


func test_spawned_enemy_reads_telegraph_sharpness_from_data() -> void:
	var e := _spawn(Enemy)
	var rim: RefCounted = e.get("_rim")
	if rim == null:
		return   # ennemi en primitives (sans modèle) : pas de liseré
	var want := float((GameData.get_domain("feedback").get("rim", {}) as Dictionary).get("telegraph_sharpness", 3.0))
	assert_float(float(rim.get("hold_sharpness"))).is_equal_approx(want, 0.0001)
	assert_float(want).is_greater(3.0)
