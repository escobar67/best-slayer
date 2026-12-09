extends GdUnitTestSuite
## Château au loin de La Fonderie (rendu AAA du 2026-12-07) : donjons crénelés, tourelles, meurtrières, fusionnés en
## deux maillages sans ombre (pas un appel de dessin par bloc).

const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")


func _castle_meshes() -> Array:
	var d := FonderieDecor.new() as Node3D
	d.set("steam", false)
	add_child(d)
	auto_free(d)
	return d.get_node("Generated").get_children().filter(func(n: Node) -> bool:
		return n is MeshInstance3D and (n as MeshInstance3D).mesh is ArrayMesh \
			and (n as MeshInstance3D).cast_shadow == GeometryInstance3D.SHADOW_CASTING_SETTING_OFF)


func test_castle_is_two_merged_meshes_without_shadows() -> void:
	# Arrange / Act
	var meshes := _castle_meshes()
	# Assert
	assert_int(meshes.size()).is_equal(2)


func test_castle_silhouette_is_detailed() -> void:
	# Arrange / Act
	var body := (_castle_meshes()[0] as MeshInstance3D).mesh as ArrayMesh
	# Assert : créneaux, tourelles et flèches (8 donjons) : bien plus que les 4 blocs par donjon d'avant
	assert_int(body.surface_get_array_len(0)).is_greater(8 * 4 * 24 * 5)
	assert_float(body.get_aabb().size.y).is_greater(30.0)
