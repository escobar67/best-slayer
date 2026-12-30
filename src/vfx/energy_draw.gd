extends MeshInstance3D
## Énergie aspirée dans l'arme juste avant l'ultime (2026-12-30, idée 5 des réels, demandée par Juan David) : des filets
## partent d'une sphère autour du héros, s'enroulent et accélèrent jusqu'à l'arme, puis disparaissent dedans. En volume et
## décalés dans le temps : jamais des traits plats en étoile au sol (retirés le 2026-11-25). Aucune lampe (`hero_light.gd`).
## Rubans continus (sommets partagés : ni raccord ni coude), un seul appel de dessin. La durée est celle de la préparation existante : le coup part au même instant.
## Réglages : `feedback.json > energy_draw`.
##   EnergyDraw.spawn(parent, sword, Vector3(0, 0.8, 0), Color("#40F2D9"), 0.4)

const GameData := preload("res://src/core/game_data.gd")
const SHADER := preload("res://assets/shaders/fx_energy_draw.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")
## Segments d'un filet : assez pour que sa courbe soit lisse.
const SEGMENTS := 20
## Vitesse à laquelle le centre des filets rejoint l'arme (/s).
const FOLLOW := 7.0

static var _mat: ShaderMaterial

var _target: Node3D
var _offset := Vector3.ZERO
var _center := Vector3.ZERO
var _life := 0.4
var _t := 0.0
var _color := Color.WHITE
var _seeds: Array[PackedFloat32Array] = []   # [angle, hauteur (m), rayon (m), départ 0-1, largeur (m)]
var _swirl := 1.1
var _len_s := 0.06
var _mesh := ArrayMesh.new()
var _index := PackedInt32Array()


## Lance l'aspiration vers `target` (point `offset` dans son repère), pendant `life` s. `share` : part des filets, quand
## l'énergie se partage entre deux armes ; `phase` (rad) décale leurs départs. Null si coupée ou hors scène.
static func spawn(parent: Node, target: Node3D, offset: Vector3, color: Color, life: float, share := 1.0, phase := 0.0) -> Node3D:
	if parent == null or not parent.is_inside_tree() or target == null or not target.is_inside_tree() or life <= 0.05:
		return null
	var c: Dictionary = GameData.get_domain("feedback").get("energy_draw", {}) if GameData.get_state() != GameData.State.NOT_LOADED else {}
	if c.is_empty() or not bool(c.get("enabled", true)):
		return null
	var fb := parent.get_node_or_null("/root/Feedback")
	var quality := int(fb.call("fx_quality")) if fb != null and fb.has_method("fx_quality") else 2
	var count := maxi(1, roundi(float((c.get("count", [6, 10, 14]) as Array)[clampi(quality, 0, 2)]) * share))
	var node: MeshInstance3D = (load("res://src/vfx/energy_draw.gd") as GDScript).new()
	node.call("_setup", target, offset, color, life, count, c, phase)
	parent.add_child(node)
	return node


## Position d'un filet à l'avancée `k` (0 = départ, 1 = dans l'arme) : rayon qui se referme en accélérant, angle qui
## s'enroule, hauteur qui rejoint `to`. Pure.
static func path(center: Vector3, to: Vector3, seed: PackedFloat32Array, swirl: float, k: float) -> Vector3:
	var e := pow(clampf(k, 0.0, 1.0), 2.4)
	var a := seed[0] + swirl * e
	var flat := Vector3(cos(a), 0.0, sin(a)) * seed[2] * (1.0 - e)
	var base := center.lerp(to, e)
	return Vector3(base.x, lerpf(center.y + seed[1], to.y, e), base.z) + flat


func _setup(target: Node3D, offset: Vector3, color: Color, life: float, count: int, c: Dictionary, phase := 0.0) -> void:
	name = "EnergieAspiree"
	top_level = true
	cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_target = target
	_offset = offset
	_color = color
	_life = life
	_swirl = float(c.get("swirl_rad", 1.1))
	_len_s = float(c.get("length_s", 0.06))
	if _mat == null:
		_mat = ShaderMaterial.new()
		_mat.shader = SHADER
		_mat.set_shader_parameter("noise_tex", NOISE_TEX)
	_mat.set_shader_parameter("energy", float(c.get("energy", 1.6)))
	material_override = _mat
	var r0 := float(c.get("radius_min", 1.8))
	var r1 := float(c.get("radius_max", 3.6))
	var h0 := float(c.get("rise_min", -0.4))
	var h1 := float(c.get("rise_max", 1.2))
	for i in count:
		# Nombre d'or : départs répartis sans motif régulier, donc sans étoile
		_seeds.append(PackedFloat32Array([phase + TAU * fmod(float(i) * 0.61803 + 0.13, 1.0), lerpf(h0, h1, fmod(float(i) * 0.7548 + 0.21, 1.0)),
			lerpf(r0, r1, fmod(float(i) * 0.5698 + 0.4, 1.0)), fmod(float(i) * 0.4142, 1.0),
			lerpf(0.55, 1.45, fmod(float(i) * 0.3247, 1.0)) * float(c.get("width_m", 0.2))]))
		for j in SEGMENTS:
			var v := (i * (SEGMENTS + 1) + j) * 2
			_index.append_array([v, v + 1, v + 2, v + 1, v + 3, v + 2])
	mesh = _mesh
	custom_aabb = AABB(Vector3.ONE * -8.0, Vector3.ONE * 16.0)


func _ready() -> void:
	global_transform = Transform3D(Basis.IDENTITY, _target.global_position)
	_center = _target.global_transform * _offset


func _process(delta: float) -> void:
	_t += delta
	if _t >= _life or not is_instance_valid(_target) or not _target.is_inside_tree():
		queue_free()
		return
	var to := _target.global_transform * _offset
	# Le héros se déplace ou s'élève pendant la préparation : les filets le suivent en douceur, sans se couder
	_center = _center.lerp(to, 1.0 - exp(-FOLLOW * delta))
	var cam := get_viewport().get_camera_3d()
	var eye := cam.global_position if cam != null else to + Vector3(0, 3, 5)
	var n := _seeds.size() * (SEGMENTS + 1) * 2
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	var verts := PackedVector3Array()
	var uvs := PackedVector2Array()
	var seeds := PackedVector2Array()
	var colors := PackedColorArray()
	verts.resize(n)
	uvs.resize(n)
	seeds.resize(n)
	colors.resize(n)
	for i in _seeds.size():
		_ribbon(i, to, eye, verts, uvs, seeds, colors)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	arrays[Mesh.ARRAY_TEX_UV2] = seeds
	arrays[Mesh.ARRAY_COLOR] = colors
	arrays[Mesh.ARRAY_INDEX] = _index
	_mesh.clear_surfaces()
	_mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)


## Filet `i` : bande continue le long du chemin déjà parcouru, tournée vers `eye`, effilée aux deux bouts.
func _ribbon(i: int, to: Vector3, eye: Vector3, verts: PackedVector3Array, uvs: PackedVector2Array,
		seeds: PackedVector2Array, colors: PackedColorArray) -> void:
	var s := _seeds[i]
	# Chaque filet part à son heure et sa tête arrive au plus tard à la fin de la préparation
	var span := 0.62
	var k := (_t / _life - s[3] * (1.0 - span)) / span
	var tail := _len_s / (span * _life)
	var first := i * (SEGMENTS + 1) * 2
	var alive := k > 0.0 and k - tail < 1.0
	var alpha := smoothstep(0.0, 0.5, k)
	# un filet qui vient de naître est encore court : il s'affine d'autant, sinon c'est une tache
	var width := s[4] * lerpf(1.25, 0.55, clampf(k, 0.0, 1.0)) * clampf(k / tail, 0.15, 1.0) * 0.5
	var across := Vector3.UP
	for j in SEGMENTS + 1:
		var u := float(j) / SEGMENTS
		var at := path(_center, to, s, _swirl, k - tail * (1.0 - u)) if alive else _center
		if alive:
			var step := tail / SEGMENTS
			var along := path(_center, to, s, _swirl, k - tail * (1.0 - u) + step) - path(_center, to, s, _swirl, k - tail * (1.0 - u) - step)
			var side := along.cross(eye - at)
			if side.length() > 0.00001:
				across = side.normalized()
		var half := across * (width * (0.25 + 0.75 * smoothstep(0.0, 0.7, u)) if alive else 0.0)
		var v := first + j * 2
		verts[v] = at - half - global_position
		verts[v + 1] = at + half - global_position
		uvs[v] = Vector2(u, 0.0)
		uvs[v + 1] = Vector2(u, 1.0)
		seeds[v] = Vector2(fmod(s[0], 1.0), 0.0)
		seeds[v + 1] = seeds[v]
		colors[v] = Color(_color, alpha)
		colors[v + 1] = colors[v]
