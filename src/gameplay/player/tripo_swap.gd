extends RefCounted
## ESSAI (branche de test, 2026-12-06) : habille le Fantassin du nouveau modèle Tripo (`chr_fantassin_tripo.glb`).
##
## Le modèle actuel (`chr_fantassin_anim.glb`) reste en place et continue de jouer ses 10 clips et tout le code
## d'animation (HeroAnimator, poses de la plongée, épée d'énergie) : on masque seulement son corps. Le nouveau corps
## est posé à côté, mis à l'échelle de l'ancien, et un `PoseMirror` recopie à chaque image la pose de l'ancien
## squelette sur le nouveau (mêmes noms d'os Mixamo, axes locaux différents : reciblage par orientation monde).
## L'épée d'énergie et les lames du dos restent celles de l'ancien modèle (le GLB Tripo n'en a pas).
##
## Désactiver : `ENABLED := false`.

const ENABLED := true
const MODEL_PATH := "res://assets/models/characters/chr_fantassin_tripo.glb"
## Pièces de l'ancien modèle gardées visibles (absentes du nouveau).
const KEEP_VISIBLE := ["Epee", "Lames"]


## Installe le nouveau corps à côté de `old_model`. Renvoie le modèle ajouté (null si désactivé ou introuvable).
static func install(old_model: Node3D) -> Node3D:
	if not ENABLED or old_model == null or not ResourceLoader.exists(MODEL_PATH):
		return null
	var old_sk := old_model.find_child("Skeleton3D", true, false) as Skeleton3D
	if old_sk == null:
		return null
	var tripo := (load(MODEL_PATH) as PackedScene).instantiate() as Node3D
	tripo.name = "ModeleTripo"
	old_model.get_parent().add_child(tripo)
	tripo.transform = old_model.transform
	var new_sk := tripo.find_child("Skeleton3D", true, false) as Skeleton3D
	# Échelle : même hauteur de crâne au repos que l'ancien modèle (≈ ×1,71 mesuré)
	var top := "mixamorig_HeadTop_End"
	var old_h := (old_sk.global_transform * old_sk.get_bone_global_rest(old_sk.find_bone(top))).origin.y \
		- old_model.global_position.y
	var new_h := (new_sk.global_transform * new_sk.get_bone_global_rest(new_sk.find_bone(top))).origin.y \
		- tripo.global_position.y
	if new_h > 0.01:
		tripo.scale *= old_h / new_h
	for mi in old_model.find_children("*", "MeshInstance3D", true, false):
		if not (str(mi.name) in KEEP_VISIBLE):
			(mi as MeshInstance3D).visible = false
	var mirror := PoseMirror.new()
	mirror.name = "PoseMirror"
	mirror.source = old_sk
	new_sk.add_child(mirror)
	mirror.bind()
	return tripo


## Recopie la pose du squelette `source` sur le squelette parent, os par os (même nom). Pour chaque os, on aligne au
## repos sa direction (vers son premier enfant) sur celle de l'os source, puis on applique la rotation monde de l'os
## source avec ce décalage fixe : les axes locaux différents des deux squelettes ne comptent plus.
class PoseMirror extends SkeletonModifier3D:
	var source: Skeleton3D
	## Par os du squelette cible : index de l'os source (-1 = pas d'équivalent), décalage de repos.
	var _map: PackedInt32Array = []
	var _offset: Array[Quaternion] = []
	var _hips := -1

	func bind() -> void:
		var sk := get_skeleton()
		if sk == null or source == null:
			return
		var n := sk.get_bone_count()
		_map.resize(n)
		_offset.resize(n)
		var a_src := source.global_basis.get_rotation_quaternion()
		var a_dst := sk.global_basis.get_rotation_quaternion()
		for i in n:
			var j := source.find_bone(sk.get_bone_name(i))
			_map[i] = j
			_offset[i] = Quaternion.IDENTITY
			if j < 0:
				continue
			var src_rest := a_src * source.get_bone_global_rest(j).basis.get_rotation_quaternion()
			var dst_rest := a_dst * sk.get_bone_global_rest(i).basis.get_rotation_quaternion()
			var swing := Quaternion.IDENTITY
			var d_dst := _direction(sk, i)
			var d_src := _direction(source, j)
			if d_dst != Vector3.ZERO and d_src != Vector3.ZERO:
				swing = Quaternion((sk.global_basis.orthonormalized() * d_dst).normalized(),
					(source.global_basis.orthonormalized() * d_src).normalized())
			_offset[i] = src_rest.inverse() * swing * dst_rest
		_hips = sk.find_bone("mixamorig_Hips")

	## Direction de repos de l'os vers son premier enfant, dans l'espace du squelette (ZERO pour une extrémité).
	static func _direction(sk: Skeleton3D, bone: int) -> Vector3:
		var kids := sk.get_bone_children(bone)
		if kids.is_empty():
			return Vector3.ZERO
		return sk.get_bone_global_rest(kids[0]).origin - sk.get_bone_global_rest(bone).origin

	func _process_modification_with_delta(_delta: float) -> void:
		var sk := get_skeleton()
		if sk == null or source == null or _map.is_empty():
			return
		var a_src := source.global_basis.get_rotation_quaternion()
		var a_dst_inv := sk.global_basis.get_rotation_quaternion().inverse()
		var n := sk.get_bone_count()
		var global_rot: Array[Quaternion] = []
		global_rot.resize(n)
		# Les os Mixamo sont rangés parents d'abord : un seul passage suffit
		for i in n:
			var parent := sk.get_bone_parent(i)
			var parent_rot := global_rot[parent] if parent >= 0 else Quaternion.IDENTITY
			var j := _map[i]
			var g: Quaternion
			if j >= 0:
				var src_world := a_src * source.get_bone_global_pose(j).basis.get_rotation_quaternion()
				g = a_dst_inv * src_world * _offset[i]
			else:
				g = parent_rot * sk.get_bone_rest(i).basis.get_rotation_quaternion()
			global_rot[i] = g
			sk.set_bone_pose_rotation(i, (parent_rot.inverse() * g).normalized())
		if _hips >= 0 and _map[_hips] >= 0:
			var world := source.global_transform * source.get_bone_global_pose(_map[_hips]).origin
			var local := sk.global_transform.affine_inverse() * world
			var parent := sk.get_bone_parent(_hips)
			if parent >= 0:
				local = sk.get_bone_global_pose(parent).affine_inverse() * local
			sk.set_bone_pose_position(_hips, local)
