extends GdUnitTestSuite
## Bras gauche du Fantassin Tripo sous la cape (2026-12-07, 2e retour de Juan David en jeu : « la cape est toujours
## collée au coude, elle n'est pas séparée ; problème avec l'articulation de la main gauche »).
## 1. Le tissu ne suit presque plus le bras gauche (`patch_fantassin_tripo_glb.py > CAPE_ARM_SHARE`).
## 2. `bras_sous_cape.gd` borne l'écart du bras et du poignet à leur repos, en gardant la torsion.

const MODEL := preload("res://assets/models/characters/chr_fantassin_tripo.tscn")
const BrasSousCape := preload("res://src/gameplay/player/bras_sous_cape.gd")
## Mesures (2026-12-07) des sommets peints à plus de moitié sur le bras gauche : 2 405 avec la PR 260 (le tissu de cape
## faisait manche), 63 après (la peau de l'épaule). Borne : peau + marge.
const MAX_ON_ARM := 300
const HALF := 0.5
const MAX_DEG := 22.0
const SWUNG_DEG := 70.0


func test_cape_cloth_no_longer_rides_the_left_upper_arm() -> void:
	# Arrange
	var model := auto_free(MODEL.instantiate()) as Node3D
	var mi: MeshInstance3D = null
	for node: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if node.skin != null:
			mi = node
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	var arm := -1
	for b in mi.skin.get_bind_count():
		var name := String(mi.skin.get_bind_name(b))
		if name == "":
			name = sk.get_bone_name(mi.skin.get_bind_bone(b))
		if name == "mixamorig_LeftArm":
			arm = b
	# Act
	var arrays := mi.mesh.surface_get_arrays(0)
	var bones := arrays[Mesh.ARRAY_BONES] as PackedInt32Array
	var weights := arrays[Mesh.ARRAY_WEIGHTS] as PackedFloat32Array
	var count := (arrays[Mesh.ARRAY_VERTEX] as PackedVector3Array).size()
	var per := bones.size() / count
	var on_arm := 0
	for v in count:
		var w := 0.0
		for k in per:
			if bones[v * per + k] == arm:
				w += weights[v * per + k]
		if w > HALF:
			on_arm += 1
	# Assert
	assert_int(arm).is_greater_equal(0)
	assert_int(on_arm).is_less(MAX_ON_ARM)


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
