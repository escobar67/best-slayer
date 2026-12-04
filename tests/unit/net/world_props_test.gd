extends GdUnitTestSuite
## Plan multijoueur E13c : le décor de combat des boss (marques au sol, accessoires) est décrit chez l'hôte puis
## reconstruit à l'identique chez l'invité ; une description venue du réseau hors forme est refusée ; les mises à jour
## serrées (transformation, visibilité, opacité) reviennent intactes à la quantification près.

const WorldProps := preload("res://src/net/world_props.gd")
const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")

const COLOR := Color(0.62, 0.2, 1.0, 0.45)
const POS_TOLERANCE := 0.002


func _sector_mesh(a0: float, width: float, r_in: float, r_out: float, steps: int) -> ArrayMesh:
	var mesh := ArrayMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = BossZones.sector_triangles(a0, width, r_in, r_out, steps)
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


func test_a_boss_ground_sector_is_rebuilt_with_the_same_geometry_and_color() -> void:
	# Arrange : une couronne d'un quart de tour (BossZones.mark_sector)
	var mark: MeshInstance3D = auto_free(MeshInstance3D.new())
	mark.mesh = _sector_mesh(0.4, PI * 0.5, 1.5, 4.0, 9)
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.albedo_color = COLOR
	mark.material_override = mat
	# Act
	var desc := WorldProps.describe(mark)
	var rebuilt: MeshInstance3D = auto_free(WorldProps.build(desc))
	# Assert
	assert_bool(WorldProps.valid_desc(desc)).is_true()
	var want := (mark.mesh as ArrayMesh).surface_get_arrays(0)[Mesh.ARRAY_VERTEX] as PackedVector3Array
	var got := (rebuilt.mesh as ArrayMesh).surface_get_arrays(0)[Mesh.ARRAY_VERTEX] as PackedVector3Array
	assert_int(got.size()).is_equal(want.size())
	for i in want.size():
		assert_float(got[i].distance_to(want[i])).is_less_equal(0.0001)
	var m := rebuilt.material_override as StandardMaterial3D
	assert_bool(m.albedo_color.is_equal_approx(COLOR)).is_true()
	assert_int(m.shading_mode).is_equal(BaseMaterial3D.SHADING_MODE_UNSHADED)
	assert_int(m.transparency).is_equal(BaseMaterial3D.TRANSPARENCY_ALPHA)


func test_a_full_disc_and_a_holder_with_a_child_are_rebuilt() -> void:
	# Arrange : disque plein (BossZones), et un support avec une scie couchée (Grand Recycleur, repli primitif)
	var disc: MeshInstance3D = auto_free(MeshInstance3D.new())
	disc.mesh = _sector_mesh(0.0, TAU, 0.0, 3.5, 36)
	var holder: Node3D = auto_free(Node3D.new())
	var saw := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = 1.2
	cyl.bottom_radius = 1.2
	cyl.height = 0.16
	saw.mesh = cyl
	saw.rotation.z = PI * 0.5
	holder.add_child(saw)
	# Act
	var disc_back: MeshInstance3D = auto_free(WorldProps.build(WorldProps.describe(disc)))
	var holder_back: Node3D = auto_free(WorldProps.build(WorldProps.describe(holder)))
	# Assert
	var verts := (disc_back.mesh as ArrayMesh).surface_get_arrays(0)[Mesh.ARRAY_VERTEX] as PackedVector3Array
	assert_int(verts.size()).is_equal(36 * 6)
	assert_float(verts[verts.size() - 1].distance_to(Vector3(3.5, 0.0, 0.0))).is_less_equal(0.001)
	assert_int(holder_back.get_child_count()).is_equal(1)
	var child := holder_back.get_child(0) as MeshInstance3D
	assert_float((child.mesh as CylinderMesh).top_radius).is_equal_approx(1.2, 0.0001)
	assert_float(child.rotation.z).is_equal_approx(PI * 0.5, 0.0001)


func test_unknown_meshes_and_scripted_nodes_are_not_described() -> void:
	var quad: MeshInstance3D = auto_free(MeshInstance3D.new())
	quad.mesh = QuadMesh.new()
	var label: Label3D = auto_free(Label3D.new())
	assert_dict(WorldProps.describe(quad)).is_empty()
	assert_dict(WorldProps.describe(label)).is_empty()


func test_malformed_descriptions_from_the_network_are_refused() -> void:
	assert_bool(WorldProps.valid_desc({"m": ["box", 1.0, 1.0, 1.0], "c": COLOR})).is_true()
	assert_bool(WorldProps.valid_desc({"m": ["box", 1.0, 1.0]})).is_false()
	assert_bool(WorldProps.valid_desc({"m": ["mesh", "res://evil.tres"]})).is_false()
	assert_bool(WorldProps.valid_desc({"m": ["scene", 999]})).is_false()
	assert_bool(WorldProps.valid_desc({"m": ["sphere", 1.0e9, 1.0]})).is_false()
	assert_bool(WorldProps.valid_desc({"m": ["box", 1, 1, 1], "script": "x"})).is_false()
	assert_bool(WorldProps.valid_desc({"m": ["none"], "k": [{"m": ["none"], "k": [{"m": ["none"]}]}]})).is_false()
	assert_bool(WorldProps.valid_desc({"m": ["sector", 0.0, 1.0, 0.0, 2.0, 500]})).is_false()
	assert_bool(WorldProps.valid_desc({"m": ["sphere", NAN, 1.0]})).is_false()
	assert_bool(WorldProps.valid_desc({"m": ["cyl", -1.0, 1.0, 1.0]})).is_false()
	assert_bool(WorldProps.valid_desc({"m": ["sector", -0.5, 1.0, 0.0, 2.0, 6]})).is_true()
	assert_bool(WorldProps.valid_desc({"m": ["box", 1, 1, 1], "e": INF})).is_false()


func test_compact_updates_round_trip() -> void:
	# Arrange : chaîne étirée et tournée (Contremaître), à moitié transparente
	var xf := Transform3D(Basis(Quaternion(Vector3.UP, Vector3(0.3, 0.8, -0.5).normalized())) \
		* Basis.from_scale(Vector3(1.0, 7.5, 1.0)), Vector3(12.25, 2.5, -30.75))
	var out := PackedByteArray()
	# Act
	WorldProps.pack_update(out, 321, [xf, false, 128])
	WorldProps.pack_update(out, 9, [Transform3D.IDENTITY, true, -1])
	var ups := WorldProps.unpack_updates(out)
	# Assert
	assert_int(out.size()).is_equal(2 * WorldProps.UPDATE_BYTES)
	assert_int(int(ups[0]["id"])).is_equal(321)
	assert_float((ups[0]["xf"] as Transform3D).origin.distance_to(xf.origin)).is_less_equal(POS_TOLERANCE)
	for axis in 3:
		assert_float(((ups[0]["xf"] as Transform3D).basis[axis] - xf.basis[axis]).length()).is_less_equal(0.01)
	assert_bool(bool(ups[0]["visible"])).is_false()
	assert_float(float(ups[0]["alpha"])).is_equal_approx(128.0 / 255.0, 0.001)
	assert_float(float(ups[1]["alpha"])).is_equal(-1.0)
	assert_array(WorldProps.unpack_updates(out.slice(0, 5))).is_empty()


## Audit visuel du 2026-12-03 (axe 2) : les marques des boss sont des télégraphes au sol (TelegraphDecal). L'invité
## reconstruit la même matière (forme, couleur) et la jauge voyage dans l'octet d'opacité.
func test_a_ground_telegraph_is_rebuilt_with_its_shape_color_and_progress() -> void:
	# Arrange : une couronne et un couloir de boss, jauges à 40 % et 70 %
	var parent: Node3D = auto_free(Node3D.new())
	add_child(parent)
	var ring := BossZones.mark_sector(parent, Vector3(2.0, 0.0, -1.0), 0.0, TAU, 4.0, 9.0, COLOR)
	var lane := BossZones.mark_corridor(parent, Vector3.ZERO, Vector3(1.0, 0.0, 1.0), 14.0, 1.4, COLOR)
	BossZones.set_progress(ring, 0.4)
	BossZones.set_progress(lane, 0.7)
	# Act
	var ring_copy: MeshInstance3D = auto_free(WorldProps.build(WorldProps.describe(ring)))
	var lane_copy: MeshInstance3D = auto_free(WorldProps.build(WorldProps.describe(lane)))
	# Assert
	for pair: Array in [[ring, ring_copy, 0.4], [lane, lane_copy, 0.7]]:
		var copy := pair[1] as MeshInstance3D
		assert_bool(WorldProps.valid_desc(WorldProps.describe(pair[0]))).is_true()
		assert_bool(TelegraphDecal.is_decal(copy.material_override)).is_true()
		assert_bool(TelegraphDecal.color_of(copy.material_override).is_equal_approx(COLOR)).is_true()
		assert_float(WorldProps.alpha_of(copy)).is_equal_approx(float(pair[2]), 0.0001)
	var rm := ring_copy.material_override as ShaderMaterial
	assert_float(float(rm.get_shader_parameter("r_in"))).is_equal_approx(4.0, 0.001)
	assert_float(float(rm.get_shader_parameter("r_out"))).is_equal_approx(9.0, 0.001)
	var lm := lane_copy.material_override as ShaderMaterial
	assert_int(int(lm.get_shader_parameter("shape"))).is_equal(TelegraphDecal.SHAPE_CORRIDOR)
	assert_float(float(lm.get_shader_parameter("length_m"))).is_equal_approx(14.0, 0.001)
	assert_float(float(lm.get_shader_parameter("half_w"))).is_equal_approx(0.7, 0.001)
	# La mise à jour serrée de l'hôte fait avancer la jauge de l'invité
	WorldProps.set_alpha(ring_copy, 1.0)
	assert_float(TelegraphDecal.progress_of(ring_copy.material_override)).is_equal(1.0)


func test_a_ground_telegraph_progress_out_of_range_is_refused() -> void:
	var desc := {"m": ["box", 1.4, 0.02, 14.0], "c": COLOR, "g": 1.5}
	assert_bool(WorldProps.valid_desc(desc)).is_false()
	desc["g"] = NAN
	assert_bool(WorldProps.valid_desc(desc)).is_false()
	desc["g"] = 0.25
	assert_bool(WorldProps.valid_desc(desc)).is_true()
