extends RefCounted
## Liseré lumineux d'un ennemi (visuels du combat, 2026-11-15) — présentation seulement (ADR-0005).
## Pose une passe additive `rim_flash.gdshader` sur les matériaux du modèle, seulement quand elle sert : coup reçu
## (pulsation de la couleur d'attaque éclaircie qui retombe) ou préparation d'attaque (niveau tenu, couleur du télégraphe). La passe est
## retirée dès que l'intensité retombe à 0, pour ne rien coûter au repos.
##
##   var rim := RimFlash.new(host, materials)
##   rim.pulse(Color.WHITE, 1.6, 0.15)      # coup reçu
##   rim.hold(Color("#E0331F"), 0.8)        # préparation (0 = arrêt)

const SHADER := preload("res://assets/shaders/rim_flash.gdshader")

var _host: Node
var _mats: Array = []
var _mat: ShaderMaterial
var _attached := false
var _hold := 0.0
var _hold_color := Color.WHITE
var _pulse := 0.0
var _pulse_color := Color.WHITE
var _tween: Tween


func _init(host: Node, materials: Array) -> void:
	_host = host
	_mats = materials
	_mat = ShaderMaterial.new()
	_mat.shader = SHADER


## Matériau de la passe (tests, réglages).
func material() -> ShaderMaterial:
	return _mat


func is_attached() -> bool:
	return _attached


## Pulsation brève (coup reçu) : monte à `strength` puis retombe en `duration` secondes.
func pulse(color: Color, strength: float, duration: float) -> void:
	if _mats.is_empty() or strength <= 0.0 or not is_instance_valid(_host):
		return
	_pulse_color = color
	if _tween != null and _tween.is_valid():
		_tween.kill()
	_set_pulse(strength)
	_tween = _host.create_tween()
	_tween.tween_method(_set_pulse, strength, 0.0, maxf(duration, 0.01)).set_ease(Tween.EASE_OUT)


## Niveau tenu (préparation d'une attaque) : 0 l'éteint.
func hold(color: Color, strength: float) -> void:
	_hold_color = color
	_hold = maxf(strength, 0.0)
	_apply()


## Éteint tout et retire la passe (mort de l'ennemi : le corps survit à l'ennemi et à ses tweens).
func clear() -> void:
	if _tween != null and _tween.is_valid():
		_tween.kill()
	_pulse = 0.0
	_hold = 0.0
	_detach()


func _set_pulse(v: float) -> void:
	_pulse = v
	_apply()


func _apply() -> void:
	var level := maxf(_hold, _pulse)
	if level <= 0.001:
		_detach()
		return
	# Pendant une préparation d'attaque, la couleur du télégraphe reste affichée : un coup reçu n'en monte que
	# l'intensité, pour ne jamais délaver l'alerte au moment où il faut la lire (code couleur, 2026-11-23)
	var c := _hold_color if _hold > 0.001 else _pulse_color
	_mat.set_shader_parameter("color", Vector3(c.r, c.g, c.b))
	_mat.set_shader_parameter("strength", level)
	_attach()


func _attach() -> void:
	if _attached:
		return
	for m: Variant in _mats:
		if m is BaseMaterial3D and (m as BaseMaterial3D).next_pass == null:
			(m as BaseMaterial3D).next_pass = _mat
	_attached = true


func _detach() -> void:
	if not _attached:
		return
	for m: Variant in _mats:
		if m is BaseMaterial3D and (m as BaseMaterial3D).next_pass == _mat:
			(m as BaseMaterial3D).next_pass = null
	_attached = false
