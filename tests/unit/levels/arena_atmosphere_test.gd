extends GdUnitTestSuite
## Particules d'ambiance des arènes (passe « graphismes AAA », 2026-12-14) : `ArenaAtmosphere` lit la description des
## données (cendres, escarbilles, poussière) et les arènes en déclarent.

const ArenaAtmosphere := preload("res://src/levels/arena/arena_atmosphere.gd")
const GameData := preload("res://src/core/game_data.gd")


func test_system_takes_amount_size_and_box_from_data() -> void:
	# Arrange
	var s := {"node": "Cendres", "amount": 120, "lifetime": 9.0, "center": [1.0, 5.0, 2.0], "extents": [10.0, 2.0, 8.0],
		"size": 0.07, "color": "#9C9894", "alpha": 0.5, "energy": 0.8, "drift": [0.0, -0.4, 0.0]}
	# Act
	var ps: CPUParticles3D = auto_free(ArenaAtmosphere.make_system(null, s))
	# Assert
	assert_str(String(ps.name)).is_equal("Cendres")
	assert_int(ps.amount).is_equal(120)
	assert_float(ps.lifetime).is_equal_approx(9.0, 0.001)
	assert_vector(ps.position).is_equal_approx(Vector3(1, 5, 2), Vector3.ONE * 0.001)
	assert_vector(ps.emission_box_extents).is_equal_approx(Vector3(10, 2, 8), Vector3.ONE * 0.001)
	assert_float((ps.mesh as QuadMesh).size.x).is_equal_approx(0.07, 0.0001)
	assert_float(ps.direction.y).is_less(0.0)   # les cendres tombent


func test_disabled_build_removes_previous_particles() -> void:
	# Arrange
	var arena: Node3D = auto_free(Node3D.new())
	ArenaAtmosphere.build(arena, [{"node": "Poussiere"}], true)
	assert_object(arena.get_node_or_null(ArenaAtmosphere.ROOT_NAME)).is_not_null()
	# Act
	ArenaAtmosphere.build(arena, [{"node": "Poussiere"}], false)
	# Assert
	assert_object(arena.get_node_or_null(ArenaAtmosphere.ROOT_NAME)).is_null()


func test_each_arena_declares_ambient_particles() -> void:
	# Arrange / Act
	var fonderie: Array = GameData.get_domain("arena_fonderie")["lighting_peint"]["atmosphere"]
	var cour: Array = GameData.get_domain("arena_layout")["lighting_peint"]["atmosphere"]
	var radome: Array = GameData.get_domain("arena_radome")["look_dusk"]["atmosphere"]
	# Assert
	assert_bool(fonderie.is_empty() or cour.is_empty() or radome.is_empty()).is_false()
