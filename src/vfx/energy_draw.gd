extends MultiMeshInstance3D
## Énergie aspirée dans l'arme juste avant l'ultime (2026-12-30, idée 5 des réels, demandée par Juan David) : des filets
## partent d'une sphère autour du héros, s'enroulent et accélèrent jusqu'à l'arme, puis disparaissent dedans. En volume et
## décalés dans le temps : jamais des traits plats en étoile au sol (retirés le 2026-11-25). Aucune lampe (`hero_light.gd`).
## Un seul appel de dessin (MultiMesh). La durée est celle de la préparation existante : le coup part au même instant.
## Réglages : `feedback.json > energy_draw`.
##   EnergyDraw.spawn(parent, sword, Vector3(0, 0.8, 0), Color("#40F2D9"), 0.4)

const GameData := preload("res://src/core/game_data.gd")
const SHADER := preload("res://assets/shaders/fx_energy_draw.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")
## Segments d'un filet : assez pour que sa courbe soit lisse.
const SEGMENTS := 8

static var _quad: QuadMesh
static var _mat: ShaderMaterial

var _target: Node3D
var _offset := Vector3.ZERO
var _center := Vector3.ZERO
var _life := 0.4
var _t := 0.0
var _color := Color.WHITE
var _seeds: Array[PackedFloat32Array] = []   # [angle, hauteur 0-1, rayon, départ 0-1, largeur]
var _swirl := 1.1
var _len_s := 0.06


## Lance l'aspiration vers `target` (point `offset` dans son repère), pendant `life` s. Null si coupée ou hors scène.
static func spawn(parent: Node, target: Node3D, offset: Vector3, color: Color, life: float) -> Node3D:
	if parent == null or not parent.is_inside_tree() or target == null or not target.is_inside_tree() or life <= 0.05:
		return null
	var c: Dictionary = GameData.get_domain("feedback").get("energy_draw", {}) if GameData.get_state() != GameData.State.NOT_LOADED else {}
	if c.is_empty() or not bool(c.get("enabled", true)):
		return null
	var fb := parent.get_node_or_null("/root/Feedback")
	var quality := int(fb.call("fx_quality")) if fb != null and fb.has_method("fx_quality") else 2
	var count := int((c.get("count", [10, 20, 30]) as Array)[clampi(quality, 0, 2)])
	var node: MultiMeshInstance3D = (load("res://src/vfx/energy_draw.gd") as GDScript).new()
	node.call("_setup", target, offset, color, life, count, c)
	parent.add_child(node)
	return node


## Position d'un filet à l'avancée `k` (0 = départ, 1 = dans l'arme) : rayon qui se referme en accélérant, angle qui
## s'enroule, hauteur qui rejoint `to`. Pure.
static func path(center: Vector3, to: Vector3, seed: PackedFloat32Array, swirl: float, k: float) -> Vector3:
	var e := pow(clampf(k, 0.0, 1.0), 2.4)
	var a := seed[0] + swirl * e
	var flat := Vector3(cos(a), 0.0, sin(a)) * seed[2] * (1.0 - e)
	var base := center.lerp(to, e)
	return Vector3(base.x, lerpf(center.y + seed[1] * seed[2] * 0.85, to.y, e), base.z) + flat


func _setup(target: Node3D, offset: Vector3, color: Color, life: float, count: int, c: Dictionary) -> void:
	name = "EnergieAspiree"
	top_level = true
	cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_target = target
	_offset = offset
	_color = color
	_life = life
	_swirl = float(c.get("swirl_rad", 1.1))
	_len_s = float(c.get("length_s", 0.06))
	if _quad == null:
		_quad = QuadMesh.new()
		_quad.size = Vector2.ONE
		_mat = ShaderMaterial.new()
		_mat.shader = SHADER
		_mat.set_shader_parameter("noise_tex", NOISE_TEX)
	_mat.set_shader_parameter("energy", float(c.get("energy", 1.6)))
	material_override = _mat
	var r0 := float(c.get("radius_min", 1.8))
	var r1 := float(c.get("radius_max", 3.6))
	for i in count:
		# Nombre d'or : départs répartis sans motif régulier, donc sans étoile
		_seeds.append(PackedFloat32Array([TAU * fmod(float(i) * 0.61803 + 0.13, 1.0), fmod(float(i) * 0.7548 + 0.21, 1.0) * 1.15 - 0.2,
			lerpf(r0, r1, fmod(float(i) * 0.5698 + 0.4, 1.0)), fmod(float(i) * 0.4142, 1.0),
			lerpf(0.7, 1.3, fmod(float(i) * 0.3247, 1.0)) * float(c.get("width_m", 0.2))]))
	multimesh = MultiMesh.new()
	multimesh.transform_format = MultiMesh.TRANSFORM_3D
	multimesh.use_colors = true
	multimesh.use_custom_data = true
	multimesh.mesh = _quad
	multimesh.instance_count = count * SEGMENTS
	for i in count * SEGMENTS:
		multimesh.set_instance_transform(i, Transform3D(Basis.from_scale(Vector3.ONE * 0.0001), Vector3.ZERO))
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
	var cam := get_viewport().get_camera_3d()
	var eye := cam.global_position if cam != null else to + Vector3(0, 3, 5)
	var inv := global_transform.affine_inverse()
	for i in _seeds.size():
		_ribbon(i, to, eye, inv)


## Filet `i` : `SEGMENTS` morceaux posés bout à bout le long du chemin déjà parcouru.
func _ribbon(i: int, to: Vector3, eye: Vector3, inv: Transform3D) -> void:
	var s := _seeds[i]
	# Chaque filet part à son heure et sa tête arrive au plus tard à la fin de la préparation
	var span := 0.58
	var k := (_t / _life - s[3] * (1.0 - span)) / span
	var tail := _len_s / (span * _life)
	var first := i * SEGMENTS
	if k <= 0.0 or k - tail >= 1.0:
		for j in SEGMENTS:
			multimesh.set_instance_transform(first + j, Transform3D(Basis.from_scale(Vector3.ONE * 0.0001), Vector3.ZERO))
		return
	var alpha := smoothstep(0.0, 0.6, k)
	var a := path(_center, to, s, _swirl, k - tail)
	for j in SEGMENTS:
		var u0 := float(j) / SEGMENTS
		var u1 := float(j + 1) / SEGMENTS
		var b := path(_center, to, s, _swirl, k - tail * (1.0 - u1))
		var along := b - a
		var across := along.cross(eye - a)
		if along.length() < 0.0005 or across.length() < 0.0001:
			multimesh.set_instance_transform(first + j, Transform3D(Basis.from_scale(Vector3.ONE * 0.0001), Vector3.ZERO))
		else:
			across = across.normalized()
			# Léger recouvrement : pas de trou entre deux morceaux dans la courbe
			# (un filet qui vient de naître est encore court : il s'affine d'autant, sinon c'est une tache)
			var width := s[4] * lerpf(1.25, 0.6, clampf(k, 0.0, 1.0)) * clampf(k / tail, 0.15, 1.0)
			multimesh.set_instance_transform(first + j, inv * Transform3D(
				Basis(along * 1.02, across * width, along.normalized().cross(across)), (a + b) * 0.5))
			multimesh.set_instance_color(first + j, Color(_color, alpha))
			multimesh.set_instance_custom_data(first + j, Color(u0, u1, fmod(s[0], 1.0)))
		a = b
