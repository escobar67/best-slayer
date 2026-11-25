extends RefCounted
## Fabrique des poses d'animation à partir de CIBLES (où sont les mains, les pieds, vers où pointe l'arme), sans passer
## par Blender : utile quand le modèle n'a pas le clip voulu (2026-11-24 : estoc plongeant du Fantassin). Les membres
## sont résolus par cinématique inverse à deux os, dans le repère du MODÈLE (Y vers le haut, `forward` devant lui), quel
## que soit le repère interne du squelette (celui du Fantassin est couché de 90°).
## Présentation seulement (ADR-0005) : produit des ressources Animation, ne lit ni n'écrit la simulation.
##
## Exemple :
##   var pb := PoseBuilder.new(skeleton, model)
##   pb.reach("mixamorig_RightArm", "mixamorig_RightForeArm", "mixamorig_RightHand", cible, Vector3.RIGHT)
##   var anim := pb.to_animation("Fantassin_Rig/Skeleton3D", 0.4)

var skeleton: Skeleton3D
## Repère du squelette exprimé dans celui du modèle (constant : le squelette ne bouge pas dans le modèle)
var to_model: Transform3D
var _local: Array[Transform3D] = []


func _init(p_skeleton: Skeleton3D, model: Node3D) -> void:
	skeleton = p_skeleton
	to_model = _relative(skeleton, model)
	for i in skeleton.get_bone_count():
		_local.append(skeleton.get_bone_rest(i))


## Remplace la pose en cours par `locals` (une transformée locale par os, ordre du squelette) : on part alors d'une
## image d'un clip au lieu du repos (séquences d'arrivée et de mort, `hero_sequence.gd`).
func set_locals(locals: Array) -> void:
	for i in mini(locals.size(), _local.size()):
		_local[i] = locals[i]


## Copie de la pose en cours (une transformée locale par os).
func get_locals() -> Array[Transform3D]:
	return _local.duplicate()


## Transformée de `node` dans le repère de `ancestor` (sans dépendre de l'arbre de scène).
static func _relative(node: Node3D, ancestor: Node3D) -> Transform3D:
	var t := Transform3D.IDENTITY
	var n: Node = node
	while n != null and n != ancestor:
		if n is Node3D:
			t = (n as Node3D).transform * t
		n = n.get_parent()
	return t


## Transformée d'un os dans le repère du modèle, pour la pose en cours de construction.
func bone_global(bone: int) -> Transform3D:
	var t := _local[bone]
	var p := skeleton.get_bone_parent(bone)
	while p >= 0:
		t = _local[p] * t
		p = skeleton.get_bone_parent(p)
	return to_model * t


## Position d'un os (repère du modèle) dans la pose en cours.
func bone_position(bone_name: String) -> Vector3:
	return bone_global(skeleton.find_bone(bone_name)).origin


## Devant du modèle au repos : sens talon → orteils, à plat.
func forward() -> Vector3:
	var foot := skeleton.find_bone("mixamorig_LeftFoot")
	var toe := skeleton.find_bone("mixamorig_LeftToeBase")
	if foot < 0 or toe < 0:
		return Vector3.FORWARD   # squelettes sans orteils (Brèche, Sévère, Demain-9) : repère du corps, devant = −Z
	var d := (to_model * skeleton.get_bone_global_rest(toe)).origin - (to_model * skeleton.get_bone_global_rest(foot)).origin
	d.y = 0.0
	return d.normalized() if d.length() > 0.001 else Vector3.FORWARD


## Déplace la racine (bassin) à `pos`, repère du modèle.
func move_root(bone_name: String, pos: Vector3) -> void:
	var b := skeleton.find_bone(bone_name)
	_local[b].origin = to_model.affine_inverse() * pos


## Tourne l'os `bone_name` pour que l'axe os → `child_name` pointe vers `dir` (repère du modèle).
func aim(bone_name: String, child_name: String, dir: Vector3) -> void:
	var b := skeleton.find_bone(bone_name)
	var c := skeleton.find_bone(child_name)
	var g := bone_global(b)
	var cur := (bone_global(c).origin - g.origin).normalized()
	_rotate_global(b, _arc(cur, dir.normalized()))


## Tourne l'os pour qu'un axe donné dans SON repère local (`local_axis`) pointe vers `dir` (repère du modèle).
## Sert à orienter une arme tenue : l'axe de la lame, exprimé dans le repère de la main.
func aim_axis(bone_name: String, local_axis: Vector3, dir: Vector3) -> void:
	var b := skeleton.find_bone(bone_name)
	var cur := (bone_global(b).basis.orthonormalized() * local_axis).normalized()
	_rotate_global(b, _arc(cur, dir.normalized()))


## Penche l'os de `angle` radians autour de `axis` (repère du modèle).
func lean(bone_name: String, axis: Vector3, angle: float) -> void:
	_rotate_global(skeleton.find_bone(bone_name), Basis(axis.normalized(), angle))


## Cinématique inverse à deux os : amène `end_name` à `target` (repère du modèle), le coude ou le genou tiré vers
## `pole`. Une cible hors de portée tend le membre vers elle.
func reach(root_name: String, mid_name: String, end_name: String, target: Vector3, pole: Vector3) -> void:
	var root := bone_position(root_name)
	var l1 := root.distance_to(bone_position(mid_name))
	var l2 := bone_position(mid_name).distance_to(bone_position(end_name))
	var to := target - root
	var d := clampf(to.length(), absf(l1 - l2) + 0.001, l1 + l2 - 0.001)
	var axis := to.normalized()
	# Distance le long de l'axe et écart du coude (loi des cosinus)
	var along := (l1 * l1 - l2 * l2 + d * d) / (2.0 * d)
	var off := sqrt(maxf(l1 * l1 - along * along, 0.0))
	var side := pole - axis * pole.dot(axis)
	side = side.normalized() if side.length() > 0.001 else axis.cross(Vector3.UP).normalized()
	var mid := root + axis * along + side * off
	aim(root_name, mid_name, mid - root)
	aim(mid_name, end_name, root + axis * d - mid)


## Animation d'une seule pose : une clé de rotation par os (et la position du bassin), chemins relatifs à la racine
## du lecteur (`skeleton_path`, ex. « Fantassin_Rig/Skeleton3D »).
func to_animation(skeleton_path: String, length: float, root_bone := "mixamorig_Hips") -> Animation:
	var anim := Animation.new()
	anim.length = length
	anim.loop_mode = Animation.LOOP_NONE
	for i in skeleton.get_bone_count():
		var path := NodePath("%s:%s" % [skeleton_path, skeleton.get_bone_name(i)])
		if skeleton.get_bone_name(i) == root_bone:
			var pt := anim.add_track(Animation.TYPE_POSITION_3D)
			anim.track_set_path(pt, path)
			anim.position_track_insert_key(pt, 0.0, _local[i].origin)
		var rt := anim.add_track(Animation.TYPE_ROTATION_3D)
		anim.track_set_path(rt, path)
		anim.rotation_track_insert_key(rt, 0.0, _local[i].basis.get_rotation_quaternion())
	return anim


func _rotate_global(bone: int, rot: Basis) -> void:
	# Rotation exprimée dans le repère du modèle, ramenée dans celui du parent de l'os
	var p := skeleton.get_bone_parent(bone)
	var parent_basis := (bone_global(p).basis if p >= 0 else to_model.basis).orthonormalized()
	var g := bone_global(bone).basis.orthonormalized()
	_local[bone].basis = parent_basis.inverse() * (rot * g)


## Plus petite rotation qui amène `from` sur `to` (vecteurs unitaires).
static func _arc(from: Vector3, to: Vector3) -> Basis:
	var axis := from.cross(to)
	if axis.length() < 0.00001:
		return Basis.IDENTITY if from.dot(to) > 0.0 else Basis(from.cross(Vector3.UP if absf(from.y) < 0.9 else Vector3.RIGHT).normalized(), PI)
	return Basis(axis.normalized(), from.angle_to(to))
