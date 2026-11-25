extends GdUnitTestSuite
## Emprise du Fantassin Consumé (2026-11-25) : les fissures turquoise se posent sur le corps de l'ennemi marqué, jamais
## sur sa barre de vie, s'étendent avec les marques et disparaissent quand la lame les arrache ; rien chez un joueur
## qui ne voit pas ces marques.

const RustMarks := preload("res://src/gameplay/player/rust_marks.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")

var _enemy: Node3D
var _body: MeshInstance3D
var _bar: MeshInstance3D


func before_test() -> void:
	_enemy = auto_free(Node3D.new())
	add_child(_enemy)
	_body = MeshInstance3D.new()
	_body.mesh = BoxMesh.new()
	_enemy.add_child(_body)
	_bar = MeshInstance3D.new()
	_bar.name = "HealthBar3D"
	_bar.mesh = QuadMesh.new()
	_enemy.add_child(_bar)


func _marks(shown: bool) -> Label3D:
	return RustMarks.attach(_enemy, RustMarks.node_name_for(1), 1, shown, 4.0)


func test_marks_put_cracks_on_the_body_not_on_the_health_bar() -> void:
	var label := _marks(true)
	label.call("add_mark", 3, 3)
	assert_object(_body.material_overlay).is_not_null()
	assert_object(_bar.material_overlay).is_null()


func test_cracks_leave_when_the_blade_rips_the_marks() -> void:
	var label := _marks(true)
	label.call("add_mark", 3, 3)
	label.call("add_mark", 3, 3)
	assert_int(int(label.call("take_all"))).is_equal(2)
	assert_object(_body.material_overlay).is_null()


func test_other_players_marks_draw_nothing() -> void:
	var label := _marks(false)
	label.call("add_mark", 3, 3)
	assert_object(_body.material_overlay).is_null()


func test_sign_turns_cold_white_when_the_emprise_is_ready_to_burst() -> void:
	var label := _marks(true)
	label.call("add_mark", 3, 3)
	assert_that(label.modulate).is_equal(RustMarks.SIGN_COLOR)
	label.call("add_mark", 3, 3)
	label.call("add_mark", 3, 3)
	assert_that(label.modulate).is_equal(RustMarks.SIGN_FULL)
	var mat := _body.material_overlay as ShaderMaterial
	assert_float(float(mat.get_shader_parameter("full"))).is_equal(1.0)


func test_rip_wisps_are_freed_after_their_flight() -> void:
	var root: Node3D = auto_free(Node3D.new())
	add_child(root)
	var hero: Node3D = auto_free(Node3D.new())
	root.add_child(hero)
	hero.global_position = Vector3(4.0, 0.0, 0.0)
	FantassinFx.emprise_rip(root, Vector3.ZERO, 3, hero)
	var flying := 0
	for c in root.get_children():
		if c is MeshInstance3D:
			flying += 1
	assert_int(flying).is_greater(0)
	await get_tree().create_timer(1.2).timeout
	await get_tree().process_frame
	var left := 0
	for c in root.get_children():
		if c is MeshInstance3D and not c.is_queued_for_deletion():
			left += 1
	assert_int(left).is_equal(0)
