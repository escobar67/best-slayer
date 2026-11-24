extends GdUnitTestSuite
## Fabrique de poses par cibles (2026-11-24, estoc plongeant du Fantassin) : la cinématique inverse à deux os amène
## bien la main ou le pied sur sa cible, et l'arme tenue pointe où on le demande.

const PoseBuilder := preload("res://src/gameplay/player/pose_builder.gd")
const MODEL := preload("res://assets/models/characters/chr_fantassin_anim.glb")
const TOLERANCE := 0.02

var _model: Node3D
var _pb: RefCounted


func before_test() -> void:
	_model = MODEL.instantiate() as Node3D
	add_child(_model)
	_pb = PoseBuilder.new(_model.find_child("Skeleton3D", true, false) as Skeleton3D, _model)


func after_test() -> void:
	_model.queue_free()


func test_rest_pose_stands_upright_in_model_space() -> void:
	# Le squelette du Fantassin est couché de 90° : dans le repère du modèle, la tête est bien au-dessus du bassin
	assert_float(_pb.bone_position("mixamorig_Head").y).is_greater(_pb.bone_position("mixamorig_Hips").y + 0.3)
	assert_float(absf(_pb.forward().y)).is_less(0.001)


func test_reach_puts_the_hand_on_a_target_within_arm_length() -> void:
	var target: Vector3 = _pb.bone_position("mixamorig_Spine2") + _pb.forward() * 0.35 + Vector3.UP * 0.2
	_pb.reach("mixamorig_RightArm", "mixamorig_RightForeArm", "mixamorig_RightHand", target, Vector3.DOWN)
	assert_float(_pb.bone_position("mixamorig_RightHand").distance_to(target)).is_less(TOLERANCE)


func test_reach_stretches_towards_a_target_out_of_range() -> void:
	var shoulder: Vector3 = _pb.bone_position("mixamorig_LeftArm")
	var arm: float = shoulder.distance_to(_pb.bone_position("mixamorig_LeftForeArm")) \
		+ _pb.bone_position("mixamorig_LeftForeArm").distance_to(_pb.bone_position("mixamorig_LeftHand"))
	_pb.reach("mixamorig_LeftArm", "mixamorig_LeftForeArm", "mixamorig_LeftHand", shoulder + Vector3.UP * 5.0, Vector3.BACK)
	var hand: Vector3 = _pb.bone_position("mixamorig_LeftHand")
	assert_float(shoulder.distance_to(hand)).is_equal_approx(arm, TOLERANCE)
	assert_float((hand - shoulder).normalized().dot(Vector3.UP)).is_greater(0.99)


func test_aim_axis_points_the_held_blade_down() -> void:
	var sword := _model.find_child("Epee*", true, false) as Node3D
	var axis := sword.transform.basis.y.normalized()
	_pb.aim_axis("mixamorig_RightHand", axis, Vector3.DOWN)
	var hand: Transform3D = _pb.bone_global(_pb.skeleton.find_bone("mixamorig_RightHand"))
	assert_float((hand.basis.orthonormalized() * axis).dot(Vector3.DOWN)).is_greater(0.999)


func test_animation_has_one_rotation_per_bone_and_the_root_position() -> void:
	var anim: Animation = _pb.to_animation("Fantassin_Rig/Skeleton3D", 0.5)
	assert_int(anim.get_track_count()).is_equal(_pb.skeleton.get_bone_count() + 1)
	assert_float(anim.length).is_equal(0.5)
