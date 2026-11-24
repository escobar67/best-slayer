extends MeshInstance3D
## Traîne EN TUBE qui suit son parent (chantier « attaques AAA », 2026-11-24, Sévère d'abord) : un tube effilé
## reconstruit à chaque image à partir des dernières positions du parent, au lieu de traits plats posés au fil du
## trajet. Gros et chaud à la tête, fin et déchiré à la queue ; il s'amincit tout seul quand le parent ralentit
## (au repos il disparaît), sans que l'appelant ait à suivre ses phases.
## Coût borné : `points` × `SIDES` sommets (au plus 16 × 6), un seul nœud, aucun nœud créé par image.
## Présentation seulement (ADR-0005) : lit la position de son parent, n'écrit rien dans la simulation.
## UV.x : 0 = tête → 1 = queue ; UV.y : tour de la section (convention du shader fx_fire_volume).
##
## Exemple :
##   var trail := FxTrail.make(material, 0.22, 12)
##   croissant.add_child(trail)          # suit le croissant
##   trail.expire(0.3)                    # ou : s'arrête de suivre, se résorbe puis se libère

const SIDES := 6
const MAX_POINTS := 16

## Nombre de points mémorisés (longueur de la traîne = `points` × `step_s` secondes de trajet).
var points := 12
## Intervalle entre deux points mémorisés (s).
var step_s := 0.02
## Rayon à la tête (m), à pleine vitesse.
var radius := 0.2
## Vitesse (m/s) à partir de laquelle la traîne a toute sa largeur ; en dessous elle s'amincit.
var full_speed := 7.0
## Décalage depuis le parent, dans le repère du monde (ex. hauteur de hanche pour un héros).
var offset := Vector3.ZERO
## Faux : la traîne se replie (elle continue de suivre), par exemple quand l'objet tourne sur place.
var active := true

var _pts := PackedVector3Array()
var _timer := 0.0
var _speed := 0.0
var _last := Vector3.INF
var _expire_left := -1.0
var _fade := 1.0
var _gate := 1.0
var _arrays := []
var _mesh := ArrayMesh.new()


## Fabrique une traîne prête à être ajoutée sous le nœud à suivre.
static func make(material: Material, head_radius: float, point_count := 12, speed_full := 7.0) -> MeshInstance3D:
	var t: MeshInstance3D = load("res://src/vfx/aaa/fx_trail.gd").new()
	t.material_override = material
	t.radius = head_radius
	t.points = clampi(point_count, 3, MAX_POINTS)
	t.full_speed = speed_full
	return t


func _ready() -> void:
	top_level = true
	global_transform = Transform3D.IDENTITY
	cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	extra_cull_margin = 8.0
	mesh = _mesh
	_arrays.resize(Mesh.ARRAY_MAX)
	var uvs := PackedVector2Array()
	var idx := PackedInt32Array()
	for i in points:
		for k in SIDES + 1:
			uvs.append(Vector2(float(i) / float(points - 1), float(k) / SIDES))
	for i in points - 1:
		for k in SIDES:
			var a0 := i * (SIDES + 1) + k
			var b0 := a0 + SIDES + 1
			idx.append_array([a0, b0, b0 + 1, a0, b0 + 1, a0 + 1])
	_arrays[Mesh.ARRAY_TEX_UV] = uvs
	_arrays[Mesh.ARRAY_INDEX] = idx


## Arrête de suivre le parent : la traîne se résorbe en `after` secondes puis se libère (elle quitte son parent
## pour finir sa course dans la scène).
func expire(after := 0.25) -> void:
	_expire_left = maxf(after, 0.01)
	var host := get_parent()
	var scene := host.get_tree().current_scene if host != null and host.is_inside_tree() else null
	if scene != null and host != scene:
		var keep := _pts.duplicate()
		host.remove_child(self)
		scene.add_child(self)
		_pts = keep


## Nombre de sommets du tube (tests, diagnostic).
func vertex_count() -> int:
	var v: Variant = _arrays[Mesh.ARRAY_VERTEX] if _arrays.size() > Mesh.ARRAY_VERTEX else null
	return (v as PackedVector3Array).size() if v is PackedVector3Array else 0


func _process(delta: float) -> void:
	var following := _expire_left < 0.0
	if following:
		var parent := get_parent() as Node3D
		if parent == null:
			return
		sample(parent.global_position + offset, delta)
	else:
		_expire_left -= delta
		_fade = clampf(_fade - delta / maxf(_expire_left + delta, 0.01), 0.0, 1.0)
		if _expire_left <= 0.0:
			queue_free()
			return
		# La queue rattrape la tête : la traîne se résorbe vers son dernier point
		if not _pts.is_empty():
			sample(_pts[0], delta)
	_rebuild()


## Ajoute la position `head` (monde) au bout de `delta` secondes. Public pour les tests.
func sample(head: Vector3, delta: float) -> void:
	if _pts.is_empty():
		for i in points:
			_pts.append(head)
		_last = head
	if delta > 0.0:
		var v := head.distance_to(_last) / delta
		_speed = lerpf(_speed, v, clampf(delta * 18.0, 0.0, 1.0))
	_last = head
	_timer += delta
	if _timer >= step_s:
		_timer = 0.0
		_pts.remove_at(_pts.size() - 1)
		_pts.insert(0, head)
	else:
		_pts[0] = head


func _rebuild() -> void:
	_gate = move_toward(_gate, 1.0 if active else 0.0, get_process_delta_time() * 8.0)
	var width := clampf(_speed / maxf(full_speed, 0.01), 0.0, 1.0) * _fade * _gate
	visible = width > 0.03
	if not visible or _pts.size() < 2:
		return
	var verts := PackedVector3Array()
	var normals := PackedVector3Array()
	verts.resize(points * (SIDES + 1))
	normals.resize(verts.size())
	var up_ref := Vector3.UP
	for i in points:
		var prev := _pts[maxi(i - 1, 0)]
		var next := _pts[mini(i + 1, points - 1)]
		var tangent := prev - next
		if tangent.length_squared() < 0.000001:
			tangent = Vector3.FORWARD
		tangent = tangent.normalized()
		if absf(tangent.dot(up_ref)) > 0.95:
			up_ref = Vector3.RIGHT
		var side := tangent.cross(up_ref).normalized()
		var up := side.cross(tangent).normalized()
		var u := float(i) / float(points - 1)
		# Tête arrondie, gros corps puis queue effilée
		var r := radius * width * sqrt(clampf(u * 6.0 + 0.35, 0.0, 1.0)) * pow(1.0 - u, 0.8)
		for k in SIDES + 1:
			var phi := TAU * float(k) / SIDES
			var n := side * cos(phi) + up * sin(phi)
			verts[i * (SIDES + 1) + k] = _pts[i] + n * r
			normals[i * (SIDES + 1) + k] = n
	_arrays[Mesh.ARRAY_VERTEX] = verts
	_arrays[Mesh.ARRAY_NORMAL] = normals
	_mesh.clear_surfaces()
	_mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, _arrays)
