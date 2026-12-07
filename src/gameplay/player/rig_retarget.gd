extends RefCounted
## Reciblage d'un squelette Mixamo sur un autre (mêmes noms d'os, axes locaux différents), par orientation monde.
## Pour chaque os : au repos, sa direction (vers son premier enfant) est alignée sur celle de l'os source ; ce décalage
## fixe est ensuite appliqué à la rotation monde de l'os source à chaque pose. La hanche suit la position monde de la
## hanche source. Sert au `PoseMirror` (essai en jeu) et à la cuisson des clips (`tools/art/cuire_animations_tripo.gd`).

const HIPS := "mixamorig_Hips"
## Enfant qui donne la direction d'un os à plusieurs enfants : le même des deux côtés, l'ordre des enfants
## différant d'un squelette à l'autre (Hips : Spine ou LeftUpLeg en premier ; Spine2 : Neck ou LeftShoulder ; main :
## Thumb1 ou Index1). Un mauvais choix tourne les sommets peints sur l'os (pan de cape à la taille, poing décalé).
const AIM_CHILD := {
	"mixamorig_Hips": "mixamorig_Spine",
	"mixamorig_Spine2": "mixamorig_Neck",
	"mixamorig_LeftHand": "mixamorig_LeftHandMiddle1",
	"mixamorig_RightHand": "mixamorig_RightHandMiddle1",
}

var source: Skeleton3D
var target: Skeleton3D
## Par os cible : index de l'os source (-1 = sans équivalent) et décalage de repos.
var _map := PackedInt32Array()
var _offset: Array[Quaternion] = []
var _hips := -1
## Préfixe retiré des noms d'os cibles pour trouver l'os source (2026-12-07 : « mixamorig_ » pour recibler les anciens
## squelettes de Sévère, Brèche et Demain-9, sans préfixe, vers leurs modèles Tripo). Vide : mêmes noms des deux côtés.
var strip_prefix := ""


## Prépare le reciblage de `p_source` vers `p_target` (les deux dans l'arbre, à leur place). `p_strip_prefix` : voir
## `strip_prefix`.
func _init(p_source: Skeleton3D, p_target: Skeleton3D, p_strip_prefix := "") -> void:
	source = p_source
	target = p_target
	strip_prefix = p_strip_prefix
	var n := target.get_bone_count()
	_map.resize(n)
	_offset.resize(n)
	var a_src := source.global_basis.orthonormalized()
	var a_dst := target.global_basis.orthonormalized()
	for i in n:
		var j := source.find_bone(target.get_bone_name(i).trim_prefix(strip_prefix))
		_map[i] = j
		_offset[i] = Quaternion.IDENTITY
		if j < 0:
			continue
		var src_rest := a_src.get_rotation_quaternion() * source.get_bone_global_rest(j).basis.get_rotation_quaternion()
		var dst_rest := a_dst.get_rotation_quaternion() * target.get_bone_global_rest(i).basis.get_rotation_quaternion()
		var swing := Quaternion.IDENTITY
		var aim := aim_child(target, i, source, strip_prefix)
		var d_dst := direction(target, i, aim)
		var d_src := direction(source, j, aim.trim_prefix(strip_prefix))
		if d_dst != Vector3.ZERO and d_src != Vector3.ZERO:
			swing = Quaternion((a_dst * d_dst).normalized(), (a_src * d_src).normalized())
		_offset[i] = src_rest.inverse() * swing * dst_rest
	_hips = target.find_bone(HIPS)


## Nom de l'enfant qui oriente `bone` (du squelette `sk`) : celui d'`AIM_CHILD`, sinon le premier enfant dont le nom
## (sans `strip`) existe aussi dans `other`, sinon le premier petit-enfant (os absent de l'ancien squelette : Spine1
## de Mixamo, entre Spine et Spine2). Vide pour une extrémité.
static func aim_child(sk: Skeleton3D, bone: int, other: Skeleton3D, strip := "") -> String:
	var name := sk.get_bone_name(bone)
	if AIM_CHILD.has(name) and sk.find_bone(AIM_CHILD[name]) >= 0 \
			and other.find_bone(str(AIM_CHILD[name]).trim_prefix(strip)) >= 0:
		return AIM_CHILD[name]
	for kid in sk.get_bone_children(bone):
		if other.find_bone(sk.get_bone_name(kid).trim_prefix(strip)) >= 0:
			return sk.get_bone_name(kid)
	if strip != "" and other.find_bone(name.trim_prefix(strip)) >= 0:
		for kid in sk.get_bone_children(bone):
			for grandkid in sk.get_bone_children(kid):
				if other.find_bone(sk.get_bone_name(grandkid).trim_prefix(strip)) >= 0:
					return sk.get_bone_name(grandkid)
	return ""


## Direction de repos de l'os vers son enfant `child`, repère du squelette (ZERO si absent).
static func direction(sk: Skeleton3D, bone: int, child: String) -> Vector3:
	var kid := sk.find_bone(child) if child != "" else -1
	if kid < 0:
		return Vector3.ZERO
	return sk.get_bone_global_rest(kid).origin - sk.get_bone_global_rest(bone).origin


## Pose le squelette cible d'après la pose courante du squelette source.
func apply() -> void:
	if _map.is_empty():
		return
	var a_src := source.global_basis.get_rotation_quaternion()
	var a_dst_inv := target.global_basis.get_rotation_quaternion().inverse()
	var n := target.get_bone_count()
	var global_rot: Array[Quaternion] = []
	global_rot.resize(n)
	# Os Mixamo rangés parents d'abord : un seul passage suffit
	for i in n:
		var parent := target.get_bone_parent(i)
		var parent_rot := global_rot[parent] if parent >= 0 else Quaternion.IDENTITY
		var j := _map[i]
		var g: Quaternion
		if j >= 0:
			g = a_dst_inv * a_src * source.get_bone_global_pose(j).basis.get_rotation_quaternion() * _offset[i]
		else:
			g = parent_rot * target.get_bone_rest(i).basis.get_rotation_quaternion()
		global_rot[i] = g
		target.set_bone_pose_rotation(i, (parent_rot.inverse() * g).normalized())
	if _hips >= 0 and _map[_hips] >= 0:
		var world := source.global_transform * source.get_bone_global_pose(_map[_hips]).origin
		var local := target.global_transform.affine_inverse() * world
		var parent := target.get_bone_parent(_hips)
		if parent >= 0:
			local = target.get_bone_global_pose(parent).affine_inverse() * local
		target.set_bone_pose_position(_hips, local)
