# Audit AAA 2026-12-09, constat 12 : l'orbe des Tireurs est une sphère d'énergie (shader fx_enemy_orb), vert acide des
# tirs, dorée une fois renvoyée, et s'efface tout près de la caméra (feedback.json > enemy_orb).
extends GdUnitTestSuite

const Projectile := preload("res://src/gameplay/enemies/projectile.gd")
const ORB_SHADER := preload("res://assets/shaders/fx_enemy_orb.gdshader")


func _orb() -> Node3D:
	var p: Node3D = Projectile.new()
	add_child(p)
	p.set_physics_process(false)
	return auto_free(p)


func _material(p: Node3D) -> ShaderMaterial:
	for c in p.get_children():
		if c is MeshInstance3D:
			return (c as MeshInstance3D).material_override as ShaderMaterial
	return null


func test_orb_uses_energy_shader_in_acid_green() -> void:
	# Act
	var mat := _material(_orb())
	# Assert
	assert_object(mat).is_not_null()
	assert_object(mat.shader).is_same(ORB_SHADER)
	var body: Color = mat.get_shader_parameter(&"body_color")
	assert_float(body.g).is_greater(body.r)
	assert_float(body.g).is_greater(body.b)


func test_reflected_orb_turns_reflected_color() -> void:
	# Arrange
	var p := _orb()
	var cfg: Dictionary = (JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/feedback.json")) as Dictionary)["enemy_orb"]
	# Act
	p.call("reflect", Vector3.BACK)
	# Assert
	var body: Color = _material(p).get_shader_parameter(&"body_color")
	assert_bool(body.is_equal_approx(Color(str(cfg["reflected_color"])))).is_true()


func test_near_camera_fade_comes_from_data() -> void:
	var nf: Vector2 = _material(_orb()).get_shader_parameter(&"near_fade")
	assert_float(nf.x).is_greater(0.0)
	assert_float(nf.y).is_greater(nf.x)
