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


## Largeur à l'écran (px) bornée : `{min_px, max_px, ref_height, elite_mult}` de `feedback.json >
## hero_readability.bar_size`, lue une fois. Vide : taille en perspective (ancien comportement).
var _size_cfg := {}
## Couleurs posées par `set_colors` (remplissage, traînée, fond), gardées pour le matériau créé au `_ready`.
var _colors := {}


func _ready() -> void:
	var fb := get_node_or_null(^"/root/Feedback")
	if fb != null and fb.get("cfg") is Dictionary:
		_size_cfg = ((fb.get("cfg") as Dictionary).get("hero_readability", {}) as Dictionary).get("bar_size", {})
	if _drawn:
		var material := ShaderMaterial.new()
		material.shader = SHADER
		material.render_priority = 10
		if mesh is QuadMesh:
			material.set_shader_parameter(&"base_width_m", (mesh as QuadMesh).size.x)
		material.set_shader_parameter(&"min_px", float(_size_cfg.get("min_px", 0.0)))
		material.set_shader_parameter(&"max_px", float(_size_cfg.get("max_px", 0.0)))
		material.set_shader_parameter(&"ref_height", float(_size_cfg.get("ref_height", 1080.0)))
		material_override = material
		_apply_colors()
	_set_param("size_mult", _size_mult())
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
	_set_param("size_mult", _size_mult())


## Couleurs de la barre (mode Débordement : jamais le rouge réservé au corps à corps). Clés `fill`, `trail`, `empty`
## (Color) ; une clé absente garde la couleur du shader. Appelable avant l'entrée dans l'arbre.
## Exemple : `bar.set_colors({"fill": Color("#A89F92"), "trail": Color("#EDE4D3")})`.
func set_colors(colors: Dictionary) -> void:
	_colors = colors.duplicate()
	_apply_colors()


## Couleurs posées par `set_colors` (vide : celles du shader).
func colors() -> Dictionary:
	return _colors


func _apply_colors() -> void:
	var m := material_override as ShaderMaterial
	if m == null:
		return
	for key: String in _colors:
		m.set_shader_parameter(StringName(key + "_color"), _colors[key])


func _size_mult() -> float:
	return float(_size_cfg.get("elite_mult", 1.0)) if _elite else 1.0


## Largeur à l'écran (px) d'une barre dont la largeur en perspective serait `perspective_px` : bornée entre
## `min_px` et `max_px` (pour un écran de `ref_height` px de haut, × `mult`). Bornes absentes : `perspective_px`.
## Même calcul que le shader `health_bar.gdshader` (vertex). Exemple : `screen_width(281.0, 1080.0, cfg, 1.0)` → 104.
static func screen_width(perspective_px: float, viewport_h: float, cfg: Dictionary, mult := 1.0) -> float:
	var hi := float(cfg.get("max_px", 0.0))
	if hi <= 0.0:
		return perspective_px
	var s := viewport_h / float(cfg.get("ref_height", 1080.0)) * mult
	return clampf(perspective_px, minf(float(cfg.get("min_px", 0.0)), hi) * s, hi * s)


## Taille de la barre à l'écran (px) vue par `cam`, avec les bornes ; sert à l'effacement sur le héros.
func screen_size(cam: Camera3D, pixels_per_meter: float) -> Vector2:
	var quad := mesh as QuadMesh
	if quad == null:
		return Vector2.ZERO
	var perspective := quad.size * global_basis.get_scale().x * pixels_per_meter
	var w := screen_width(perspective.x, cam.get_viewport().get_visible_rect().size.y, _size_cfg, _size_mult())
	return perspective * (w / maxf(perspective.x, 0.001))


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
