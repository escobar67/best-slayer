extends RefCounted
## Liseré lumineux d'un ennemi (visuels du combat, 2026-11-15) — présentation seulement (ADR-0005).
## Pose une passe additive `rim_flash.gdshader` sur les matériaux du modèle, seulement quand elle sert : coup reçu
## (pulsation de la couleur d'attaque éclaircie qui retombe) ou préparation d'attaque (niveau tenu, couleur du télégraphe). La passe est
## retirée dès que l'intensité retombe à 0, pour ne rien coûter au repos.
##
##   var rim := RimFlash.new(host, materials)
##   rim.pulse(Color.WHITE, 1.6, 0.15)      # coup reçu
##   rim.hold(Color("#E0331F"), 0.8)        # préparation (0 = arrêt)
##   rim.hit(Color.WHITE, tint, 2.5, 0.55, 0.033, 0.11, "expo_out", 0.9)   # coup reçu, courbe AAA (2026-12-03)

const SHADER := preload("res://assets/shaders/rim_flash.gdshader")
const HitFlashCurve := preload("res://src/vfx/hit_flash_curve.gd")

var _host: Node
var _mats: Array = []
var _mat: ShaderMaterial
var _attached := false
var _hold := 0.0
var _hold_color := Color.WHITE
var _pulse := 0.0
var _pulse_color := Color.WHITE
var _tween: Tween
var _core := 0.0
# Coup reçu en cours (hit) : réglages gardés en membres, aucune allocation par image
var _hit_peak := Color.WHITE
var _hit_tail := Color.WHITE
var _hit_strength := 0.0
var _hit_core := 0.0
var _hit_hold := 0.0
var _hit_decay := 0.0
var _hit_curve := "expo_out"
var _hit_emission := 0.0
## Finesse du liseré (exposant de Fresnel du shader) en préparation d'attaque et au coup reçu (rendu AAA du
## 2026-12-06 : à 3, le liseré rouge de préparation couvrait tout le corps fin des Faucheurs, devenus roses unis).
var hold_sharpness := 3.0
var pulse_sharpness := 3.0


func _init(host: Node, materials: Array) -> void:
	_host = host
	_mats = materials
	_mat = ShaderMaterial.new()
	_mat.shader = SHADER


## Règle la finesse du liseré depuis `feedback.json > rim` (clés `telegraph_sharpness`, `hit_sharpness` ; 3 par
## défaut, l'ancien rendu). Exemple : `rim.configure({"telegraph_sharpness": 6.0})`.
func configure(cfg: Dictionary) -> void:
	hold_sharpness = clampf(float(cfg.get("telegraph_sharpness", hold_sharpness)), 0.5, 8.0)
	pulse_sharpness = clampf(float(cfg.get("hit_sharpness", pulse_sharpness)), 0.5, 8.0)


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
	_core = 0.0
	if _tween != null and _tween.is_valid():
		_tween.kill()
	_set_pulse(strength)
	_tween = _host.create_tween()
	_tween.tween_method(_set_pulse, strength, 0.0, maxf(duration, 0.01)).set_ease(Tween.EASE_OUT)


## Coup reçu, courbe AAA (2026-12-03) : `peak` tenu `hold_s` sur tout le corps (cœur `core`, éclat du corps
## `emission`), puis déclin `curve` en `decay_s` vers `tail` (HitFlashCurve). `core` = 0 et `emission` = 0 : liseré
## seul (repli photosensible). Même matériau de passe à chaque coup : seul le tween est recréé, comme `pulse`.
func hit(peak: Color, tail: Color, strength: float, core: float, hold_s: float, decay_s: float,
		curve := "expo_out", emission := 0.0) -> void:
	if _mats.is_empty() or strength <= 0.0 or not is_instance_valid(_host):
		return
	_hit_peak = peak
	_hit_tail = tail
	_hit_strength = strength
	_hit_core = core
	_hit_hold = maxf(hold_s, 0.0)
	_hit_decay = maxf(decay_s, 0.0)
	_hit_curve = curve
	_hit_emission = emission
	if _tween != null and _tween.is_valid():
		_tween.kill()
	_set_hit_t(0.0)
	var total := maxf(_hit_hold + _hit_decay, 0.01)
	_tween = _host.create_tween()
	_tween.tween_method(_set_hit_t, 0.0, total, total)


## État du coup reçu `t` secondes après l'impact (appelé par le tween ; public pour les tests).
func _set_hit_t(t: float) -> void:
	var k := HitFlashCurve.level(t, _hit_hold, _hit_decay, _hit_curve)
	_pulse_color = HitFlashCurve.color(k, _hit_peak, _hit_tail)
	_core = _hit_core * k
	if _hit_emission > 0.0:
		_set_body_emission(_pulse_color, _hit_emission * k)
	_set_pulse(_hit_strength * k)


## Éclat du corps (matériaux du modèle) : une matière à détails lumineux revient à son éclat de repos (PaintedLook.GLOW_META).
func _set_body_emission(color: Color, energy: float) -> void:
	for m: Variant in _mats:
		if not (m is BaseMaterial3D):
			continue
		var mat := m as BaseMaterial3D
		var rest := float(mat.get_meta(&"painted_glow", 0.0))
		mat.emission_enabled = true
		mat.emission = color if energy > rest or rest <= 0.0 else Color.BLACK
		mat.emission_energy_multiplier = maxf(energy, rest)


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
	_core = 0.0
	# Le coup fatal allume le corps en blanc (éclat du pic) : sans ce retour au repos, le tween tué le laissait figé
	# blanc sur la dépouille (retour de Juan David sur les boss, 2026-12-10)
	if _hit_emission > 0.0:
		_set_body_emission(Color.BLACK, 0.0)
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
	_mat.set_shader_parameter("sharpness", hold_sharpness if _hold > 0.001 else pulse_sharpness)
	# Cœur allumé seulement par le pic d'un coup reçu (0 au télégraphe : le détail peint reste lisible)
	_mat.set_shader_parameter("core", _core if _pulse > 0.001 else 0.0)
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
