extends GdUnitTestSuite
## Bras gauche du Fantassin Tripo sous la cape (2026-12-07, 2e retour de Juan David en jeu : « la cape est toujours
## collée au coude, elle n'est pas séparée ; problème avec l'articulation de la main gauche »).
## 1. Le tissu ne suit pas le bras gauche (`fantassin_tripo_cape_test.gd`, 2026-12-24).
## 2. `bras_sous_cape.gd` borne l'écart du bras et du poignet à leur repos, en gardant la torsion.

const MODEL := preload("res://assets/models/characters/chr_fantassin_tripo.tscn")
const BrasSousCape := preload("res://src/gameplay/player/bras_sous_cape.gd")
const MAX_DEG := 22.0
const SWUNG_DEG := 70.0


func test_fantassin_scene_carries_the_arm_modifier() -> void:
	var model := auto_free(MODEL.instantiate()) as Node3D
	var mod := model.find_child("BrasSousCape", true, false)
	assert_object(mod).is_not_null()
	assert_object(mod.get_script()).is_equal(BrasSousCape)
	assert_object(mod.get_parent()).is_instanceof(Skeleton3D)


func test_clamp_swing_brings_a_swung_bone_back_to_the_limit_and_keeps_twist() -> void:
	# Arrange : bras le long de -Y, enfant à 0,3 ; écarté de 70° vers l'avant, tordu de 40° autour de son axe
	var sk := auto_free(Skeleton3D.new()) as Skeleton3D
	var arm := sk.add_bone("arm")
	var child := sk.add_bone("forearm")
	sk.set_bone_parent(child, arm)
	sk.set_bone_rest(arm, Transform3D.IDENTITY)
	sk.set_bone_rest(child, Transform3D(Basis.IDENTITY, Vector3(0, -0.3, 0)))
	sk.reset_bone_poses()
	var axis := Vector3.DOWN
	var twist := Quaternion(axis, deg_to_rad(40.0))
	var swing := Quaternion(Vector3.RIGHT, deg_to_rad(SWUNG_DEG))
	sk.set_bone_pose_rotation(arm, swing * twist)
	# Act
	var before := BrasSousCape.clamp_swing(sk, arm, axis, deg_to_rad(MAX_DEG))
	# Assert
	var q := sk.get_bone_pose_rotation(arm)
	assert_float(rad_to_deg(before)).is_equal_approx(SWUNG_DEG, 0.1)
	assert_float(rad_to_deg((q * axis).angle_to(axis))).is_equal_approx(MAX_DEG, 0.1)
	# même torsion : l'axe X tourné reste dans le plan attendu (swing borné × même twist)
	var expected := Quaternion(Vector3.RIGHT, deg_to_rad(MAX_DEG)) * twist
	assert_float(rad_to_deg(q.angle_to(expected))).is_less(0.1)


func test_clamp_swing_leaves_a_bone_inside_the_limit_untouched() -> void:
	var sk := auto_free(Skeleton3D.new()) as Skeleton3D
	var arm := sk.add_bone("arm")
	sk.set_bone_rest(arm, Transform3D.IDENTITY)
	sk.reset_bone_poses()
	var small := Quaternion(Vector3.RIGHT, deg_to_rad(10.0))
	sk.set_bone_pose_rotation(arm, small)
	BrasSousCape.clamp_swing(sk, arm, Vector3.DOWN, deg_to_rad(MAX_DEG))
	assert_float(sk.get_bone_pose_rotation(arm).angle_to(small)).is_less(1e-4)
