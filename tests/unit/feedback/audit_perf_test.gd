extends GdUnitTestSuite
## Corrections de performance de l'audit du 2026-11-13 (production/qa/audit-2026-11-13/) : regroupement du décor,
## plafond d'effets, maillages réutilisés, modèles d'ennemis gardés en mémoire.

const StaticBatch := preload("res://src/core/static_batch.gd")
const Fx := preload("res://src/core/fx.gd")
const SwordArc := preload("res://src/vfx/sword_arc.gd")
const EnemyShapes := preload("res://src/gameplay/enemies/enemy_shapes.gd")
const GameData := preload("res://src/core/game_data.gd")


func _box(parent: Node3D, pos: Vector3, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var b := BoxMesh.new()
	b.size = Vector3.ONE
	mi.mesh = b
	mi.material_override = mat
	parent.add_child(mi)
	mi.position = pos
	return mi


func test_static_batch_merges_one_mesh_per_material_and_block() -> void:
	var root: Node3D = auto_free(Node3D.new())
	var side := Node3D.new()
	root.add_child(side)
	side.position = Vector3(10, 0, 0)
	var stone := StandardMaterial3D.new()
	var rust := StandardMaterial3D.new()
	for i in 4:
		_box(side, Vector3(i * 2, 0, 0), stone)
	_box(side, Vector3(0, 3, 0), rust)
	_box(side, Vector3(2, 3, 0), rust)
	var light := OmniLight3D.new()
	side.add_child(light)
	var removed := StaticBatch.merge(root)
	assert_int(removed).is_equal(6)
	var lots := side.find_children("*Lot*", "MeshInstance3D", false, false)
	assert_int(lots.size()).is_equal(2)
	# La lumière n'est pas touchée ; les boîtes gardent leur place dans le repère du côté
	assert_int(side.find_children("*", "OmniLight3D", false, false).size()).is_equal(1)
	var stone_lot: MeshInstance3D = lots[0] if (lots[0] as MeshInstance3D).material_override == stone else lots[1]
	var aabb := stone_lot.mesh.get_aabb()
	assert_float(aabb.position.x).is_equal_approx(-0.5, 0.001)
	assert_float(aabb.end.x).is_equal_approx(6.5, 0.001)


func test_static_batch_keeps_unindexed_meshes_merged_after_a_primitive() -> void:
	# Audit 2026-11-15 : une boîte (indexée) suivie d'un arc fait au SurfaceTool (sans index) : les triangles de l'arc
	# disparaissaient du lot (arcs, balustres, îles et auvent invisibles dans la Cour et le hub)
	var root: Node3D = auto_free(Node3D.new())
	var block := Node3D.new()
	root.add_child(block)
	var stone := StandardMaterial3D.new()
	_box(block, Vector3.ZERO, stone)
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for v: Vector3 in [Vector3(5, 0, 0), Vector3(5, 2, 0), Vector3(6, 0, 0)]:
		st.set_normal(Vector3.BACK)
		st.set_tangent(Plane(Vector3.RIGHT, 1.0))
		st.set_uv(Vector2.ZERO)
		st.add_vertex(v)
	var tri := MeshInstance3D.new()
	tri.mesh = st.commit()
	tri.material_override = stone
	block.add_child(tri)
	assert_int(StaticBatch.merge(root)).is_equal(2)
	var lot := block.get_child(0) as MeshInstance3D
	var faces := lot.mesh.get_faces()
	assert_int(faces.size()).is_equal(12 * 3 + 3)   # 12 triangles de la boîte + celui de l'arc
	assert_float(lot.mesh.get_aabb().end.x).is_equal_approx(6.0, 0.001)


func test_static_batch_keeps_scripted_and_lonely_meshes() -> void:
	var root: Node3D = auto_free(Node3D.new())
	var mat := StandardMaterial3D.new()
	var lonely := _box(root, Vector3.ZERO, StandardMaterial3D.new())
	var scripted := _box(root, Vector3(2, 0, 0), mat)
	var script := GDScript.new()
	script.source_code = "extends MeshInstance3D\n"
	script.reload()
	scripted.set_script(script)
	_box(root, Vector3(4, 0, 0), mat)
	assert_int(StaticBatch.merge(root)).is_equal(0)
	assert_bool(is_instance_valid(lonely)).is_true()
	assert_bool(is_instance_valid(scripted)).is_true()


func test_fx_cap_is_read_from_data_and_short_effects_stop_at_the_cap() -> void:
	var cap := int((GameData.get_domain("feedback")["readability"] as Dictionary)["fx_max_alive"])
	assert_int(cap).is_greater(0)
	var world: Node3D = auto_free(Node3D.new())
	add_child(world)
	for i in cap + 30:
		Fx.ring(world, Vector3.ZERO, 1.0, Color.WHITE, 0.2)
	assert_int(Fx.alive_count()).is_less_equal(cap)
	# Un télégraphe (anneau long) passe toujours, même au plafond
	var before := world.get_child_count()
	Fx.ring(world, Vector3.ZERO, 3.0, Color.RED, 1.2)
	assert_int(world.get_child_count()).is_equal(before + 1)
	world.queue_free()
	await get_tree().process_frame


func test_sword_arc_reuses_its_mesh_for_the_same_swing() -> void:
	var a := SwordArc._cached_arc(2.8, 70.0, 0.55, 1.0, SwordArc.ENERGY)
	var b := SwordArc._cached_arc(2.8, 70.0, 0.55, 1.0, SwordArc.ENERGY)
	var c := SwordArc._cached_arc(2.8, 70.0, 0.55, -1.0, SwordArc.ENERGY)
	assert_object(a).is_same(b)
	assert_object(a).is_not_same(c)


func test_enemy_models_are_loaded_once() -> void:
	EnemyShapes.preload_models()
	for id: String in EnemyShapes.MODELS:
		assert_object(EnemyShapes.model_scene(id)).is_same(EnemyShapes.model_scene(id))
