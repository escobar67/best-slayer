extends GdUnitTestSuite
## Story combat-005 / GDD Combat CA-07, F5 : héros touché ⇒ étourdi 15 ticks, invulnérable 36 ticks ; recul F5.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const PlayerScene := preload("res://src/gameplay/player/player.tscn")

var root: Node3D
var p: CharacterBody3D


func before_test() -> void:
	root = Node3D.new()
	add_child(root)
	var floor_body := StaticBody3D.new()
	var cs := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(80, 1, 80)
	cs.shape = box
	floor_body.add_child(cs)
	floor_body.position.y = -0.5
	root.add_child(floor_body)
	p = PlayerScene.instantiate()
	p.set("is_local", false)
	root.add_child(p)
	for i in 3:
		await get_tree().physics_frame


func after_test() -> void:
	Engine.time_scale = 1.0
	if is_instance_valid(root):
		root.queue_free()
	await get_tree().process_frame


func test_hit_staggers_15_and_invulnerable_36_ticks() -> void:
	Feedback.enabled = false   # pas d'arrêt sur image pendant la mesure
	var dealt := Combat.hit(p, 10.0, p.global_position + Vector3(0, 0, 2), 6.0, {"team": "enemy"})
	assert_int(dealt).is_greater(0)
	assert_int(int(p.get("_stagger_ticks"))).is_equal(15)
	assert_int(int(p.get("_hurt_ticks"))).is_equal(36)
	assert_int(Combat.hit(p, 10.0, Vector3.ZERO, 0.0, {"team": "enemy"})).is_equal(0)  # invulnérable
	for i in 36:
		await get_tree().physics_frame
	assert_bool(p.call("is_invulnerable")).is_false()
	Feedback.enabled = true


func test_knockback_respects_resist() -> void:
	p.call("apply_knockback", Vector3(1, 0, 0), 10.0)
	assert_float(Vector2(p.velocity.x, p.velocity.z).length()).is_equal_approx(10.0, 0.01)
	p.stat_block.add_modifier(&"knockback_resist", "flat", 0.5, "test")
	p.call("apply_knockback", Vector3(1, 0, 0), 10.0)
	assert_float(Vector2(p.velocity.x, p.velocity.z).length()).is_equal_approx(5.0, 0.01)


func test_slow_and_face_direction() -> void:
	p.call("set_slowed", 0.5, 30)
	assert_float(p.call("stat", "move_speed_mult")).is_equal_approx(0.5, 0.001)
	for i in 32:
		await get_tree().physics_frame
	assert_float(p.call("stat", "move_speed_mult")).is_equal_approx(1.0, 0.001)
	p.call("face_direction", Vector3(1, 0, 0))
	assert_float(p.get_node("Body").rotation.y).is_equal_approx(-PI / 2.0, 0.01)
