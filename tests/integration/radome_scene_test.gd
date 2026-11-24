extends GdUnitTestSuite
## Intégration : la scène de test du Radôme 12 se construit depuis ses données (blocs avec collision, muret qu'on
## n'enjambe pas, apparitions des 4 héros et des ennemis) et la vague de test fait apparaître ses Faucheurs.

const Rng := preload("res://src/core/rng.gd")
const SCENE := "res://src/levels/radome/radome_test.tscn"

var scene: Node3D


func before_test() -> void:
	Rng.authority_override = -1
	scene = (load(SCENE) as PackedScene).instantiate()
	scene.set("spawn_tank", false)
	add_child(scene)
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	if is_instance_valid(scene):
		scene.queue_free()
	await get_tree().process_frame


func _ray_down(at: Vector2) -> Dictionary:
	var q := PhysicsRayQueryParameters3D.create(Vector3(at.x, 10.0, at.y), Vector3(at.x, -1.0, at.y))
	return scene.get_world_3d().direct_space_state.intersect_ray(q)


func test_markers_match_the_layout() -> void:
	var layout: Dictionary = scene.get("layout")
	assert_int(scene.call("hero_spawns").size()).is_equal(4)
	assert_int(scene.call("enemy_spawns").size()).is_equal((layout["enemy_spawns"] as Array).size())
	assert_int(get_tree().get_nodes_in_group("radome_barrier").size()).is_equal((layout["barriers"] as Array).size())


func test_barriers_collide_and_stay_low() -> void:
	var layout: Dictionary = scene.get("layout")
	var b: Dictionary = (layout["barriers"] as Array)[0]
	var hit := _ray_down(b["pos"])
	assert_bool(hit.is_empty()).is_false()
	assert_float((hit["position"] as Vector3).y).is_between(0.5, 0.8)


func test_wall_blocks_a_hero_sized_body_up_to_its_full_height() -> void:
	var r := float((scene.get("layout") as Dictionary)["play_radius"])
	var shape := SphereShape3D.new()
	shape.radius = 0.4
	var q := PhysicsShapeQueryParameters3D.new()
	q.shape = shape
	q.transform = Transform3D(Basis(), Vector3(0, 3.0, -(r + 0.4)))
	assert_bool(scene.get_world_3d().direct_space_state.intersect_shape(q, 1).is_empty()).is_false()


func test_test_wave_spawns_on_the_pad() -> void:
	var wave: Array = scene.call("spawn_wave", 12)
	assert_int(wave.size()).is_equal(12)
	var r := float((scene.get("layout") as Dictionary)["play_radius"])
	for e: Node3D in wave:
		assert_float(Vector2(e.global_position.x, e.global_position.z).length()).is_less(r)
