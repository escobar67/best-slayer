extends GdUnitTestSuite
## Couvre : fissures du Fissureur en volume (FissureFx, 2026-12-13, chantier 5 de l'audit du 12) — axe de la crevasse
## contenu dans la zone annoncée, dalles réparties des deux côtés sans dépasser la zone, sortie des dalles au passage
## du front puis retombée, formes identiques pour une même graine (hôte et invité), blocs de roche fermés et éclairés
## vers l'extérieur, nœuds créés puis libérés, et absence de la coulée plate dans le Fissureur.

const FissureFx := preload("res://src/vfx/fissure_fx.gd")
const RockMesh := preload("res://src/vfx/rock_mesh.gd")
const Fissureur := preload("res://src/gameplay/enemies/fissureur.gd")

const LENGTH := 4.0
const WIDTH := 1.6


func _look() -> Dictionary:
	var all: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/enemies.json"))
	return all["types"]["fissureur"]["fissure_look"]


func test_axis_stays_inside_the_announced_zone_and_starts_and_ends_on_it() -> void:
	for seed: float in [0.0, 3.7, 41.2, 88.8]:
		var offs := FissureFx.centerline(seed, float(_look()["axis_amp"]) * WIDTH)
		assert_int(offs.size()).is_equal(FissureFx.AXIS_POINTS)
		assert_float(offs[0]).is_equal(0.0)
		assert_float(offs[FissureFx.AXIS_POINTS - 1]).is_equal(0.0)
		for z in range(0, 41):
			# Crevasse ouverte (0,36 demi-zone) + écart de l'axe : reste dans la zone qui brûle
			var x := absf(FissureFx.axis_at(offs, float(z) * 0.1, LENGTH))
			assert_float(x + WIDTH * 0.5 * 0.36).is_less_equal(WIDTH * 0.5)


func test_same_seed_gives_the_same_crevasse() -> void:
	var a := FissureFx.slab_layout(LENGTH, 12.5, _look())
	var b := FissureFx.slab_layout(LENGTH, 12.5, _look())
	assert_int(a.size()).is_equal(b.size())
	for i in a.size():
		assert_float(float(a[i]["z"])).is_equal(float(b[i]["z"]))
		assert_float(float(a[i]["tilt"])).is_equal(float(b[i]["tilt"]))
	assert_array(FissureFx.centerline(12.5, 0.3)).is_equal(FissureFx.centerline(12.5, 0.3))
	assert_bool(FissureFx.centerline(12.5, 0.3) == FissureFx.centerline(13.5, 0.3)).is_false()


func test_slabs_line_both_sides_along_the_whole_crack() -> void:
	var slabs := FissureFx.slab_layout(LENGTH, 5.0, _look())
	var left := 0
	var right := 0
	for s: Dictionary in slabs:
		assert_float(float(s["z"])).is_between(0.0, LENGTH)
		assert_float(float(s["tilt"])).is_between(deg_to_rad(15.0), deg_to_rad(50.0))
		if float(s["side"]) < 0.0:
			left += 1
		else:
			right += 1
	assert_int(left).is_equal(right)
	# Au moins une paire de dalles par demi-mètre de crevasse environ : un vrai bord, pas trois cailloux
	assert_int(left).is_greater_equal(int(LENGTH / 0.6))


func test_slab_rises_when_the_front_passes_then_sinks_as_lava_cools() -> void:
	assert_float(FissureFx.slab_rise(-0.1, 0.14, 1.0, 0.3)).is_equal(0.0)
	assert_float(FissureFx.slab_rise(0.07, 0.14, 1.0, 0.3)).is_between(0.5, 1.0)
	assert_float(FissureFx.slab_rise(0.14, 0.14, 1.0, 0.3)).is_equal_approx(1.0, 0.001)
	assert_float(FissureFx.slab_rise(1.0, 0.14, 0.15, 0.3)).is_equal_approx(0.5, 0.001)
	assert_float(FissureFx.slab_rise(1.0, 0.14, 0.0, 0.3)).is_equal(0.0)


func test_rock_block_is_closed_and_lit_from_outside() -> void:
	var mesh := RockMesh.box(0.2, 7.0)
	var arrays := mesh.surface_get_arrays(0)
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	assert_int(verts.size()).is_equal(36)
	for i in range(0, verts.size(), 3):
		var centre := (verts[i] + verts[i + 1] + verts[i + 2]) / 3.0
		# Normale vers l'extérieur ; Godot dessine la face avant quand les sommets tournent dans le sens horaire,
		# soit (v1 - v0) × (v2 - v0) tourné vers l'intérieur
		assert_float(normals[i].dot(centre)).is_greater(0.0)
		assert_float((verts[i + 1] - verts[i]).cross(verts[i + 2] - verts[i]).dot(normals[i])).is_less(0.0)


func test_fissure_nodes_are_built_then_freed() -> void:
	var host := auto_free(Node3D.new()) as Node3D
	add_child(host)
	var fx := FissureFx.make(host, Vector3(1, 0, 2), Vector3(0, 0, -1), LENGTH, WIDTH, _look(), 3.0)
	assert_object(fx.get_node_or_null("Cicatrice")).is_not_null()
	var mmi := fx.get_node("Dalles") as MultiMeshInstance3D
	assert_int(mmi.multimesh.instance_count).is_equal(FissureFx.slab_layout(LENGTH, 3.0, _look()).size())
	FissureFx.telegraph(fx, 0.5)
	FissureFx.erupt(fx)
	FissureFx.advance(fx, 0.1, 1.0, 0.016, 0.2)
	FissureFx.advance(fx, 1.0, 0.5, 0.016, 0.2)
	# Après le passage du front, les dalles sont sorties du sol
	var t := mmi.multimesh.get_instance_transform(0)
	assert_float(t.origin.y).is_greater(-0.05)
	fx.queue_free()
	await await_idle_frame()
	assert_bool(is_instance_valid(fx)).is_false()


func test_fissureur_no_longer_draws_the_flat_lava_plane() -> void:
	var code := FileAccess.get_file_as_string("res://src/gameplay/enemies/fissureur.gd")
	assert_bool(code.contains("CouleeFx")).is_false()
	assert_bool(code.contains("FissureFx.make")).is_true()
	assert_float(Fissureur.fissure_seed(Vector3(1.04, 0, 2.0), 0)).is_equal(Fissureur.fissure_seed(Vector3(1.0, 0, 2.0), 0))
