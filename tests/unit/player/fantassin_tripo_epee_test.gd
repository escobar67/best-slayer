extends GdUnitTestSuite
## Épée Tripo du Fantassin (2026-12-07, GLB envoyé par Juan David, `tools/art/epee_fantassin_tripo.gd`) : c'est
## l'épée tenue par le modèle Tripo, orientée comme le code l'attend (+Y vers la pointe, fusée autour de l'origine,
## donc dans le poing), à la longueur de l'ancienne épée, avec sa lueur cyan peinte.

const MODEL := preload("res://assets/models/characters/chr_fantassin_tripo.tscn")
const SWORD := "res://assets/models/weapons/wpn_epee_fantassin_tripo.res"
## Longueur de l'ancienne épée (`chr_fantassin_tripo_epee.res`) et tolérance (m).
const OLD_LENGTH := 1.05
const LENGTH_TOL := 0.03

var _model: Node3D


func before_test() -> void:
	_model = MODEL.instantiate() as Node3D
	add_child(_model)


func after_test() -> void:
	_model.queue_free()


func _sword() -> MeshInstance3D:
	return _model.find_child("Epee", true, false) as MeshInstance3D


func test_tripo_model_holds_the_tripo_sword_in_the_right_hand() -> void:
	var sword := _sword()
	assert_object(sword).is_not_null()
	assert_str(sword.mesh.resource_path).is_equal(SWORD)
	assert_str((sword.get_parent() as BoneAttachment3D).bone_name).is_equal("mixamorig_RightHand")


func test_sword_points_up_with_the_grip_at_the_origin_and_keeps_the_old_length() -> void:
	var box := _sword().mesh.get_aabb()
	assert_float(box.size.y).is_equal_approx(OLD_LENGTH, LENGTH_TOL)
	# Pommeau juste sous l'origine, pointe loin au-dessus : la main (origine) tient la fusée, pas la lame.
	assert_float(box.position.y).is_between(-0.15, -0.06)
	assert_float(box.end.y).is_greater(0.85)
	# La garde (le plus large) est au-dessus du poing, près de l'origine.
	var arrays := _sword().mesh.surface_get_arrays(0)
	var widest := 0.0
	var widest_y := 0.0
	for v: Vector3 in arrays[Mesh.ARRAY_VERTEX]:
		if absf(v.x) > widest:
			widest = absf(v.x)
			widest_y = v.y
	assert_float(widest_y).is_between(0.0, 0.2)


func test_sword_material_glows_only_where_the_emission_map_is_painted() -> void:
	var mat := _sword().mesh.surface_get_material(0) as StandardMaterial3D
	assert_object(mat.albedo_texture).is_not_null()
	assert_bool(mat.emission_enabled).is_true()
	assert_object(mat.emission_texture).is_not_null()
	# ADD ajouterait la couleur d'émission (blanc) à toute l'épée : épée blanche unie.
	assert_int(mat.emission_operator).is_equal(BaseMaterial3D.EMISSION_OP_MULTIPLY)
