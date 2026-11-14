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


## Emprises au sol (plan XZ) des obstacles de l'arène, sol et murs exclus : disque pour les cylindres, polygone
## (enveloppe convexe des sommets, rotation comprise) pour les boîtes et les troncs de pyramide du relief (estrades,
## terrasses : chantier arène du 2026-11-14).
func _obstacles() -> Array:
	var out: Array = []
	for body in arena.find_children("*", "StaticBody3D", true, false):
		if body.name == "Floor" or str(body.name).begins_with("Wall"):
			continue
		for shape_node in body.get_children():
			if not shape_node is CollisionShape3D:
				continue
			var cs := shape_node as CollisionShape3D
			var shape := cs.shape
			var xf := cs.global_transform
			if shape is CylinderShape3D:
				out.append({"center": xf.origin, "radius": (shape as CylinderShape3D).radius})
				continue
			var pts := PackedVector3Array()
			if shape is BoxShape3D:
				var h := (shape as BoxShape3D).size * 0.5
				for c: Vector3 in [Vector3(-1, 0, -1), Vector3(1, 0, -1), Vector3(1, 0, 1), Vector3(-1, 0, 1)]:
					pts.append(c * h)
			elif shape is ConvexPolygonShape3D:
				pts = (shape as ConvexPolygonShape3D).points
			var flat := PackedVector2Array()
			for p in pts:
				var w := xf * p
				flat.append(Vector2(w.x, w.z))
			# 15 cm de tolérance : le pied des rampes d'estrade est enterré de 5 cm sous le sol (aucune gêne)
			var shrunk := Geometry2D.offset_polygon(Geometry2D.convex_hull(flat), -0.15)
			if not shrunk.is_empty():
				out.append(shrunk[0])
	return out


func _inside_obstacle(p: Vector3, obstacles: Array) -> bool:
	for o: Variant in obstacles:
		if o is Dictionary:
			var c: Vector3 = o["center"]
			if Vector2(p.x - c.x, p.z - c.z).length() < float(o["radius"]):
				return true
			continue
		if Geometry2D.is_point_in_polygon(Vector2(p.x, p.z), o as PackedVector2Array):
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
