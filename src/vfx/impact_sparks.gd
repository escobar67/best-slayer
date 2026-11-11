extends MeshInstance3D
## Gerbe d'étincelles à l'impact d'un coup : traits chauds éjectés dans le sens du coup, qui retombent et s'éteignent.
## Une seule géométrie par gerbe, redessinée à chaque image. Purement visuel : la dispersion vient d'un hachage,
## jamais d'un flux de hasard (ADR-0007).
##
## Exemple :
##   ImpactSparks.spawn(get_parent(), point, direction, Color("#FFE9C4"), 8)

const GRAVITY := 16.0
const DRAG := 3.5

static var _material: StandardMaterial3D
static var _burst := 0

var _pos := PackedVector3Array()
var _vel := PackedVector3Array()
var _life := PackedFloat32Array()
var _age := 0.0
var _max_life := 0.3
var _color := Color.WHITE
var _size := 1.0


static func spawn(parent: Node, pos: Vector3, dir: Vector3, color: Color, count := 8, speed := 7.0,
		life := 0.26, size := 1.0) -> MeshInstance3D:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return null
	var sparks: MeshInstance3D = (load("res://src/vfx/impact_sparks.gd") as GDScript).new()
	sparks._setup(pos, dir, color, count, speed, life, size)
	parent.add_child(sparks)
	return sparks


func _setup(pos: Vector3, dir: Vector3, color: Color, count: int, speed: float, life: float, size: float) -> void:
	_burst += 1
	var seed := _burst
	var fwd := dir.normalized() if dir.length() > 0.01 else Vector3.UP
	_color = color
	_size = size
	_max_life = life
	for i in count:
		# Cône large autour du sens du coup, relevé vers le haut pour rester lisible depuis la caméra
		var spread := Vector3(_h(seed, i, 0) * 2.0 - 1.0, lerpf(-0.2, 1.0, _h(seed, i, 1)), _h(seed, i, 2) * 2.0 - 1.0)
		var v := (fwd * 1.2 + spread * 0.9 + Vector3.UP * 0.5).normalized()
		_pos.append(pos)
		_vel.append(v * speed * lerpf(0.45, 1.0, _h(seed, i, 3)))
		_life.append(life * lerpf(0.6, 1.0, _h(seed, i, 4)))
	top_level = true
	mesh = ImmediateMesh.new()
	cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	material_override = _shared_material()



## Valeur pseudo-aléatoire stable dans [0, 1[ pour la gerbe `seed`, l'étincelle `i` et la composante `k`.
static func _h(seed: int, i: int, k: int) -> float:
	return fposmod(sin(float(seed * 131 + i * 17 + k * 7)) * 43758.5453, 1.0)


static func _shared_material() -> StandardMaterial3D:
	if _material == null:
		_material = StandardMaterial3D.new()
		_material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		_material.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		_material.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
		_material.vertex_color_use_as_albedo = true
		_material.cull_mode = BaseMaterial3D.CULL_DISABLED
	return _material


func _ready() -> void:
	global_transform = Transform3D.IDENTITY


func _process(delta: float) -> void:
	_age += delta
	if _age >= _max_life:
		queue_free()
		return
	var cam := get_viewport().get_camera_3d()
	var view := -cam.global_transform.basis.z if cam != null else Vector3.FORWARD
	var im := mesh as ImmediateMesh
	im.clear_surfaces()
	var drawn := false
	var damp := exp(-DRAG * delta)
	for i in _pos.size():
		if _age >= _life[i]:
			continue
		var v := _vel[i] * damp
		v.y -= GRAVITY * delta
		_vel[i] = v
		_pos[i] += v * delta
		var t := _age / _life[i]
		var speed := v.length()
		if speed < 0.01:
			continue
		var along := v / speed
		var side := along.cross(view)
		if side.length() < 0.01:
			side = along.cross(Vector3.UP)
		side = side.normalized() * 0.05 * _size * (1.0 - t * 0.6)
		var head := _pos[i]
		var tail := head - along * clampf(speed * 0.085, 0.12, 0.9) * _size
		var hot := Color(1.0, 1.0, 1.0, 1.0 - t).lerp(Color(_color, 1.0 - t), clampf(t * 1.6, 0.0, 1.0))
		var cold := Color(_color, 0.55 * (1.0 - t))
		if not drawn:
			im.surface_begin(Mesh.PRIMITIVE_TRIANGLES)
			drawn = true
		im.surface_set_color(hot)
		im.surface_add_vertex(head - side)
		im.surface_set_color(hot)
		im.surface_add_vertex(head + side)
		im.surface_set_color(cold)
		im.surface_add_vertex(tail)
	if drawn:
		im.surface_end()
