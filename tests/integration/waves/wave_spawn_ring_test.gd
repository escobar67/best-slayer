extends GdUnitTestSuite
## Story vagues-005 — GDD Vagues & apparitions F6 / R9 dans l'arène réelle (requêtes physiques). CA-07.

const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")

var arena: Node
var wm: Node3D
var player: Node3D


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager") as Node3D
	player = get_tree().get_first_node_in_group("player") as Node3D


func after_test() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


## Boîtes englobantes (plan XZ) des obstacles de l'arène, sol et murs exclus.
func _obstacles() -> Array:
	var out: Array = []
	for body in arena.get_children():
		if not body is StaticBody3D or body.name == "Floor" or str(body.name).begins_with("Wall"):
			continue
		for shape_node in body.get_children():
			if shape_node is CollisionShape3D:
				var aabb: AABB = (shape_node as CollisionShape3D).shape.get_debug_mesh().get_aabb()
				aabb.position += (shape_node as Node3D).global_position
				out.append(aabb)
	return out


func _inside_obstacle(p: Vector3, boxes: Array) -> bool:
	for box: AABB in boxes:
		if p.x > box.position.x and p.x < box.end.x and p.z > box.position.z and p.z < box.end.z:
			return true
	return false


func test_300_positions_in_real_arena_are_free_in_ring_and_far_from_hero() -> void:
	var boxes := _obstacles()
	assert_int(boxes.size()).is_greater(0)
	var cfg: Dictionary = wm.get("cfg")
	var hero := player.global_position
	var bad: Array = []
	for i in 300:
		var p: Vector3 = wm.call("_pick_spawn_position")
		var d := SpawnPlacer.flat_distance(p, hero)
		if _inside_obstacle(p, boxes) or not SpawnPlacer.in_arena(p, cfg) \
				or d < float(cfg["spawn_min_distance"]) or d > float(cfg["spawn_ring_max"]) + 0.001:
			bad.append(p)
	assert_array(bad).is_empty()
