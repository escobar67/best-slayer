extends GdUnitTestSuite
## Décor détaillé du Radôme 12 (2026-11-26) : sphère géodésique correcte, brèche d'un seul tenant du côté voulu,
## blocs « jersey » dans l'emprise de leur collision, décor sans aucune collision et regroupé par matériau.

const RadomeDecor := preload("res://src/levels/radome/radome_decor.gd")
const RadomeLayout := preload("res://src/levels/radome/radome_layout.gd")
const RadomeTerrain := preload("res://src/levels/radome/radome_terrain.gd")
const GameData := preload("res://src/core/game_data.gd")


func _data() -> Dictionary:
	return GameData.get_domain("arena_radome")


func test_geodesic_has_20_freq_squared_faces_on_the_unit_sphere() -> void:
	var g := RadomeDecor.geodesic(3)
	assert_int((g["tris"] as Array).size()).is_equal(20 * 9)
	for t: Array in g["tris"]:
		for v: Vector3 in t:
			assert_float(v.length()).is_equal_approx(1.0, 0.0001)


func test_breach_opens_on_its_azimuth_and_never_on_the_far_side() -> void:
	var d := RadomeDecor.new()
	d.cfg = (_data()["decor_detail"] as Dictionary)
	var br: Dictionary = d.cfg["breach"]
	var az := deg_to_rad(float(br["azimuth"]))
	var el := deg_to_rad((float(br["min_el"]) + float(br["max_el"])) * 0.5)
	assert_bool(d.is_missing(Vector3(cos(az) * cos(el), sin(el), sin(az) * cos(el)))).is_true()
	assert_bool(d.is_missing(Vector3(-cos(az) * cos(el), sin(el), -sin(az) * cos(el)))).is_false()
	assert_bool(d.is_missing(Vector3.UP)).is_false()   # le sommet reste fermé
	d.free()


func test_jersey_block_stays_inside_its_collision_box() -> void:
	var size := Vector3(2.6, 0.75, 1.0)
	var aabb := RadomeTerrain.jersey_mesh(size).get_aabb()
	assert_float(aabb.size.x).is_less_equal(size.x + 0.001)
	assert_float(aabb.size.y).is_less_equal(size.y + 0.001)
	assert_float(aabb.size.z).is_less_equal(size.z + 0.001)


func test_detailed_decor_has_no_collision_and_few_draw_calls() -> void:
	var layout := RadomeLayout.build(_data())
	var d: Node3D = auto_free(RadomeDecor.new())
	d.setup(layout, _data()["decor_detail"])
	assert_array(d.find_children("*", "CollisionObject3D", true, false)).is_empty()
	# Budget d'appels de dessin du décor (ADR-0012 : 2 000 par image en tout). Depuis les modules Blender (séance 3),
	# chaque module garde un maillage par matériau et chaque modèle semé un MultiMesh : on borne la somme des surfaces
	# dessinées par le décor à 5 % du budget (100) ; mesuré en jeu le 2026-11-26 : 838 appels pour toute la scène.
	var draws := 0
	for mi: MeshInstance3D in d.find_children("*", "MeshInstance3D", true, false):
		draws += mi.mesh.get_surface_count() if mi.mesh != null else 0
	for mmi: MultiMeshInstance3D in d.find_children("*", "MultiMeshInstance3D", true, false):
		draws += mmi.multimesh.mesh.get_surface_count()
	print("RADOME_DECOR_DRAWS ", draws)
	assert_int(draws).is_less_equal(100)
