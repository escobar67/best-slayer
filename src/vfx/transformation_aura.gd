extends Node3D
## Aura permanente des transformations (GDD Objets & raretés R14, R15) — présentation seulement.
## Enfant du héros, posée au sol : un anneau de runes par transformation (empilés du centre vers l'extérieur, sens
## de rotation alterné) et quelques étincelles qui montent à sa couleur. Naît avec un éclat (`burst` 1 → 0).
##
##   aura.add_transformation(color)   # appelé par le héros quand une transformation est gagnée
##   aura.count()                     # nombre d'anneaux

const RING_SHADER := preload("res://assets/shaders/transfo_ring.gdshader")
## Rayon du quad au sol (m) et place des anneaux (fraction du quad) : premier, pas entre deux, plus grand.
const QUAD_RADIUS := 1.6
const FIRST_BAND := 0.5
const BAND_STEP := 0.1
const MAX_BAND := 0.92
## Étincelles par anneau et durée de l'éclat d'apparition (s).
const SPARKS_PER_RING := 10
const BURST_SECONDS := 0.9

var _rings: Array[MeshInstance3D] = []


func count() -> int:
	return _rings.size()


func add_transformation(color: Color) -> void:
	var index := _rings.size()
	var ring := MeshInstance3D.new()
	ring.name = "AnneauTransfo%d" % index
	var quad := PlaneMesh.new()
	quad.size = Vector2.ONE * QUAD_RADIUS * 2.0
	ring.mesh = quad
	ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	ring.position.y = 0.04 + 0.006 * index   # pas de scintillement entre anneaux superposés
	var mat := ShaderMaterial.new()
	mat.shader = RING_SHADER
	mat.set_shader_parameter("color", Vector3(color.r, color.g, color.b))
	mat.set_shader_parameter("band", minf(FIRST_BAND + BAND_STEP * index, MAX_BAND))
	mat.set_shader_parameter("speed", 0.08 * (1.0 if index % 2 == 0 else -1.0))
	mat.set_shader_parameter("burst", 1.0)
	ring.material_override = mat
	add_child(ring)
	_rings.append(ring)
	var tween := ring.create_tween()
	tween.tween_method(func(v: float) -> void: mat.set_shader_parameter("burst", v), 1.0, 0.0, BURST_SECONDS) \
		.set_ease(Tween.EASE_OUT)
	add_child(_sparks(color, index))


## Étincelles qui montent doucement autour du héros (GPUParticles3D, coût fixe).
func _sparks(color: Color, index: int) -> GPUParticles3D:
	var p := GPUParticles3D.new()
	p.name = "EtincellesTransfo%d" % index
	p.amount = SPARKS_PER_RING
	p.lifetime = 1.6
	p.preprocess = 1.6
	p.local_coords = false
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var pm := ParticleProcessMaterial.new()
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_RING
	pm.emission_ring_axis = Vector3.UP
	pm.emission_ring_radius = QUAD_RADIUS * minf(FIRST_BAND + BAND_STEP * index, MAX_BAND)
	pm.emission_ring_inner_radius = pm.emission_ring_radius * 0.85
	pm.emission_ring_height = 0.05
	pm.direction = Vector3.UP
	pm.spread = 12.0
	pm.initial_velocity_min = 0.6
	pm.initial_velocity_max = 1.3
	pm.gravity = Vector3.ZERO
	pm.scale_min = 0.6
	pm.scale_max = 1.0
	var fade := Gradient.new()
	fade.set_color(0, Color(color, 1.0))
	fade.set_color(1, Color(color, 0.0))
	var ramp := GradientTexture1D.new()
	ramp.gradient = fade
	pm.color_ramp = ramp
	p.process_material = pm
	var mesh := QuadMesh.new()
	mesh.size = Vector2(0.07, 0.07)
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.vertex_color_use_as_albedo = true
	m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	m.albedo_color = Color(1, 1, 1, 1)
	mesh.material = m
	p.draw_pass_1 = mesh
	return p
