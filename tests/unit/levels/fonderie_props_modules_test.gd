extends GdUnitTestSuite
## Modèles Blender détaillés des props de La Fonderie (2026-12-10, `tools/blender/fonderie/build_props.py`) : chaque GLB
## existe, ses maillages portent un matériau connu du jeu (« <forme>_<matériau> »), il est posé au sol (pied à y = 0)
## et sa taille suit la taille nominale que le jeu étire à celle de l'îlot (sinon un îlot déborderait de sa collision).

const FonderieIslands := preload("res://src/levels/fonderie/fonderie_islands.gd")

## Écart toléré entre la boîte du modèle et sa taille nominale (part de chaque côté).
const SIZE_TOLERANCE := 0.15
const FLOOR_TOLERANCE := 0.03


func _bounds(meshes: Dictionary) -> AABB:
	var box := AABB()
	var first := true
	for key: String in meshes:
		var b: AABB = (meshes[key]["xf"] as Transform3D) * (meshes[key]["mesh"] as Mesh).get_aabb()
		box = b if first else box.merge(b)
		first = false
	return box


func test_every_module_names_its_meshes_after_a_game_material() -> void:
	for kind: String in FonderieIslands.MODULE_NOMINAL:
		var meshes := FonderieIslands.module_meshes(kind)
		assert_dict(meshes).is_not_empty()
		for key: String in meshes:
			assert_str(key).starts_with(kind + "_")
			assert_bool(FonderieIslands.MODULE_MATS.has(key.trim_prefix(kind + "_"))).is_true()


func test_every_module_stands_on_the_floor_at_its_nominal_size() -> void:
	for kind: String in FonderieIslands.MODULE_NOMINAL:
		var box := _bounds(FonderieIslands.module_meshes(kind))
		var nominal: Vector3 = FonderieIslands.MODULE_NOMINAL[kind]
		assert_float(box.position.y).is_between(-FLOOR_TOLERANCE, FLOOR_TOLERANCE)
		for axis in 3:
			assert_float(box.size[axis]).is_less_equal(nominal[axis] * (1.0 + SIZE_TOLERANCE))
			assert_float(box.size[axis]).is_greater_equal(nominal[axis] * (1.0 - SIZE_TOLERANCE * 2.0))
