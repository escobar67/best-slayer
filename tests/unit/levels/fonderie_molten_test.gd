extends GdUnitTestSuite
## Haut-fourneau de La Fonderie en métal en fusion (fil « graphismes de tout le jeu », 2026-12-14) : la gueule et la
## coulée portent le shader animé `fonderie_molten.gdshader` (plus d'aplat émissif) et restent hors du nœud
## « Generated », que fonderie_terrain.gd fusionne par matériau (le shader lit les coordonnées locales de la boîte).

const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")
const MOLTEN := "res://assets/shaders/fonderie_molten.gdshader"


func _decor() -> Node3D:
	var d := FonderieDecor.new() as Node3D
	d.set("steam", false)
	add_child(d)
	auto_free(d)
	return d


func _molten_meshes(root: Node) -> Array[MeshInstance3D]:
	var out: Array[MeshInstance3D] = []
	for n: Node in root.find_children("*", "MeshInstance3D", true, false):
		var m := (n as MeshInstance3D).material_override as ShaderMaterial
		if m != null and m.shader != null and m.shader.resource_path == MOLTEN:
			out.append(n as MeshInstance3D)
	return out


func test_furnace_mouth_and_run_use_the_molten_shader() -> void:
	# Arrange / Act
	var meshes := _molten_meshes(_decor())
	# Assert : une gueule (mode 0) et une coulée (mode 1)
	var modes: Array = meshes.map(func(mi: MeshInstance3D) -> int: return int((mi.material_override as ShaderMaterial).get_shader_parameter("mode")))
	modes.sort()
	assert_array(modes).is_equal([0, 1])


func test_molten_meshes_stay_out_of_the_merged_group() -> void:
	# Arrange
	var d := _decor()
	var generated := d.get_node("Generated")
	# Act
	var meshes := _molten_meshes(d)
	# Assert : aucune sous « Generated » (la fusion par matériau casserait leurs coordonnées locales)
	assert_int(meshes.size()).is_equal(2)
	for mi in meshes:
		assert_bool(generated.is_ancestor_of(mi)).is_false()


func test_molten_box_size_matches_its_mesh() -> void:
	# Arrange / Act
	var meshes := _molten_meshes(_decor())
	# Assert : le shader ramène les sommets à 0-1 avec `size` ; une taille fausse décale toute la chaleur
	for mi in meshes:
		var size: Vector3 = (mi.material_override as ShaderMaterial).get_shader_parameter("size")
		assert_vector(size).is_equal_approx((mi.mesh as BoxMesh).size, Vector3.ONE * 0.001)
