extends GdUnitTestSuite
## Château au loin de La Fonderie (rendu AAA du 2026-12-07) : donjons crénelés, tourelles, meurtrières, fusionnés en
## trois maillages sans ombre (pierre, ouvertures, fenêtres éclairées ; pas un appel de dessin par bloc).

const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")


func _castle_meshes(half := 24.0) -> Array:
	var d := FonderieDecor.new() as Node3D
	d.set("steam", false)
	d.set("half", half)
	add_child(d)
	auto_free(d)
	return d.get_node("Generated").get_children().filter(func(n: Node) -> bool:
		return n is MeshInstance3D and (n as MeshInstance3D).mesh is ArrayMesh \
			and (n as MeshInstance3D).cast_shadow == GeometryInstance3D.SHADOW_CASTING_SETTING_OFF)


func test_castle_is_three_merged_meshes_without_shadows() -> void:
	# Arrange / Act
	var meshes := _castle_meshes()
	# Assert : pierre, ouvertures sombres, fenêtres éclairées (2026-12-18)
	assert_int(meshes.size()).is_equal(3)


func test_some_castle_windows_glow_warm_below_the_bloom_threshold() -> void:
	# Arrange / Act
	var lit := _castle_meshes().filter(func(n: Node) -> bool: return n.name == "ChateauFenetres")
	# Assert : lueur chaude ténue (le château est habité), sous le seuil du bloom (1,0) pour rester lointaine
	assert_int(lit.size()).is_equal(1)
	var m := (lit[0] as MeshInstance3D).material_override as StandardMaterial3D
	assert_bool(m.emission_enabled).is_true()
	assert_float(m.emission.r).is_greater(m.emission.b)
	assert_float(m.emission_energy_multiplier).is_between(0.2, 1.0)


func test_castle_silhouette_is_detailed() -> void:
	# Arrange / Act
	var body := (_castle_meshes()[0] as MeshInstance3D).mesh as ArrayMesh
	# Assert : créneaux, tourelles et flèches (8 donjons) : bien plus que les 4 blocs par donjon d'avant
	assert_int(body.surface_get_array_len(0)).is_greater(8 * 4 * 24 * 5)
	assert_float(body.get_aabb().size.y).is_greater(30.0)


func test_castle_stays_clear_of_a_wide_courtyard() -> void:
	# Arrange : cour du Débordement (80 m) ; le château doit rester derrière les alcôves, jamais sur la ligne de ciel
	# du mur (2026-12-18 : la courtine à 64 m cachait les créneaux du mur du fond)
	var half := 40.0
	var body := (_castle_meshes(half)[0] as MeshInstance3D).mesh as ArrayMesh
	var verts: PackedVector3Array = body.surface_get_arrays(0)[Mesh.ARRAY_VERTEX]
	# Act
	var nearest := INF
	for v in verts:
		nearest = minf(nearest, maxf(absf(v.x), absf(v.z)))
	# Assert : au-delà du fond des alcôves (6,5 m) plus une bonne marge
	assert_float(nearest).is_greater(half + FonderieDecor.ALCOVE + 15.0)
