extends GdUnitTestSuite
## Épave modélisée du Convoi Écrasé (audit visuel 2026-12-03, lot 7 : les caisses n'étaient que des cubes) : le modèle
## de `events.json` est chargé, posé au sol, orienté vers sa route, à l'échelle des anciennes primitives, avec ses
## cartes PBR ; sans fichier, repli sur les primitives.

const EventDirector := preload("res://src/gameplay/events/event_director.gd")
const GameData := preload("res://src/core/game_data.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")

## Emprise au sol maximale (m) : la zone d'interaction du convoi (escort_radius 5 m) doit rester plus large.
const MAX_FOOTPRINT := 5.0
const MAX_HEIGHT := 2.0
const MAX_TRIANGLES := 16000


func _model_path() -> String:
	return str((GameData.get_domain("events")["events"] as Dictionary)["convoi_ecrase"].get("model", ""))


func _aabb(root: Node3D) -> AABB:
	var box := AABB()
	var first := true
	for mi: Node in root.find_children("*", "MeshInstance3D", true, false):
		var m := mi as MeshInstance3D
		var b := (root.global_transform.affine_inverse() * m.global_transform) * m.get_aabb()
		box = b if first else box.merge(b)
		first = false
	return box


@warning_ignore("integer_division")
func _triangles(root: Node) -> int:
	var total := 0
	for mi: Node in root.find_children("*", "MeshInstance3D", true, false):
		var mesh := (mi as MeshInstance3D).mesh
		for s in mesh.get_surface_count():
			var index: Variant = mesh.surface_get_arrays(s)[Mesh.ARRAY_INDEX]
			total += (index as PackedInt32Array).size() / 3
	return total


func test_data_names_an_existing_wreck_model() -> void:
	assert_str(_model_path()).is_not_empty()
	assert_bool(ResourceLoader.exists(_model_path())).is_true()


func test_wreck_sits_on_the_ground_at_the_old_scale() -> void:
	# Arrange / Act
	var wreck := EventDirector.convoy_visual(_model_path())
	add_child(auto_free(wreck))
	await get_tree().process_frame
	var box := _aabb(wreck)
	# Assert : posé au sol (ni enterré ni flottant), emprise et hauteur d'un chariot
	assert_str(str(wreck.name)).is_equal("ConvoyWreck")
	assert_float(box.position.y).is_between(-0.05, 0.05)
	assert_float(box.size.y).is_between(1.0, MAX_HEIGHT)
	assert_float(box.size.x).is_between(3.0, MAX_FOOTPRINT)
	assert_float(box.size.z).is_between(3.0, MAX_FOOTPRINT)
	# Le timon pointe vers +Z (le convoi est tourné vers sa destination) : l'épave déborde plus devant que derrière
	assert_float(box.end.z).is_greater(-box.position.z)
	assert_int(_triangles(wreck)).is_between(2000, MAX_TRIANGLES)


func test_wreck_materials_keep_their_baked_pbr_maps() -> void:
	# Arrange / Act
	var wreck := EventDirector.convoy_visual(_model_path())
	add_child(auto_free(wreck))
	# Assert : le matériau peint garde rugosité/métal et relief cuits après le rendu peint
	var found := 0
	for mi: Node in wreck.find_children("*", "MeshInstance3D", true, false):
		var m := mi as MeshInstance3D
		for i in m.get_surface_override_material_count():
			var mat := m.get_surface_override_material(i) as BaseMaterial3D
			if mat != null and PaintedLook.is_pbr(mat):
				found += 1
				assert_object(mat.normal_texture).is_not_null()
				assert_float(mat.metallic).is_equal(1.0)
	assert_int(found).is_greater(0)


func test_wreck_falls_back_to_primitives_without_model() -> void:
	# Act
	var wreck := EventDirector.convoy_visual("res://assets/models/props/absent.glb")
	add_child(auto_free(wreck))
	# Assert
	assert_str(str(wreck.name)).is_equal("ConvoyWreck")
	assert_int(wreck.get_child_count()).is_greater(5)
	assert_object(wreck.get_child(0) as MeshInstance3D).is_not_null()
