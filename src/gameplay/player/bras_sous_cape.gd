extends SkeletonModifier3D
## Bras gauche du Fantassin Tripo tenu sous la cape (2026-12-07, retour de Juan David en jeu : « la cape est toujours
## collée au coude, elle n'est pas séparée ; il y a un problème avec l'articulation de la main gauche »).
##
## Le modèle Tripo n'a pas de bras modélisé sous la cape : le tissu en tient lieu. Les clips Mixamo et UAL lancent le
## bras gauche loin devant (course, coups) ; la cape suivait comme une manche et se pliait au coude. Le tissu est
## désormais porté par la clavicule et le buste (`tools/art/patch_fantassin_tripo_glb.py > CAPE_ARM_SHARE`), et ce
## modificateur borne, après l'animation, l'écart du bras à sa pose de repos (bras pendant, celle du maillage) :
## l'avant-bras sort de sous la cape et bouge librement au coude.
##
## La main Tripo a des doigts soudés : plier chaque phalange la tordait (doigts qui ondulent, main « fondue »). Le
## poignet est borné de même, et les doigts sont ramenés vers leur pose de repos (main détendue, telle que modélisée).
##
## Présentation seulement (ADR-0005) : ne lit ni n'écrit l'état de partie. Les réglages sont exposés dans
## `chr_fantassin_tripo.tscn` (nœud `BrasSousCape`).

## Os du bras borné et l'os enfant qui donne son axe.
@export var arm_bone := &"mixamorig_LeftArm"
@export var arm_child := &"mixamorig_LeftForeArm"
## Écart maximal du bras à sa pose de repos, en degrés (0 = bras figé, 180 = libre).
@export_range(0.0, 180.0) var arm_max_deg := 22.0
@export var hand_bone := &"mixamorig_LeftHand"
@export var hand_child := &"mixamorig_LeftHandMiddle1"
## Flexion maximale du poignet, en degrés.
@export_range(0.0, 180.0) var wrist_max_deg := 25.0
## Préfixe des phalanges ramenées vers le repos, et part de repos (0 = animation, 1 = repos).
@export var finger_prefix := "mixamorig_LeftHand"
@export_range(0.0, 1.0) var fingers_rest := 0.85

var _arm := -1
var _arm_axis := Vector3.ZERO
var _hand := -1
var _hand_axis := Vector3.ZERO
var _fingers := PackedInt32Array()
var _bound_to: Skeleton3D


func _bind(sk: Skeleton3D) -> void:
	_bound_to = sk
	_arm = sk.find_bone(arm_bone)
	var ac := sk.find_bone(arm_child)
	_arm_axis = sk.get_bone_rest(ac).origin.normalized() if _arm >= 0 and ac >= 0 else Vector3.ZERO
	_hand = sk.find_bone(hand_bone)
	var hc := sk.find_bone(hand_child)
	_hand_axis = sk.get_bone_rest(hc).origin.normalized() if _hand >= 0 and hc >= 0 else Vector3.ZERO
	_fingers.clear()
	for b in sk.get_bone_count():
		var n := sk.get_bone_name(b)
		if n.begins_with(finger_prefix) and n.length() > finger_prefix.length():
			_fingers.append(b)


func _process_modification_with_delta(_delta: float) -> void:
	var sk := get_skeleton()
	if sk == null:
		return
	if sk != _bound_to:
		_bind(sk)
	if _arm >= 0:
		clamp_swing(sk, _arm, _arm_axis, deg_to_rad(arm_max_deg))
	if _hand >= 0:
		clamp_swing(sk, _hand, _hand_axis, deg_to_rad(wrist_max_deg))
	for b in _fingers:
		var rest := sk.get_bone_rest(b).basis.get_rotation_quaternion()
		sk.set_bone_pose_rotation(b, sk.get_bone_pose_rotation(b).slerp(rest, fingers_rest))


## Ramène l'axe `axis` (repère local de l'os `bone`) à au plus `max_rad` de sa direction au repos, dans le repère du
## parent. Seul l'écart (« swing ») est borné : la torsion autour de l'axe est gardée. Renvoie l'écart avant bornage.
static func clamp_swing(sk: Skeleton3D, bone: int, axis: Vector3, max_rad: float) -> float:
	if axis == Vector3.ZERO:
		return 0.0
	var q := sk.get_bone_pose_rotation(bone)
	var want := sk.get_bone_rest(bone).basis.get_rotation_quaternion() * axis
	var now := q * axis
	var ang := now.angle_to(want)
	if ang <= max_rad or ang < 1e-5:
		return ang
	var target := want.slerp(now, max_rad / ang)
	sk.set_bone_pose_rotation(bone, (Quaternion(now, target) * q).normalized())
	return ang
