extends GdUnitTestSuite
## Contrat du GLB de jeu du Fantassin (modèle v22 intégré le 2026-11-27, `tools/art/fantassin_glb_jeu.py`) : ce que
## lisent player.gd, hero_animator.gd, pose_builder.gd, hero_stage.gd et main_menu.gd.

const MODEL := preload("res://assets/models/characters/chr_fantassin_anim.glb")
const CLIPS := ["idle", "run", "attack_1", "attack_2", "attack_3", "throw", "dash", "jump", "hit", "death"]

var _model: Node3D


func before_test() -> void:
	_model = MODEL.instantiate() as Node3D
	add_child(_model)


func after_test() -> void:
	_model.queue_free()


func test_nodes_read_by_the_game_are_where_the_scripts_look() -> void:
	for path in ["Fantassin_Rig/Skeleton3D", "Fantassin_Rig/Skeleton3D/mixamorig_Spine2/Lames",
			"Fantassin_Rig/Skeleton3D/mixamorig_RightHand/Epee", "Fantassin_Rig/Skeleton3D/mixamorig_Head/Cheveux"]:
		assert_object(_model.get_node_or_null(path)).is_not_null()
	assert_object(_model.find_child("AnimationPlayer", true, false)).is_not_null()


func test_skeleton_has_the_70_bones_of_the_v22_rig_plus_the_12_cape_bones_of_v27() -> void:
	var sk := _model.find_child("Skeleton3D", true, false) as Skeleton3D
	assert_int(sk.get_bone_count()).is_equal(82)   # 70 os v22 + 3 chaînes de 4 os de cape (v27, 2026-11-27)
	for bone in ["mixamorig_Hips", "mixamorig_RightHand", "mixamorig_LeftToeBase", "epauliere", "cape_back_1"]:
		assert_int(sk.find_bone(bone)).is_greater_equal(0)


func test_every_clip_the_animator_plays_is_in_the_model() -> void:
	var player := _model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	for clip: String in CLIPS:
		assert_bool(player.has_animation(clip)).is_true()


func test_sword_blade_runs_along_plus_y_of_the_epee_node() -> void:
	# _fit_sword, la rallonge d'énergie et l'estoc plongeant lisent la lame sur +Y du nœud `Epee`
	var sword := _model.find_child("Epee", true, false) as MeshInstance3D
	var box := sword.mesh.get_aabb()
	assert_float(box.end.y).is_greater(0.8)
	assert_float(box.size.y).is_greater(box.size.x * 4.0)
	assert_float(box.size.y).is_greater(box.size.z * 4.0)
