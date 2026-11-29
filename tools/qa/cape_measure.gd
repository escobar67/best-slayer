extends RefCounted
## Mesures de la cape vivante du Fantassin (2026-11-27) : sommets de la cape déformés sur le processeur (même calcul
## que le rendu : somme des poids × pose d'os × matrice de liaison), pénétration dans le corps et dans les lames
## dorsales, écart des articulations au repos. Observations seulement : les seuils sont dans les tests.
## Partagé par `tools/qa/mesure_cape_fantassin.gd` et `tests/unit/player/fantassin_cape_test.gd`.
##
## Pour le corps, une grille de sommets repère les points suspects, puis les faces animées confirment le contact.
## Pour les lames, des colonnes de 1,5 cm vérifient que la cape reste entre le dos et les lames.

const CELL := 0.015
const BODY_CELL := 0.02
## Hauteur (m, repère du modèle au repos) sous laquelle la cape est libre (racine des chaînes à 0,92 m + marge)
const FREE_BELOW := 0.97
## Os dont les sommets comptent comme « corps » (bras, mains et tête exclus : ils passent légitimement sur les côtés)
const BODY_BONES := ["Hips", "Spine", "Spine1", "Spine2", "UpLeg", "Leg", "Foot", "ToeBase"]

var model: Node3D
var sk: Skeleton3D
var cape: MeshInstance3D
var lames: MeshInstance3D
var _meshes := {}      # MeshInstance3D -> {v, b, w, bind_bone, bind_pose, keep}
var _back_rest: Vector3
var _up_rest: Vector3
var _lames_v := PackedVector3Array()
var _free := PackedInt32Array()
var _lam_cols := {}
var _lam_back: Vector3
var _lam_up: Vector3
var _lam_lat: Vector3
var _lam_rel := Transform3D()   # lames par rapport à Spine2 (rigides)
var _spine2 := -1


func _init(p_model: Node3D) -> void:
	model = p_model
	sk = model.find_child("Skeleton3D", true, false) as Skeleton3D
	cape = model.find_child("Cape", true, false) as MeshInstance3D
	lames = model.find_child("Lames", true, false) as MeshInstance3D
	# Gilet exclu : la partie haute de la cape lui est collée par construction (même peau rigide du dos, contrôlée
	# dans Blender au rayon : `v27_cape.py > _stats`) et ses faces intérieures faussent le test par normale
	for n in ["Cape", "Fantassin", "Equipement", "Vetements"]:
		var mi := model.find_child(n, true, false) as MeshInstance3D
		if mi != null:
			_meshes[mi] = _prepare(mi, n != "Cape")
	# Partie LIBRE de la cape (simulée) : sommets sous la racine des chaînes au repos ; la partie haute est rigide
	var rest_pts := skinned(cape)
	var keep := PackedInt32Array()
	var all: PackedInt32Array = _meshes[cape].keep
	for k in rest_pts.size():
		if (model.global_transform.affine_inverse() * rest_pts[k]).y < FREE_BELOW:
			keep.append(all[k])
	_free = keep
	if lames != null:
		_lames_v = lames.mesh.surface_get_arrays(0)[Mesh.ARRAY_VERTEX]
	var foot := sk.get_bone_global_rest(sk.find_bone("mixamorig_LeftFoot")).origin
	var toe := sk.get_bone_global_rest(sk.find_bone("mixamorig_LeftToeBase")).origin
	var hips := sk.get_bone_global_rest(sk.find_bone("mixamorig_Hips")).origin
	var head := sk.get_bone_global_rest(sk.find_bone("mixamorig_Head")).origin
	_up_rest = (head - hips).normalized()
	_back_rest = foot - toe
	_back_rest = (_back_rest - _up_rest * _back_rest.dot(_up_rest)).normalized()
	if lames != null:
		_spine2 = sk.find_bone("mixamorig_Spine2")
		_lam_rel = (sk.global_transform * sk.get_bone_global_pose(_spine2)).affine_inverse() * lames.global_transform
		# Repère des lames, depuis le repos (modèle au repos à l'instanciation) : arrière, haut, côté
		var to_local := (lames.global_transform.affine_inverse().basis * sk.global_basis).orthonormalized()
		_lam_back = (to_local * _back_rest).normalized()
		_lam_up = (to_local * _up_rest).normalized()
		_lam_lat = _lam_up.cross(_lam_back).normalized()
		for v in _lames_v:
			var key := Vector2i(floori(v.dot(_lam_lat) / CELL), floori(v.dot(_lam_up) / CELL))
			if not _lam_cols.has(key) or v.dot(_lam_back) < float(_lam_cols[key]):
				_lam_cols[key] = v.dot(_lam_back)   # face des lames tournée vers le dos


func _prepare(mi: MeshInstance3D, filter: bool) -> Dictionary:
	var verts := PackedVector3Array()
	var norms := PackedVector3Array()
	var bones := PackedInt32Array()
	var weights := PackedFloat32Array()
	var triangles: Array[Vector3i] = []
	for s in mi.mesh.get_surface_count():
		var a := mi.mesh.surface_get_arrays(s)
		var offset := verts.size()
		verts.append_array(a[Mesh.ARRAY_VERTEX])
		norms.append_array(a[Mesh.ARRAY_NORMAL])
		bones.append_array(a[Mesh.ARRAY_BONES])
		weights.append_array(a[Mesh.ARRAY_WEIGHTS])
		if filter and mi.mesh.surface_get_primitive_type(s) == Mesh.PRIMITIVE_TRIANGLES:
			var indices: PackedInt32Array = a[Mesh.ARRAY_INDEX] if a[Mesh.ARRAY_INDEX] != null else PackedInt32Array()
			var count := indices.size() if not indices.is_empty() else verts.size() - offset
			for k in range(0, count - 2, 3):
				var face := Vector3i(k, k + 1, k + 2) if indices.is_empty() \
					else Vector3i(indices[k], indices[k + 1], indices[k + 2])
				triangles.append(face + Vector3i.ONE * offset)
	var per := bones.size() / maxi(verts.size(), 1)
	var skin := mi.skin
	var bind_bone := PackedInt32Array()
	var bind_pose: Array[Transform3D] = []
	for i in skin.get_bind_count():
		var b := skin.get_bind_bone(i)
		if b < 0:
			b = sk.find_bone(skin.get_bind_name(i))
		bind_bone.append(b)
		bind_pose.append(skin.get_bind_pose(i))
	var keep := PackedInt32Array()
	for i in verts.size():
		if not filter:
			keep.append(i)
			continue
		var best := 0
		for k in per:
			if weights[i * per + k] > weights[i * per + best]:
				best = k
		var name := sk.get_bone_name(bind_bone[bones[i * per + best]])
		for tag: String in BODY_BONES:
			if name.ends_with(tag) and not name.contains("Hand"):
				keep.append(i)
				break
	var neighbors: Array[Array] = []
	if filter:
		var compact := PackedInt32Array()
		compact.resize(verts.size())
		compact.fill(-1)
		for i in keep.size():
			compact[keep[i]] = i
			neighbors.append([])
		for tri: Vector3i in triangles:
			var face := Vector3i(compact[tri.x], compact[tri.y], compact[tri.z])
			if mini(face.x, mini(face.y, face.z)) < 0:
				continue
			neighbors[face.x].append(face)
			neighbors[face.y].append(face)
			neighbors[face.z].append(face)
	return {"v": verts, "n": norms, "b": bones, "w": weights, "per": per, "bind_bone": bind_bone,
		"bind_pose": bind_pose, "keep": keep, "neighbors": neighbors}


## Sommets déformés (monde) d'un maillage skinné, pour les index `keep`.
func skinned(mi: MeshInstance3D) -> PackedVector3Array:
	return _skin(mi, false)[0]


## [positions, normales] déformées (monde). (Les tableaux « Packed » passent par copie : on les renvoie.)
func skinned_with_normals(mi: MeshInstance3D) -> Array:
	return _skin(mi, true)


func _skin(mi: MeshInstance3D, want_n: bool) -> Array:
	var d: Dictionary = _meshes[mi]
	var mats: Array[Transform3D] = []
	var bb: PackedInt32Array = d.bind_bone
	var bp: Array[Transform3D] = d.bind_pose
	var g := sk.global_transform
	for i in bb.size():
		mats.append(g * sk.get_bone_global_pose(bb[i]) * bp[i])
	var out := PackedVector3Array()
	var v: PackedVector3Array = d.v
	var nv: PackedVector3Array = d.n
	var b: PackedInt32Array = d.b
	var w: PackedFloat32Array = d.w
	var per: int = d.per
	var nout := PackedVector3Array()
	for i: int in d.keep:
		var p := Vector3.ZERO
		var n := Vector3.ZERO
		for k in per:
			var wk := w[i * per + k]
			if wk > 0.0:
				var m := mats[b[i * per + k]]
				p += (m * v[i]) * wk
				if want_n:
					n += (m.basis * nv[i]) * wk
		out.append(p)
		if want_n:
			nout.append(n.normalized())
	return [out, nout]


func cape_vertices() -> PackedVector3Array:
	return skinned(cape)


## Sommets de la partie libre (simulée) de la cape.
func free_vertices() -> PackedVector3Array:
	var d: Dictionary = _meshes[cape]
	var saved: PackedInt32Array = d.keep
	d.keep = _free
	var out := skinned(cape)
	d.keep = saved
	return out


## Pénétrations à l'instant : {"corps_n", "corps_max_cm", "lames_n", "lames_max_cm", "nan"}.
## Corps : une projection sous le plan du sommet voisin déclenche un rayon vers l'extérieur. La première face
## animée rencontrée doit être une sortie à plus de `tol` ; un plan prolongé au-delà de ses faces ne compte pas.
## Lames : la cape doit rester côté dos ; colonnes de 1,5 cm dans le repère des lames (rigides sur Spine2).
## `points` : points à tester à la place des sommets de la cape (contrôle de la mesure).
func penetration(tol := 0.005, points := PackedVector3Array()) -> Dictionary:
	var grid := {}
	var bn := PackedVector3Array()
	var bp := PackedVector3Array()
	var adjacent: Array = []
	for mi: MeshInstance3D in _meshes:
		if mi == cape:
			continue
		var pn := skinned_with_normals(mi)
		for faces: Array in _meshes[mi].neighbors:
			adjacent.append([Vector3i.ONE * bp.size(), faces])
		bp.append_array(pn[0])
		bn.append_array(pn[1])
	for i in bp.size():
		var key := Vector3i((bp[i] / BODY_CELL).floor())
		if not grid.has(key):
			grid[key] = []   # Array (par référence) : un PackedInt32Array serait copié à chaque append
		(grid[key] as Array).append(i)
	var res := {"corps_n": 0, "corps_max_cm": 0.0, "lames_n": 0, "lames_max_cm": 0.0, "nan": false}
	var cape_pts := free_vertices() if points.is_empty() else points
	for p in cape_pts:
		if not p.is_finite():
			res.nan = true
			continue
		var c := Vector3i((p / BODY_CELL).floor())
		var best := -1
		var bd := INF
		var nearby: Array[int] = []
		for dx in range(-1, 2):
			for dy in range(-1, 2):
				for dz in range(-1, 2):
					var key := c + Vector3i(dx, dy, dz)
					if grid.has(key):
						for i: int in grid[key]:
							nearby.append(i)
							var d2 := p.distance_squared_to(bp[i])
							if d2 < bd:
								bd = d2
								best = i
		if best >= 0:
			var depth := -(p - bp[best]).dot(bn[best])
			if depth > tol:
				var surface := _surface_depth(p, bn[best], nearby, adjacent, bp, bn)
				if surface > tol:
					res.corps_n += 1
					res.corps_max_cm = maxf(res.corps_max_cm, surface * 100.0)
	if lames != null and not _lam_cols.is_empty():
		var inv := (sk.global_transform * sk.get_bone_global_pose(_spine2) * _lam_rel).affine_inverse()
		for p in (cape_vertices() if points.is_empty() else points):   # toute la cape : le haut passe sous les lames
			var q := inv * p
			var key := Vector2i(floori(q.dot(_lam_lat) / CELL), floori(q.dot(_lam_up) / CELL))
			if _lam_cols.has(key):
				var pen := q.dot(_lam_back) - float(_lam_cols[key])
				if pen > tol:
					res.lames_n += 1
					res.lames_max_cm = maxf(res.lames_max_cm, pen * 100.0)
	return res


static func _surface_depth(point: Vector3, direction: Vector3, nearby: Array[int], adjacent: Array,
		vertices: PackedVector3Array, normals: PackedVector3Array) -> float:
	var seen := {}
	var nearest := 3.0 * BODY_CELL
	var exiting := false
	for i: int in nearby:
		var entry: Array = adjacent[i]
		for local: Vector3i in entry[1]:
			var face: Vector3i = local + entry[0]
			if seen.has(face):
				continue
			seen[face] = true
			var a := vertices[face.x]
			var b := vertices[face.y]
			var c := vertices[face.z]
			var hit: Variant = Geometry3D.ray_intersects_triangle(point, direction, a, b, c)
			if hit == null:
				continue
			var distance := point.distance_to(hit)
			if distance >= nearest:
				continue
			nearest = distance
			var normal := (b - a).cross(c - a)
			if normal.dot(normals[face.x] + normals[face.y] + normals[face.z]) < 0.0:
				normal = -normal
			exiting = normal.dot(direction) > 0.0
	return nearest if exiting else 0.0


## Écart des articulations de la cape à leur position de repos par rapport au bassin animé (m) : ce que la
## simulation ajoute à l'animation.
func joint_offsets(sim: SpringBoneSimulator3D) -> PackedFloat32Array:
	var out := PackedFloat32Array()
	var hips := sk.find_bone("mixamorig_Hips")
	var hips_pose := sk.get_bone_global_pose(hips)
	var hips_rest := sk.get_bone_global_rest(hips)
	for i in sim.setting_count:
		for j in sim.get_joint_count(i):
			var b := sim.get_joint_bone(i, j)
			if b < 0:
				continue
			var now := sk.get_bone_global_pose(b).origin
			var rest := hips_pose * (hips_rest.affine_inverse() * sk.get_bone_global_rest(b).origin)
			out.append(now.distance_to(rest))
	return out


## Angle (°) de la chaîne du milieu par rapport à la verticale, vers l'arrière du héros (+) ou vers ses jambes (-),
## et angle latéral : racine -> dernière articulation.
func chain_angles(sim: SpringBoneSimulator3D, chain := 1) -> Vector2:
	var n := sim.get_joint_count(chain)
	var a := sk.global_transform * sk.get_bone_global_pose(sim.get_joint_bone(chain, 0)).origin
	var b := sk.global_transform * sk.get_bone_global_pose(sim.get_joint_bone(chain, n - 1)).origin
	var basis := sk.global_basis.orthonormalized()
	var back := (basis * _back_rest)
	back.y = 0.0
	back = back.normalized()
	var lat := Vector3.UP.cross(back).normalized()
	var d := b - a
	return Vector2(rad_to_deg(atan2(d.dot(back), -d.y)), rad_to_deg(atan2(d.dot(lat), -d.y)))


## Points du corps enfoncés de `depth` m sous leur surface (contrôle de la mesure) : un sur `step`.
func body_points_inside(depth: float, step := 25) -> PackedVector3Array:
	var out := PackedVector3Array()
	for mi: MeshInstance3D in _meshes:
		if mi == cape:
			continue
		var pn := skinned_with_normals(mi)
		var ps: PackedVector3Array = pn[0]
		var ns: PackedVector3Array = pn[1]
		for i in range(0, ps.size(), step):
			out.append(ps[i] - ns[i] * depth)
	return out
