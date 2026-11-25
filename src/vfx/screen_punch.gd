extends CanvasLayer
## Coup de lentille plein écran du plan d'ultime (2026-11-25, Sévère) : pincement vers l'héroïne pendant la
## préparation, puis à la frappe poussée vers l'extérieur, onde et séparation des couleurs qui retombent. Un calque
## sous l'interface (`layer` −1 : l'image 3D est déformée, pas le HUD), caché quand il ne sert pas (aucun coût).
## Présentation seulement (ADR-0005), écran local. `scale` (0..1) suit le réglage de secousse des options : à 0, rien.
##
## Exemple :
##   var punch := ScreenPunch.attach(joueur)
##   punch.charge(1.0, cfg, 1.0)
##   punch.release(cfg, 1.0)

const SHADER := preload("res://assets/shaders/fx_screen_punch.gdshader")

var _rect: ColorRect
var _mat: ShaderMaterial
var _tween: Tween


## Crée le calque sous `host` (le héros local) et le renvoie.
static func attach(host: Node) -> CanvasLayer:
	var layer: CanvasLayer = load("res://src/vfx/screen_punch.gd").new()
	layer.name = "ScreenPunch"
	host.add_child(layer)
	return layer


func _ready() -> void:
	layer = -1
	_mat = ShaderMaterial.new()
	_mat.shader = SHADER
	_rect = ColorRect.new()
	_rect.material = _mat
	_rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_rect.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(_rect)
	visible = false


## Place le centre de l'effet (coordonnées d'écran 0..1).
func set_center(uv: Vector2) -> void:
	if _mat != null:
		_mat.set_shader_parameter("center", uv)


## Préparation : l'image se pince doucement vers le centre et les bords s'assombrissent pendant `duration` s.
func charge(duration: float, cfg: Dictionary, scale := 1.0) -> void:
	if _mat == null or scale <= 0.0:
		return
	_restart()
	_aspect()
	visible = true
	_tween.set_parallel()
	_tween.tween_method(func(v: float) -> void: _mat.set_shader_parameter("barrel", v), 0.0,
		float(cfg.get("pinch_barrel", -0.12)) * scale, duration).set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_IN)
	_tween.tween_method(func(v: float) -> void: _mat.set_shader_parameter("vignette", v), 0.0,
		float(cfg.get("vignette_in", 0.35)) * scale, duration)


## Frappe : poussée en tonneau, onde qui part du centre et séparation des couleurs, qui retombent en `punch_s` s.
func release(cfg: Dictionary, scale := 1.0) -> void:
	if _mat == null or scale <= 0.0:
		visible = false
		return
	_restart()
	_aspect()
	visible = true
	var life := maxf(float(cfg.get("punch_s", 0.32)), 0.05)
	_tween.set_parallel()
	_tween.tween_method(func(v: float) -> void: _mat.set_shader_parameter("barrel", v),
		float(cfg.get("punch_barrel", 0.22)) * scale, 0.0, life).set_trans(Tween.TRANS_EXPO).set_ease(Tween.EASE_OUT)
	_tween.tween_method(func(v: float) -> void: _mat.set_shader_parameter("wave_radius", v), 0.0,
		float(cfg.get("wave_reach", 1.3)), life * 0.9).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	_tween.tween_method(func(v: float) -> void: _mat.set_shader_parameter("wave_strength", v),
		float(cfg.get("wave_strength", 0.03)) * scale, 0.0, life)
	_tween.tween_method(func(v: float) -> void: _mat.set_shader_parameter("aberration", v),
		float(cfg.get("aberration", 0.008)) * scale, 0.0, life * 1.1).set_ease(Tween.EASE_OUT)
	_tween.tween_method(func(v: float) -> void: _mat.set_shader_parameter("vignette", v),
		float(cfg.get("vignette_in", 0.35)) * scale, 0.0, life * 0.6)
	_tween.chain().tween_callback(func() -> void: visible = false)


## Coupe l'effet tout de suite (mort, retour au hub).
func stop() -> void:
	if _tween != null and _tween.is_valid():
		_tween.kill()
	visible = false


func _restart() -> void:
	if _tween != null and _tween.is_valid():
		_tween.kill()
	_tween = create_tween()
	for p in ["barrel", "wave_radius", "wave_strength", "aberration", "vignette"]:
		_mat.set_shader_parameter(p, 0.0)


func _aspect() -> void:
	var size := get_viewport().get_visible_rect().size if get_viewport() != null else Vector2(16.0, 9.0)
	_mat.set_shader_parameter("aspect", size.x / maxf(size.y, 1.0))
