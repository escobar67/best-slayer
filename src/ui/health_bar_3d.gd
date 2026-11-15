extends MeshInstance3D
## Barre de vie au-dessus d'un ennemi. Cachée tant qu'il est à 100 %.
## Une traînée blanche montre les dégâts qui viennent d'être infligés.

var _fill := 1.0
var _trail := 1.0
var _trail_delay := 0.0
var _elite := false
## Sans affichage (serveur, tests, `--headless`), le moteur n'a pas de matériau à paramétrer : chaque barre écrivait
## « Parameter "material" is null » dans le journal à sa création et à chaque coup (audit 2026-11-15), noyant les vraies
## erreurs. Le matériau n'est donc posé qu'avec un affichage. Présentation seulement.
const SHADER := preload("res://assets/shaders/health_bar.gdshader")
var _drawn := DisplayServer.get_name() != "headless"


func _ready() -> void:
	if _drawn:
		var material := ShaderMaterial.new()
		material.shader = SHADER
		material.render_priority = 10
		material_override = material
	visible = _elite
	_set_param("fill", 1.0)
	_set_param("trail", 1.0)


func set_ratio(ratio: float) -> void:
	_fill = clampf(ratio, 0.0, 1.0)
	visible = _fill > 0.0 and (_fill < 1.0 or _elite)
	_set_param("fill", _fill)
	_trail_delay = 0.35


func set_elite(value: bool) -> void:
	_elite = value
	visible = _fill > 0.0 and (_fill < 1.0 or _elite)


func _process(delta: float) -> void:
	if _trail <= _fill:
		return
	if _trail_delay > 0.0:
		_trail_delay -= delta
		return
	_trail = maxf(_fill, _trail - delta * 0.9)
	_set_param("trail", _trail)


func _set_param(name: StringName, value: float) -> void:
	if _drawn:
		set_instance_shader_parameter(name, value)
