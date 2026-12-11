extends SkeletonModifier3D
## Grappin du Contremaître lancé avec la chaîne de son propre modèle (retour de Juan David, 2026-12-10 : « son modèle
## 3D a un grappin. Faut que ce soit lui qui le lance, pas un grappin que tu crées en plus [...] Tu peux démultiplier
## les chaînes sur l'animation pour atteindre son ennemi »).
##
## Méthode : après l'animation et la chaîne vivante, ce modificateur aligne les os `chaine_1` → `chaine_4` du GLB
## (enfants de la main gauche) sur la droite main → crochet, et pose l'os `crochet` au point visé. Le vide entre le
## dernier maillon et le crochet est comblé par des copies d'un maillon du modèle (triangles de l'os `link_bone`,
## extraits une fois du maillage skinné) : la chaîne se démultiplie au lieu de s'étirer. Pendant le lancer, la
## simulation de `chaine_vivante.gd` est suspendue ; au retour, elle reprend depuis le repos.
##
## Présentation seulement (ADR-0005) : le point visé vient de `contremaitre.gd` (trajet du crochet, calculé par la
## logique de combat) ; rien ici ne lit ni n'écrit l'état de partie. Réglages : `bosses.json > contremaitre >
## grappin_chaine` (section absente ou `enabled` faux = ancien grappin primitif).

## Copies de maillon au plus (une chaîne de 14 m au pas du modèle en demande une soixantaine).
const MAX_LINKS := 96

## Maillons copiés entre le dernier os de la chaîne et le crochet (visible pendant un lancer).
var links: MultiMeshInstance3D

var _cfg := {}
var _chain := PackedInt32Array()   # chaine_1 … chaine_n, puis le crochet en dernier
var _offsets := PackedFloat32Array()  # distance au repos de chaque os depuis chaine_1, le long de la chaîne
var _rest_basis: Array[Basis] = []
var _rest_dir := Vector3.DOWN
var _pitch := 0.27
var _link_index := 0
var _target := Vector3.ZERO
var _active := false
var _spring: SkeletonModifier3D
# Images à attendre avant de relancer la chaîne vivante (elle repart de la pose animée, pas de la chaîne tendue)
var _wake_in := 0


## Installe le grappin sur `model` (GLB du robot). `spring` = simulateur de la chaîne vivante à suspendre pendant un
## lancer (ou null). Renvoie le nœud ajouté, ou null si les os manquent ou si les réglages le coupent.
static func install(model: Node, cfg: Dictionary, spring: SkeletonModifier3D = null) -> Node:
	if model == null or cfg.is_empty() or not bool(cfg.get("enabled", true)):
		return null
	var sk := model.find_child("Skeleton3D", true, false) as Skeleton3D
	if sk == null:
		return null
	var names: Array = cfg.get("bones", [])
	if names.size() < 2:
		return null
	for n: Variant in names:
		if sk.find_bone(str(n)) < 0:
			return null
	var existing := sk.get_node_or_null("GrappinChaine")
	if existing != null:
		return existing
	var node: SkeletonModifier3D = load("res://src/gameplay/bosses/grappin_chaine.gd").new()
	node.name = "GrappinChaine"
	sk.add_child(node)  # après le simulateur de la chaîne : passe en dernier
	node.call("_build", sk, cfg, spring)
	return node


## Grappin de la chaîne installé sous `root` (boss ou modèle), ou null.
static func find(root: Node) -> Node:
	return root.find_child("GrappinChaine", true, false) if root != null else null


func _build(sk: Skeleton3D, cfg: Dictionary, spring: SkeletonModifier3D) -> void:
	_cfg = cfg
	_spring = spring
	var names: Array = cfg.get("bones", [])
	var start := sk.get_bone_global_rest(sk.find_bone(str(names[0]))).origin
	for n: Variant in names:
		var b := sk.find_bone(str(n))
		_chain.append(b)
		var gr := sk.get_bone_global_rest(b)
		_offsets.append(gr.origin.distance_to(start))
		_rest_basis.append(gr.basis)
	var second := sk.get_bone_global_rest(_chain[1]).origin
	_rest_dir = (second - start).normalized()
	_pitch = maxf(second.distance_to(start), 0.05)
	var link_name := str(cfg.get("link_bone", names[mini(2, names.size() - 2)]))
	_link_index = maxi(names.find(link_name), 0)
	links = MultiMeshInstance3D.new()
	links.name = "MaillonsDuGrappin"
	links.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.mesh = link_mesh(sk, sk.find_bone(link_name))
	mm.instance_count = MAX_LINKS
	mm.visible_instance_count = 0
	links.multimesh = mm
	sk.add_child(links)


## Lance (ou tient) le crochet au point `world` (repère du monde). Appelé à chaque image du grappin.
func reach(world: Vector3) -> void:
	var sk := get_skeleton()
	if sk == null:
		return
	_target = sk.global_transform.affine_inverse() * world
	if not _active:
		_active = true
		_wake_in = 0
		if _spring != null:
			_spring.active = false


## Ramène la chaîne au poing : les maillons copiés disparaissent et la chaîne vivante reprend au repos.
func retract() -> void:
	if not _active:
		return
	_active = false
	if links != null and links.multimesh != null:
		links.multimesh.visible_instance_count = 0
	# La simulation reprend deux images plus tard, depuis la pose animée : relancée tout de suite, elle partirait de
	# la chaîne tendue à 14 m et mettrait des secondes à revenir (os mous)
	_wake_in = 2


## Vrai pendant un lancer.
func is_thrown() -> bool:
	return _active


## Position (monde) du poing, d'où part la chaîne.
func hand_world() -> Vector3:
	var sk := get_skeleton()
	if sk == null or _chain.is_empty():
		return Vector3.ZERO
	return sk.global_transform * sk.get_bone_global_pose(_chain[0]).origin


## Nombre de maillons copiés visibles (0 hors lancer) : tests et mesures.
func extra_links() -> int:
	return links.multimesh.visible_instance_count if links != null and links.multimesh != null else 0


func _process_modification_with_delta(_delta: float) -> void:
	var sk := get_skeleton()
	if sk == null or _chain.size() < 2:
		return
	if not _active:
		if _wake_in > 0:
			_wake_in -= 1
			if _wake_in == 0 and _spring != null:
				_spring.active = true
				if _spring.has_method("reset"):
					_spring.call("reset")
		return
	var start := sk.get_bone_global_pose(_chain[0]).origin
	var span := _target - start
	var length := span.length()
	if length < 0.01:
		return
	var dir := span / length
	var turn := Basis(Quaternion(_rest_dir, dir))
	var last := _chain.size() - 1
	# Tête du crochet : avant le point visé de `hook_reach` (le crochet modélisé pend sous son os)
	var hook_at := maxf(length - float(_cfg.get("hook_reach", 0.3)), _offsets[last])
	for i in _chain.size():
		var along := hook_at if i == last else _offsets[i]
		sk.set_bone_global_pose(_chain[i], Transform3D(turn * _rest_basis[i], start + dir * along))
	# Maillons copiés entre le dernier os de chaîne et le crochet, au pas des maillons du modèle
	var from := _offsets[last - 1]
	var count := clampi(int((hook_at - from) / _pitch) - 1, 0, MAX_LINKS)
	var mm := links.multimesh
	var link_basis := turn * _rest_basis[_link_index]
	var twist := Basis(dir, PI * 0.5) if bool(_cfg.get("twist", false)) else Basis.IDENTITY
	for k in count:
		var b := link_basis if k % 2 == 0 else twist * link_basis
		mm.set_instance_transform(k, Transform3D(b, start + dir * (from + _pitch * float(k + 1))))
	mm.visible_instance_count = count


## Maillon du modèle : triangles dont les trois sommets suivent surtout l'os `bone`, ramenés dans le repère de cet
## os (pose de liaison de la peau). Même matériau que le modèle. Mis en cache par maillage source.
static func link_mesh(sk: Skeleton3D, bone: int) -> ArrayMesh:
	var out := ArrayMesh.new()
	for mi: Node in sk.find_children("*", "MeshInstance3D", true, false):
		var inst := mi as MeshInstance3D
		var src := inst.mesh as ArrayMesh
		if src == null or inst.skin == null:
			continue
		var bind := -1
		for j in inst.skin.get_bind_count():
			var by_bone := inst.skin.get_bind_bone(j)
			if by_bone == bone or (by_bone < 0 and sk.find_bone(inst.skin.get_bind_name(j)) == bone):
				bind = j
		if bind < 0:
			continue
		var to_bone := inst.skin.get_bind_pose(bind)
		for s in src.get_surface_count():
			var arrays := src.surface_get_arrays(s)
			var piece := _extract(arrays, bind, to_bone)
			if piece.is_empty():
				continue
			out.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, piece)
			out.surface_set_material(out.get_surface_count() - 1, inst.get_active_material(s))
	return out


static func _extract(arrays: Array, bind: int, to_bone: Transform3D) -> Array:
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	var uvs: PackedVector2Array = arrays[Mesh.ARRAY_TEX_UV]
	var index: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
	var bones: PackedInt32Array = arrays[Mesh.ARRAY_BONES]
	var weights: PackedFloat32Array = arrays[Mesh.ARRAY_WEIGHTS]
	if verts.is_empty() or bones.is_empty() or weights.is_empty():
		return []
	var per := bones.size() / verts.size()
	var mine := PackedByteArray()
	mine.resize(verts.size())
	for v in verts.size():
		var best := -1
		var best_w := 0.0
		for k in per:
			if weights[v * per + k] > best_w:
				best_w = weights[v * per + k]
				best = bones[v * per + k]
		mine[v] = 1 if best == bind and best_w > 0.5 else 0
	var remap := {}
	var ov := PackedVector3Array()
	var on := PackedVector3Array()
	var ou := PackedVector2Array()
	var oi := PackedInt32Array()
	var tri_count := index.size() / 3 if not index.is_empty() else verts.size() / 3
	for t in tri_count:
		var ids := [index[t * 3], index[t * 3 + 1], index[t * 3 + 2]] if not index.is_empty() else [t * 3, t * 3 + 1, t * 3 + 2]
		if mine[ids[0]] == 0 or mine[ids[1]] == 0 or mine[ids[2]] == 0:
			continue
		for id: int in ids:
			if not remap.has(id):
				remap[id] = ov.size()
				ov.append(to_bone * verts[id])
				if not normals.is_empty():
					on.append((to_bone.basis * normals[id]).normalized())
				if not uvs.is_empty():
					ou.append(uvs[id])
			oi.append(int(remap[id]))
	if oi.is_empty():
		return []
	var piece := []
	piece.resize(Mesh.ARRAY_MAX)
	piece[Mesh.ARRAY_VERTEX] = ov
	if not on.is_empty():
		piece[Mesh.ARRAY_NORMAL] = on
	if not ou.is_empty():
		piece[Mesh.ARRAY_TEX_UV] = ou
	piece[Mesh.ARRAY_INDEX] = oi
	return piece
