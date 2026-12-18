extends GdUnitTestSuite
## Objets au sol de la cour du Débordement (2026-12-18) : voies de wagonnets et éclats, bas, sans collision, fusionnés,
## hors de la fosse du boss et des îlots.

const DebordementYard := preload("res://src/levels/pvp/debordement_yard.gd")
const GameData := preload("res://src/core/game_data.gd")


func _data() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return GameData.get_domain("arena_debordement")


func _build() -> Node3D:
	var root := Node3D.new()
	add_child(root)
	auto_free(root)
	var m := StandardMaterial3D.new()
	DebordementYard.build(root, _data().get("yard", {}), {"rail": m, "sleeper": m, "debris": m})
	return root


func test_yard_is_a_few_merged_meshes_without_collision() -> void:
	# Arrange / Act
	var root := _build()
	# Assert : un maillage par matière (rails, traverses, éclats), aucun corps physique (le jeu ne change pas)
	assert_int(root.find_children("*", "MeshInstance3D", true, false).size()).is_equal(3)
	assert_int(root.find_children("*", "CollisionObject3D", true, false).size()).is_equal(0)


func test_yard_stays_low_and_clear_of_the_pit_and_islands() -> void:
	# Arrange
	var root := _build()
	var layout: Dictionary = _data().get("layout", {})
	var pit := float(layout.get("pit_radius", 11.0))
	var islands: Array = (_data().get("islands", {}) as Dictionary).get("items", [])
	# Act / Assert
	for mi: MeshInstance3D in root.find_children("*", "MeshInstance3D", true, false):
		var verts: PackedVector3Array = mi.mesh.surface_get_arrays(0)[Mesh.ARRAY_VERTEX]
		for v in verts:
			assert_float(v.y).override_failure_message("%s trop haut" % mi.name).is_less(0.25)
			assert_float(Vector2(v.x, v.z).length()).override_failure_message("%s dans la fosse" % mi.name) \
				.is_greater(pit + 1.0)
			for it: Dictionary in islands:
				var p: Array = it.get("pos", [0, 0])
				var r := float((it.get("size", [2, 1, 2]) as Array)[0]) * 0.5
				assert_float(Vector2(v.x - float(p[0]), v.z - float(p[1])).length()) \
					.override_failure_message("%s sous un îlot" % mi.name).is_greater(r * 0.6)


func test_smooth_path_keeps_its_ends_and_mirrors() -> void:
	# Arrange / Act
	var pts := DebordementYard.smooth_path([[-17.0, 39.0], [-17.0, 33.0], [-13.0, 31.0]], -1.0, 4)
	# Assert : extrémités gardées, miroir en x, l'angle arrondi (plus de points que de contrôles)
	assert_vector(pts[0]).is_equal(Vector3(17.0, 0.0, 39.0))
	assert_vector(pts[pts.size() - 1]).is_equal(Vector3(13.0, 0.0, 31.0))
	assert_int(pts.size()).is_greater(3)
