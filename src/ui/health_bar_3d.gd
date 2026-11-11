extends MeshInstance3D
## Barre de vie au-dessus d'un ennemi. Cachée tant qu'il est à 100 %.
## Une traînée blanche montre les dégâts qui viennent d'être infligés.

var _fill := 1.0
var _trail := 1.0
var _trail_delay := 0.0
var _elite := false


func _ready() -> void:
	visible = _elite
	set_instance_shader_parameter("fill", 1.0)
	set_instance_shader_parameter("trail", 1.0)


func set_ratio(ratio: float) -> void:
	_fill = clampf(ratio, 0.0, 1.0)
	visible = _fill > 0.0 and (_fill < 1.0 or _elite)
	set_instance_shader_parameter("fill", _fill)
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
	set_instance_shader_parameter("trail", _trail)
