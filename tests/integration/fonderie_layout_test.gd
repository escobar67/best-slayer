extends GdUnitTestSuite
## Intégration : la scène de test de La Fonderie respecte les règles de jouabilité du GDD Arène procédurale
## (surface F1, passages ≥ 3 m et connexité F2/F3, points d'apparition, hauteur des obstacles) et
## l'habillage n'ajoute aucune collision dans la cour.

const Rng := preload("res://src/core/rng.gd")
const SCENE := "res://src/levels/fonderie/fonderie_test.tscn"
const CELL := 0.5

var scene: Node3D


func before_test() -> void:
	Rng.authority_override = -1
	scene = (load(SCENE) as PackedScene).instantiate()
	scene.set("spawn_bastion", false)
	add_child(scene)
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	if is_instance_valid(scene):
		scene.queue_free()
	await get_tree().process_frame


func _plinths() -> Array[StaticBody3D]:
	var out: Array[StaticBody3D] = []
	for n in scene.get_node("Geometry").get_children():
		if n.is_in_group("fonderie_plinth"):
			out.append(n)
	return out


func _plinth_radius(p: StaticBody3D) -> float:
	return ((p.get_node("Shape") as CollisionShape3D).shape as CylinderShape3D).radius


## Un corps de `MIN_PASSAGE` de large, posé juste au-dessus du sol, touche-t-il un obstacle ou un mur ?
func _blocked(x: float, z: float, width: float) -> bool:
	var shape := CylinderShape3D.new()
	shape.radius = width * 0.5
	shape.height = 1.6
	var q := PhysicsShapeQueryParameters3D.new()
	q.shape = shape
	q.transform = Transform3D(Basis.IDENTITY, Vector3(x, 0.85, z))
	q.collision_mask = 1
	return not scene.get_world_3d().direct_space_state.intersect_shape(q, 1).is_empty()


func _cell(p: Vector3) -> Vector2i:
	return Vector2i(roundi(p.x / CELL), roundi(p.z / CELL))


func test_playable_area_within_gdd_bounds() -> void:
	var half: float = scene.get("HALF")
	var area := 4.0 * half * half
	for p in _plinths():
		area -= PI * pow(_plinth_radius(p), 2)
	assert_float(area).is_between(1400.0, 2400.0)


func test_two_low_offset_plinths_and_clear_central_lane() -> void:
	var plinths := _plinths()
	assert_int(plinths.size()).is_equal(2)
	var max_h: float = scene.get("MAX_OBSTACLE_HEIGHT")
	for p in plinths:
		var shape := (p.get_node("Shape") as CollisionShape3D).shape as CylinderShape3D
		assert_float(p.global_position.y + shape.height * 0.5).is_less_equal(max_h)
	# décalés : ni alignés sur X ni sur Z, de part et d'autre de l'axe central
	assert_float(absf(plinths[0].global_position.z - plinths[1].global_position.z)).is_greater(4.0)
	assert_bool(signf(plinths[0].global_position.x) != signf(plinths[1].global_position.x)).is_true()
	# passage central dégagé : couloir nord-sud de 6 m de large, d'un muret à l'autre, sans obstacle
	var half: float = scene.get("HALF")
	var z := -(half - 3.5)
	while z <= half - 3.5:
		assert_bool(_blocked(0.0, z, 6.0)).override_failure_message("couloir central bouché en z=%.1f" % z).is_false()
		z += 1.0


## F2 + F3 : un corps de 3 m de large circule partout, d'un seul tenant, et atteint tous les points d'apparition.
func test_three_metre_body_reaches_everything() -> void:
	var half: float = scene.get("HALF")
	var width: float = scene.get("MIN_PASSAGE")
	var n := int(half / CELL)
	var free := {}
	for i in range(-n, n + 1):
		for j in range(-n, n + 1):
			if not _blocked(i * CELL, j * CELL, width):
				free[Vector2i(i, j)] = true
	var start := _cell((scene.call("hero_spawns")[0] as Marker3D).global_position)
	assert_bool(free.has(start)).is_true()
	var seen := {start: true}
	var queue: Array[Vector2i] = [start]
	while not queue.is_empty():
		var c: Vector2i = queue.pop_back()
		for d: Vector2i in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
			var nb := c + d
			if free.has(nb) and not seen.has(nb):
				seen[nb] = true
				queue.append(nb)
	assert_int(seen.size()).override_failure_message("zones isolées pour un corps de 3 m").is_equal(free.size())
	for m: Marker3D in scene.call("enemy_spawns") + scene.call("hero_spawns"):
		assert_bool(seen.has(_cell(m.global_position))).override_failure_message("%s inaccessible" % m.name).is_true()
	# on fait le tour de chaque socle : un point libre de chaque côté
	for p in _plinths():
		var r := _plinth_radius(p) + 0.4 + width * 0.5 + CELL
		for d: Vector3 in [Vector3.RIGHT, Vector3.LEFT, Vector3.FORWARD, Vector3.BACK]:
			var c := _cell(p.global_position + d * r)
			assert_bool(seen.has(c)).override_failure_message("%s : côté %s non contournable" % [p.name, d]).is_true()


func test_spawn_markers_follow_gdd() -> void:
	var enemies: Array = scene.call("enemy_spawns")
	assert_int(enemies.size()).is_greater_equal(12)
	for m: Marker3D in enemies:
		var d := Vector2(m.global_position.x, m.global_position.z).length()
		assert_float(d).is_between(9.0, 22.0)
	var heroes: Array = scene.call("hero_spawns")
	assert_int(heroes.size()).is_equal(4)
	for i in heroes.size():
		var h := heroes[i] as Marker3D
		assert_bool(_blocked(h.global_position.x, h.global_position.z, 3.0)).override_failure_message("obstacle à moins de 1,5 m de %s" % h.name).is_false()
		for j in range(i + 1, heroes.size()):
			assert_float(h.global_position.distance_to((heroes[j] as Marker3D).global_position)).is_greater_equal(2.0)


func test_decor_adds_no_collision_and_reuses_project_hero() -> void:
	var decor := scene.get_node("Decor")
	assert_int(decor.get_child_count()).is_greater(0)
	assert_array(decor.find_children("*", "CollisionObject3D", true, false)).is_empty()
	var player := get_tree().get_first_node_in_group("player")
	assert_object(player).is_not_null()
	assert_str(player.scene_file_path).is_equal("res://src/gameplay/player/player.tscn")
	assert_object(player.get_node("CameraPivot/SpringArm3D/Camera3D")).is_not_null()
