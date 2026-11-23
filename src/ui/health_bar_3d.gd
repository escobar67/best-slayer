extends MeshInstance3D
## Barre de vie au-dessus d'un ennemi. Cachée tant qu'il est à 100 %.
## Une traînée blanche montre les dégâts qui viennent d'être infligés.

var _fill := 1.0
var _trail := 1.0
var _trail_delay := 0.0
var _elite := false
## Effacement quand la barre passe sur le héros local à l'écran (chantier « voir son héros dans la mêlée »,
## 2026-11-23, `src/vfx/hero_readability.gd`) : opacité visée et courante.
var _fade_target := 1.0
var _fade := 1.0
var _fade_speed := FADE_SPEED
## Sans affichage (serveur, tests, `--headless`), le moteur n'a pas de matériau à paramétrer : chaque barre écrivait
## « Parameter "material" is null » dans le journal à sa création et à chaque coup (audit 2026-11-15), noyant les vraies
## erreurs. Le matériau n'est donc posé qu'avec un affichage. Présentation seulement.
const SHADER := preload("res://assets/shaders/health_bar.gdshader")
var _drawn := DisplayServer.get_name() != "headless"
## Vitesse d'effacement par défaut (opacité par seconde) ; la valeur jouée vient des données (`set_occluding`).
const FADE_SPEED := 8.0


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


## Efface presque la barre (`faded_alpha`) tant qu'elle recouvre le héros local à l'écran ; sinon pleine opacité.
## `speed` : opacité gagnée ou perdue par seconde (`feedback.json > hero_readability.bars.fade_per_s`).
## Exemple : `bar.set_occluding(true, 0.2, 8.0)`.
func set_occluding(occluding: bool, faded_alpha := 0.2, speed := FADE_SPEED) -> void:
	_fade_target = clampf(faded_alpha, 0.0, 1.0) if occluding else 1.0
	_fade_speed = speed


func _process(delta: float) -> void:
	if not is_equal_approx(_fade, _fade_target):
		_fade = move_toward(_fade, _fade_target, delta * _fade_speed)
		set_meta(&"fade", _fade)
		_set_param("fade", _fade)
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
