extends Node3D
## Annonce de l'arrivée d'un mini-boss envoyé (Débordement, lot 8 ; GDD multijoueur-pvp.md D5). Le Fissureur géant
## creuse sous l'arène avant de sortir : pendant tout le délai d'arrivée, un faisceau vertical à la couleur de l'équipe
## qui l'envoie désigne le point de sortie de loin, une lumière enfle, la roche et la poussière jaillissent de plus en
## plus vite, le sol tremble. À la fin : gerbe finale, secousse, son de sortie, puis l'effet se libère.
## Aucune marque au sol (ni cercle ni anneau) : tout est en volume. Présentation seule (ADR-0005) : ne lit ni n'écrit
## l'état de la partie ; le monstre est posé par `wave_manager.gd` au même instant.
## Réglages : `pvp.json > modes.debordement > miniboss_arrival`.
##
## Exemple :
##   var fx := PvpMinibossArrival.new()
##   fx.configure(deb["miniboss_arrival"], Color("#E8A25A"), 2.5)
##   arena.add_child(fx)
##   fx.global_position = point

const SHAFT_SHADER := preload("res://assets/shaders/fx_pvp_arrival_shaft.gdshader")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")

## Réglages retenus et couleur de l'équipe qui envoie (lus par les tests).
var cfg := {}
var color := Color("#E8A25A")
## Durée de l'annonce (s) et temps écoulé.
var duration := 2.5
var t := 0.0
## Vrai une fois la gerbe finale jouée.
var emerged := false
## Gerbes déjà lancées (lu par les tests : elles se resserrent).
var bursts := 0

var _shaft: MeshInstance3D
var _mat: ShaderMaterial
var _light: OmniLight3D
var _next_burst := 0.0


## Règle l'annonce : `p_cfg` = `miniboss_arrival`, `p_color` = couleur de l'envoyeur, `p_duration` = délai d'arrivée.
func configure(p_cfg: Dictionary, p_color: Color, p_duration: float) -> void:
	cfg = p_cfg
	color = p_color
	duration = maxf(p_duration, 0.1)


## Valeur d'un réglage [début, fin] à l'avancement `k` (0 → 1) ; un nombre seul vaut pour toute la durée. Pure.
## Exemple : PvpMinibossArrival.ramp([0.5, 0.16], 0.5) → 0.33
static func ramp(value: Variant, k: float, fallback := 0.0) -> float:
	if value is Array and (value as Array).size() >= 2:
		return lerpf(float((value as Array)[0]), float((value as Array)[1]), clampf(k, 0.0, 1.0))
	if value is float or value is int:
		return float(value)
	return fallback


func _ready() -> void:
	name = "PvpMinibossArrival"
	add_to_group(&"fx")
	var height := float(cfg.get("shaft_height_m", 14.0))
	var mesh := CylinderMesh.new()
	mesh.top_radius = 0.7
	mesh.bottom_radius = 1.0
	mesh.height = 1.0
	mesh.cap_top = false
	mesh.cap_bottom = false
	mesh.radial_segments = 24
	mesh.rings = 6
	_shaft = MeshInstance3D.new()
	_shaft.mesh = mesh
	_mat = ShaderMaterial.new()
	_mat.shader = SHAFT_SHADER
	_mat.set_shader_parameter("color", Color(color.r, color.g, color.b, float(cfg.get("shaft_alpha", 0.55))))
	_shaft.material_override = _mat
	_shaft.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_shaft.position = Vector3(0.0, height * 0.5, 0.0)
	add_child(_shaft)
	_light = OmniLight3D.new()
	_light.light_color = color
	_light.omni_range = float(cfg.get("light_range_m", 9.0))
	_light.shadow_enabled = false
	_light.position = Vector3(0.0, 1.4, 0.0)
	add_child(_light)
	_apply(0.0)
	var sound := str(cfg.get("sound_warn", ""))
	if sound != "":
		Audio.play(sound, global_position)


func _process(delta: float) -> void:
	t += delta
	var k := clampf(t / duration, 0.0, 1.0)
	if emerged:
		# Après la sortie : le faisceau et la lumière s'éteignent en 0,4 s
		var out := clampf((t - duration) / 0.4, 0.0, 1.0)
		_mat.set_shader_parameter("fade", 1.0 - out)
		_light.light_energy = ramp(cfg.get("light_energy", [0.6, 5.0]), 1.0) * (1.0 - out)
		if out >= 1.0:
			queue_free()
		return
	_apply(k)
	_next_burst -= delta
	if _next_burst <= 0.0:
		_next_burst = maxf(ramp(cfg.get("burst_every_s", [0.5, 0.16]), k, 0.4), 0.05)
		_burst(k, 1.0)
	if t >= duration:
		_emerge()


func _apply(k: float) -> void:
	var height := float(cfg.get("shaft_height_m", 14.0))
	var radius := ramp(cfg.get("shaft_radius_m", [0.35, 1.5]), k * k, 1.0)
	_shaft.scale = Vector3(radius, height, radius)
	_mat.set_shader_parameter("pulse", k)
	_mat.set_shader_parameter("rise_speed", 1.2 + 2.6 * k)
	_light.light_energy = ramp(cfg.get("light_energy", [0.6, 5.0]), k, 1.0)


## Gerbe de roche et de poussière à l'avancement `k`, `mult` fois plus fournie (sortie du mini-boss).
func _burst(k: float, mult: float) -> void:
	bursts += 1
	var parent := get_parent()
	if parent == null or not is_inside_tree():
		return
	var a := float(bursts) * 2.399   # angle d'or : chaque gerbe part d'un point différent du bord
	var at := global_position + Vector3(cos(a), 0.0, sin(a)) * 0.6 * (0.4 + k) + Vector3.UP * 0.15
	var rocks := roundi(ramp(cfg.get("rock_count", [3, 10]), k, 4.0) * mult)
	var dust := roundi(ramp(cfg.get("dust_count", [2, 6]), k, 3.0) * mult)
	FxBursts.emit(parent, FxBursts.ROCK, at, Vector3.UP, Color(str(cfg.get("rock_color", "#D8400A"))), rocks, 0.8 + 0.6 * k * mult, 1.0 + 0.5 * k, 1.0, 32.0)
	FxBursts.emit(parent, FxBursts.SMOKE, at, Vector3.UP, Color(str(cfg.get("dust_color", "#6E6258"))), dust, 1.0 + k,
		1.0 + 0.8 * k * mult, 1.2)
	var shake := str(cfg.get("shake", ""))
	if shake != "" and mult <= 1.0:
		Feedback.shake_near(shake, global_position)


func _emerge() -> void:
	emerged = true
	_burst(1.0, float(cfg.get("emerge_mult", 2.0)))
	var parent := get_parent()
	if parent != null and is_inside_tree():
		FxBursts.emit(parent, FxBursts.EMBERS, global_position + Vector3.UP * 0.6, Vector3.UP, color, 16, 1.6, 1.2, 1.2)
	var shake := str(cfg.get("shake_emerge", ""))
	if shake != "":
		Feedback.shake_near(shake, global_position)
	var sound := str(cfg.get("sound_emerge", ""))
	if sound != "":
		Audio.play(sound, global_position)
