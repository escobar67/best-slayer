extends Node3D
## Aura permanente des transformations (GDD Objets & raretés R14, R15) — présentation seulement.
## Enfant du héros, posée à ses pieds. Refaite le 2026-12-14 (Juan David : « les pixels des persos améliorés, il faut
## des vrais effets ») : plus de quad au sol ni de carrés blancs. Chaque transformation ajoute :
## - des braises d'énergie rondes et douces (shader des effets AAA, `fx_particle.gdshader` forme 1) qui montent autour
##   du corps en tourbillonnant, à sa couleur ;
## - une vraie lueur (OmniLight3D, sans ombre) qui éclaire le héros et le sol autour de lui, à peine pulsée.
## Naît avec un éclat (gerbe de braises + éclat en étoile).
##
##   aura.add_transformation(color)   # appelé par le héros quand une transformation est gagnée
##   aura.count()                     # nombre de transformations portées

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
## Braises par transformation, rayon d'émission autour du corps (m), hauteur de la colonne (m).
const EMBERS_PER_AURA := 18
const BODY_RADIUS := 0.55
const BODY_HEIGHT := 1.5
## Lueur : énergie de la première, des suivantes, portée (m), hauteur (m), amplitude et vitesse du souffle.
const LIGHT_ENERGY := 0.9
const LIGHT_ENERGY_NEXT := 0.2
const LIGHT_RANGE := 3.2
const LIGHT_HEIGHT := 1.0
const BREATH := 0.15
const BREATH_SPEED := 1.6

var _colors: Array[Color] = []
var _light: OmniLight3D
var _time := 0.0


func count() -> int:
	return _colors.size()


func add_transformation(color: Color) -> void:
	_colors.append(color)
	add_child(_embers(color, _colors.size() - 1))
	_update_light()
	if is_inside_tree() and get_parent() != null:
		var at := global_position + Vector3.UP * LIGHT_HEIGHT
		FxBursts.emit(get_parent(), FxBursts.FLARE, at, Vector3.UP, color, 1, 1.0, 1.6)
		FxBursts.emit(get_parent(), FxBursts.EMBERS, at, Vector3.UP, color, 16, 1.4)


func _process(delta: float) -> void:
	if _light == null:
		return
	_time += delta
	_light.light_energy = _base_energy() * (1.0 + BREATH * sin(_time * BREATH_SPEED))


func _base_energy() -> float:
	return LIGHT_ENERGY + LIGHT_ENERGY_NEXT * float(maxi(_colors.size() - 1, 0))


## Une seule lumière pour toutes les transformations : couleur moyenne, énergie qui monte avec leur nombre.
func _update_light() -> void:
	if _light == null:
		_light = OmniLight3D.new()
		_light.name = "LueurTransfo"
		_light.shadow_enabled = false
		_light.omni_range = LIGHT_RANGE
		_light.position.y = LIGHT_HEIGHT
		add_child(_light)
	var mix := Color(0, 0, 0)
	for c in _colors:
		mix += c
	_light.light_color = (mix / float(_colors.size())).clamp()
	_light.light_energy = _base_energy()


## Braises qui montent autour du héros (GPUParticles3D, coût fixe) : rondes, douces, additives, qui naissent et
## s'éteignent en fondu et dérivent dans la turbulence.
func _embers(color: Color, index: int) -> GPUParticles3D:
	var p := GPUParticles3D.new()
	p.name = "BraisesTransfo%d" % index
	p.amount = EMBERS_PER_AURA
	p.lifetime = 1.8
	p.preprocess = 1.8
	p.local_coords = false
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.visibility_aabb = AABB(Vector3(-2, -0.5, -2), Vector3(4, 4, 4))
	var pm := ParticleProcessMaterial.new()
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_RING
	pm.emission_ring_axis = Vector3.UP
	pm.emission_ring_radius = BODY_RADIUS + 0.1 * index
	pm.emission_ring_inner_radius = BODY_RADIUS * 0.4
	pm.emission_ring_height = BODY_HEIGHT * 0.5
	pm.emission_shape_offset = Vector3(0.0, BODY_HEIGHT * 0.4, 0.0)
	pm.direction = Vector3.UP
	pm.spread = 25.0
	pm.initial_velocity_min = 0.25
	pm.initial_velocity_max = 0.7
	pm.gravity = Vector3(0.0, 0.35, 0.0)
	pm.damping_min = 0.4
	pm.damping_max = 0.8
	pm.tangential_accel_min = 0.6
	pm.tangential_accel_max = 1.2
	pm.turbulence_enabled = true
	pm.turbulence_noise_strength = 0.5
	pm.turbulence_noise_scale = 2.2
	pm.scale_min = 0.05
	pm.scale_max = 0.11
	pm.scale_curve = FxBursts._curve([Vector2(0, 0.3), Vector2(0.2, 1.0), Vector2(1, 0.2)])
	pm.color = color
	var fade := Gradient.new()
	fade.set_color(0, Color(1, 1, 1, 0))
	fade.add_point(0.2, Color(1, 1, 1, 1))
	fade.set_color(fade.get_point_count() - 1, Color(1, 1, 1, 0))
	var ramp := GradientTexture1D.new()
	ramp.gradient = fade
	pm.color_ramp = ramp
	p.process_material = pm
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE
	p.draw_pass_1 = quad
	p.material_override = FxBursts._particle_mat(1, null, 2.6)
	return p
