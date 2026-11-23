extends GdUnitTestSuite
## Liseré lumineux des ennemis (visuels du combat, 2026-11-15) : la passe additive n'existe que pendant une
## préparation d'attaque ou un coup reçu, prend la couleur du télégraphe, et ne reste jamais sur un cadavre.

const RimFlash := preload("res://src/vfx/rim_flash.gd")
const Enemy := preload("res://src/gameplay/enemies/enemy.tscn")
const Ranged := preload("res://src/gameplay/enemies/enemy_ranged.tscn")
const Rng := preload("res://src/core/rng.gd")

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
