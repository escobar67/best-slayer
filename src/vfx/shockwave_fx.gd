extends RefCounted
## Onde de choc des boss (anneau à sauter, boss_base.gd > spawn_shockwave) : le sol se soulève en une vague de pierre
## qui court vers l'extérieur, crête fendue de braise, éclats et poussière projetés le long du front.
## Remplace le tore orange uni (retour de Juan David du 2026-12-10 : « une vraie vague sur le sol qu'il faille esquiver »).
## La crête visible a la largeur et la hauteur du coup : touché seulement dans la bande `width`, au sol (sous `height`).
## Purement visuel : le coup reste décidé par boss_base.gd (BossRules.ring_hits).
##
## Exemple : `var node := ShockwaveFx.make(get_parent(), centre, 16.0, 1.2, 0.6, Color(1.0, 0.54, 0.12))`
## puis à chaque image `ShockwaveFx.advance(node, rayon, t_normalise)`.

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")

const SHADER := """
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque, shadows_disabled;

uniform float radius = 1.0;
uniform float half_width = 0.6;
uniform float height = 0.6;
uniform float fade = 1.0;
uniform vec3 stone : source_color = vec3(0.16, 0.14, 0.13);
uniform vec3 ember : source_color = vec3(1.0, 0.54, 0.12);
uniform float ember_energy = 3.0;

varying float crest;
varying vec2 wpos;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}

// Profil de la vague : front raide à l'extérieur, pente douce derrière (le sol est poussé vers l'avant)
float profile(float d) {
	float x = (d - radius) / half_width;
	if (x > 1.0 || x < -1.6) return 0.0;
	float k = x > 0.0 ? 1.0 - x * x : 1.0 - (x / 1.6) * (x / 1.6);
	return k * k;
}

void vertex() {
	float d = length(VERTEX.xz);
	wpos = VERTEX.xz;
	float rough = 0.75 + 0.5 * noise(VERTEX.xz * 1.7);
	crest = profile(d) * fade;
	VERTEX.y += crest * height * rough;
	// Les blocs soulevés basculent vers l'extérieur : normale penchée par la pente
	vec2 dir = d > 0.001 ? VERTEX.xz / d : vec2(0.0);
	float slope = (profile(d + 0.05) - profile(d - 0.05)) * height * fade * 10.0;
	NORMAL = normalize(vec3(-dir.x * slope, 1.0, -dir.y * slope));
}

void fragment() {
	// Bord découpé au pixel (pas au sommet) : pas d'escalier le long de l'anneau
	if (profile(length(wpos)) * fade < 0.03) discard;
	float n = noise(wpos * 2.3);
	float cracks = smoothstep(0.55, 0.9, noise(wpos * 5.0 + vec2(radius * 0.7)));
	ALBEDO = stone * (0.7 + 0.6 * n);
	ROUGHNESS = 0.95;
	// Braise dans les fissures du sommet de la crête
	EMISSION = ember * ember_energy * cracks * smoothstep(0.45, 1.0, crest);
}
"""

static var _shader: Shader


## Vague prête (invisible tant que `advance` ne l'a pas lancée) : centre au sol, rayon maximal `r1` m, largeur de la
## bande touchée `width` m, hauteur de crête `height` m (= hauteur de saut qui l'évite), braise `color`.
static func make(parent: Node, center: Vector3, r1: float, width: float, height: float, color: Color) -> MeshInstance3D:
	if _shader == null:
		_shader = Shader.new()
		_shader.code = SHADER
	var plane := PlaneMesh.new()
	var size := 2.0 * (r1 + width * 1.6)
	plane.size = Vector2(size, size)
	# Un sommet tous les 25 cm environ : crête lisse même à grand rayon
	var steps := clampi(ceili(size / 0.25), 32, 160)
	plane.subdivide_width = steps
	plane.subdivide_depth = steps
	var mat := ShaderMaterial.new()
	mat.shader = _shader
	mat.set_shader_parameter("half_width", width * 0.5)
	mat.set_shader_parameter("height", height)
	mat.set_shader_parameter("ember", Vector3(color.r, color.g, color.b))
	var node := MeshInstance3D.new()
	node.mesh = plane
	node.material_override = mat
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	# Boîte englobante élargie : le déplacement des sommets sort de la boîte plate du plan
	node.extra_cull_margin = height + 1.0
	parent.add_child(node)
	node.global_position = Vector3(center.x, 0.02, center.z)
	node.visible = false
	node.set_meta(&"wave_cfg", {"width": width, "height": height, "color": color, "debris_t": 0.0})
	return node


## Avance la vague au rayon `radius` (`k` = part du trajet faite, 0..1 : la crête s'affaisse sur la fin) ; jette des
## éclats et de la poussière le long du front, `delta` s après l'appel précédent.
static func advance(node: MeshInstance3D, radius: float, k: float, delta: float) -> void:
	if not is_instance_valid(node):
		return
	node.visible = true
	var mat := node.material_override as ShaderMaterial
	mat.set_shader_parameter("radius", radius)
	mat.set_shader_parameter("fade", clampf((1.0 - k) / 0.25, 0.0, 1.0) * clampf(k / 0.05 + 0.3, 0.0, 1.0))
	var cfg: Dictionary = node.get_meta(&"wave_cfg")
	cfg["debris_t"] = float(cfg["debris_t"]) - delta
	if float(cfg["debris_t"]) > 0.0 or k >= 0.9:
		return
	cfg["debris_t"] = 0.06
	# Éclats répartis sur le front, plus nombreux quand l'anneau grandit (même densité par mètre)
	var count := clampi(roundi(radius * 0.8), 3, 12)
	# Départ qui tourne avec le rayon (nombre d'or) : éclats décalés d'une salve à l'autre, sans tirage aléatoire
	var start := fposmod(radius * 2.399963, TAU)
	var center := node.global_position
	var stone := Color(0.42, 0.39, 0.36)
	for i in count:
		var a := start + TAU * float(i) / float(count)
		var dir := Vector3(cos(a), 0.0, sin(a))
		var at := center + dir * (radius + float(cfg["width"]) * 0.3) + Vector3(0.0, float(cfg["height"]) * 0.6, 0.0)
		FxBursts.emit(node.get_parent(), FxBursts.DEBRIS, at, (Vector3.UP * 1.4 + dir).normalized(), stone, 2, 0.6, 0.9, 0.6)
		if i % 2 == 0:
			FxBursts.emit(node.get_parent(), FxBursts.SMOKE, at, (Vector3.UP + dir * 0.6).normalized(),
					Color(0.36, 0.33, 0.30, 0.8), 1, 0.6, 1.1, 0.7)
	if count > 0:
		var a := start
		FxBursts.emit(node.get_parent(), FxBursts.SPARKS, center + Vector3(cos(a), 0.0, sin(a)) * radius
				+ Vector3(0.0, float(cfg["height"]), 0.0), Vector3.UP, cfg["color"], 4, 0.8)
