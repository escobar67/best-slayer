extends SkeletonModifier3D
## Chaîne du Contremaître mort qui retombe et se couche sur le sol comme une vraie chaîne (retour de Juan David du
## 2026-12-11 : « la chaîne passe à travers le sol… j'aimerais qu'elle ait une vraie physique »). Le plan de collision
## de SpringBoneSimulator3D ne la retenait pas : ce modificateur prend la main sur les os de la chaîne à la mort.
##
## Méthode : corde de Verlet (une particule par articulation, du poing au bout du crochet), gravité, longueurs de
## maillons fixes, sol plat à `ground_y` (+ rayon) avec frottement : posée au sol, la chaîne glisse peu et s'arrête.
## Le premier point suit le poing animé (clip `death`) ; chaque os est ensuite tourné vers le point suivant.
## Ajouté en dernier sous le squelette : il passe après la chaîne vivante et le grappin, qu'il remplace.
##
## Usage (boss_shatter.gd, bloc `chain_ground` de bosses.json) :
##   ChaineAuSol.install(squelette, ["chaine_1", ..., "crochet"], cfg, sol_y)

## Os de la chaîne, du poing vers le crochet.
var bones: PackedInt32Array = PackedInt32Array()
## Hauteur du sol (monde, m).
var ground_y := 0.0
var _cfg: Dictionary = {}
var _p: PackedVector3Array = PackedVector3Array()      # positions (monde) des articulations + bout
var _prev: PackedVector3Array = PackedVector3Array()
var _len: PackedFloat32Array = PackedFloat32Array()    # longueurs des maillons (monde)
var _ready_sim := false


## Installe le modificateur sur `sk` pour les os nommés `names` ; renvoie null s'il en manque un.
static func install(sk: Skeleton3D, names: Array, cfg: Dictionary, p_ground_y: float) -> SkeletonModifier3D:
	if sk == null or names.size() < 2:
		return null
	var ids := PackedInt32Array()
	for n: Variant in names:
		var b := sk.find_bone(str(n))
		if b < 0:
			return null
		ids.append(b)
	var node: SkeletonModifier3D = load("res://src/vfx/chaine_au_sol.gd").new()
	node.name = "ChaineAuSol"
	node.set("bones", ids)
	node.set("ground_y", p_ground_y)
	node.set("_cfg", cfg)
	sk.add_child(node)
	return node


## Positions (monde) des articulations simulées et du bout du crochet : tests et mesures.
func joint_positions() -> PackedVector3Array:
	return _p


func _start(sk: Skeleton3D) -> void:
	var xf := sk.global_transform
	var pts := PackedVector3Array()
	for b in bones:
		pts.append(xf * sk.get_bone_global_pose(b).origin)
	var last := sk.get_bone_global_pose(bones[bones.size() - 1])
	pts.append(xf * (last.origin + last.basis.y.normalized() * float(_cfg.get("end_length", 0.3))))
	start_from(pts)


## Démarre la corde depuis ces articulations (monde) au repos ; les longueurs de maillons sont figées. Tests.
func start_from(points: PackedVector3Array, cfg: Dictionary = {}) -> void:
	if not cfg.is_empty():
		_cfg = cfg
	_p = points.duplicate()
	_prev = _p.duplicate()
	_len.clear()
	for i in _p.size() - 1:
		_len.append(maxf(_p[i].distance_to(_p[i + 1]), 0.001))
	_ready_sim = true


## Un pas de la corde : Verlet, puis contraintes (poing, longueurs, sol). Public pour les tests (pas fixe).
func step(hand: Vector3, delta: float) -> void:
	if _p.is_empty() or delta <= 0.0:
		return
	var g := Vector3.DOWN * float(_cfg.get("gravity", 12.0))
	var damp := clampf(float(_cfg.get("drag", 0.5)) * delta * 4.0, 0.0, 0.5)
	var floor_y := ground_y + float(_cfg.get("radius", 0.06))
	var friction := clampf(float(_cfg.get("friction", 0.6)), 0.0, 1.0)
	for i in range(1, _p.size()):
		var v := (_p[i] - _prev[i]) * (1.0 - damp)
		_prev[i] = _p[i]
		_p[i] += v + g * delta * delta
	_p[0] = hand
	_prev[0] = hand
	for it in int(_cfg.get("iterations", 10)):
		for i in _p.size() - 1:
			var d := _p[i + 1] - _p[i]
			var l := maxf(d.length(), 0.0001)
			var corr := d * ((l - _len[i]) / l)
			if i == 0:
				_p[i + 1] -= corr
			else:
				_p[i] += corr * 0.5
				_p[i + 1] -= corr * 0.5
		for i in range(1, _p.size()):
			if _p[i].y < floor_y:
				_p[i].y = floor_y
				# Frottement au sol : la vitesse horizontale est presque annulée, la chaîne reste où elle tombe
				var pv := _prev[i]
				_prev[i] = Vector3(lerpf(pv.x, _p[i].x, friction), _p[i].y, lerpf(pv.z, _p[i].z, friction))


func _process_modification_with_delta(delta: float) -> void:
	var sk := get_skeleton()
	if sk == null or bones.is_empty():
		return
	if not _ready_sim:
		_start(sk)
	var xf := sk.global_transform
	step(xf * sk.get_bone_global_pose(bones[0]).origin, delta)
	var inv := xf.affine_inverse()
	# Poses voulues (repère du squelette), calculées avant d'en poser une : un os parent posé changerait la pose
	# globale relue de ses enfants
	var poses: Array[Transform3D] = []
	for i in bones.size():
		var cur := sk.get_bone_global_pose(bones[i])
		var from := cur.basis.y.normalized()
		var to := (inv * _p[i + 1] - inv * _p[i]).normalized()
		var basis := cur.basis
		if from.length() > 0.5 and to.length() > 0.5 and from.dot(to) < 0.9999:
			var axis := from.cross(to)
			if axis.length() < 0.0001:
				axis = from.cross(Vector3.RIGHT if absf(from.x) < 0.9 else Vector3.FORWARD)
			basis = Basis(axis.normalized(), from.angle_to(to)) * cur.basis
		poses.append(Transform3D(basis, inv * _p[i]))
	for i in bones.size():
		sk.set_bone_global_pose(bones[i], poses[i])
