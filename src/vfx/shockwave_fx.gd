extends RefCounted
## Onde de choc des boss (anneau à sauter, boss_base.gd > spawn_shockwave) : le sol se soulève en une vague qui court
## vers l'extérieur, crête fendue de fissures incandescentes, éclats, poussière et étincelles projetés le long du front.
## Remplace le tore orange uni (retour de Juan David du 2026-12-10 : « une vraie vague sur le sol qu'il faille esquiver »).
##
## Audit extérieur du 2026-12-13 (production/audits/2026-12-13-ondes-boss.md) :
##  - P0-7/P0-8 : la vague visible couvre EXACTEMENT la bande qui frappe ([rayon − l/2 ; rayon + l/2]) et reste pleine
##    tant qu'elle frappe ; elle ne retombe qu'après (`retire`, sans dégâts). Liseré de poussière claire sur le front.
##  - P1-9 : une signature de matière par boss (`feedback.json > boss_impacts > signatures`) : pierre de forge,
##    ferraille, fonte, éclat astral, bile.
##  - P1-10 : fissures cellulaires tangentes au front (plus de « taches de léopard »), qui flambent au passage puis
##    refroidissent.
##  - P1-11/P1-12 : un ruban (≈ 3 k triangles) au lieu d'un plan de 50 k ; un émetteur de particules par vague, en
##    anneau qui suit le front (plus de gerbes affamées par le réservoir commun).
## Purement visuel : le coup reste décidé par boss_base.gd (BossRules.ring_hits). Chez l'invité, la vague est rejouée par
## ses paramètres (`play`, événement réseau « shock »), jamais envoyée comme nœud (ADR-0005).
##
## Exemple : `var node := ShockwaveFx.make(get_parent(), centre, 16.0, 1.2, 0.54, "forge")`
## puis à chaque image `ShockwaveFx.advance(node, rayon, t_normalise, delta)`, et `ShockwaveFx.retire(node)` à la fin.

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const GameData := preload("res://src/core/game_data.gd")

const SHADER := """
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque, shadows_disabled;

uniform float radius = 1.0;
uniform float half_width = 0.6;
uniform float height = 0.6;
uniform float fade = 1.0;
uniform vec3 stone : source_color = vec3(0.16, 0.14, 0.13);
uniform vec3 ember : source_color = vec3(1.0, 0.54, 0.12);
uniform vec3 dust_rim : source_color = vec3(0.62, 0.58, 0.54);
uniform float ember_energy = 3.0;
uniform float molten = 0.0;
uniform float metal = 0.0;
uniform float crack_scale = 1.0;

varying float crest;
varying float across;
varying vec2 wpos;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
vec2 hash2(vec2 p) {
	return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}
float noise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}
// Bord des cellules (F2 − F1) : des fissures nettes, jamais des taches
float cells(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	float d1 = 8.0, d2 = 8.0;
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			vec2 g = vec2(float(x), float(y));
			vec2 o = hash2(i + g);
			float d = length(g + o - f);
			if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) { d2 = d; }
		}
	}
	return d2 - d1;
}

// Profil de la vague sur la bande qui frappe (x = -1 dos, +1 front) : front raide, dos plus doux, nul aux deux bords
float profile(float x) {
	if (x > 1.0 || x < -1.0) return 0.0;
	return (1.0 - smoothstep(0.35, 1.0, x)) * smoothstep(-1.0, -0.15, x);
}

void vertex() {
	// Ruban : VERTEX.xz = direction (cercle unité), UV.y = position dans la bande (0 dos, 1 front)
	vec2 dir = normalize(VERTEX.xz);
	across = UV.y * 2.0 - 1.0;
	vec2 p = dir * max(radius + across * half_width, 0.0);
	wpos = p;
	float rough = 0.75 + 0.5 * noise(p * 1.7);
	crest = profile(across) * fade;
	VERTEX = vec3(p.x, crest * height * rough, p.y);
	// Les blocs soulevés basculent vers l'extérieur : normale penchée par la pente
	float slope = (profile(across + 0.05) - profile(across - 0.05)) / (0.1 * half_width) * height * fade;
	NORMAL = normalize(vec3(-dir.x * slope, 1.0, -dir.y * slope));
}

void fragment() {
	if (fade < 0.02) discard;
	float d = length(wpos);
	float ang = atan(wpos.y, wpos.x);
	float n = noise(wpos * 2.3);
	// Cellules étirées le long du front : fissures surtout tangentielles (jamais en racines)
	vec2 cp = vec2(ang * d * 0.55, (d - radius * 0.35) * 2.4) * crack_scale;
	float crack = 1.0 - smoothstep(0.03, 0.09, cells(cp));
	// Fissures coupées en tronçons courts (captures du 2026-12-13 : un réseau continu se lisait comme des éclairs en
	// racine sur un anneau lumineux, interdit par la règle « sol sans cercles »)
	crack *= smoothstep(0.45, 0.68, noise(cp * 0.6 + vec2(3.1, 7.7)));
	// Chaleur : flambe sur le front, refroidit vers le dos
	float heat = mix(0.25, 1.6, smoothstep(-1.0, 0.7, across));
	vec3 hot = mix(ember * 0.35, ember, clamp(heat - 0.3, 0.0, 1.0));
	vec3 base = stone * (0.7 + 0.6 * n);
	// Liseré de poussière claire sur le front : la limite exacte qu'on saute
	float rim = smoothstep(0.72, 0.98, across) * fade;
	rim *= smoothstep(0.25, 0.6, noise(vec2(ang * d * 0.7, 1.3)));   // poussière par paquets, jamais un liseré continu
	ALBEDO = mix(base, dust_rim, rim * 0.75);
	METALLIC = metal;
	ROUGHNESS = mix(0.95, 0.45, metal);
	EMISSION = hot * ember_energy * heat * (crack * smoothstep(0.15, 0.7, crest) + molten * crest * 0.55) * (1.0 - rim);
}
"""

const RIBBON_SEGMENTS := 160
const RIBBON_ROWS := 10

static var _shader: Shader
static var _ribbon: ArrayMesh


## Réglages communs (`feedback.json > boss_impacts`) : {} si absents.
static func settings() -> Dictionary:
	return GameData.get_domain("feedback").get("boss_impacts", {})


## Signature de matière `sig` (`boss_impacts > signatures`) ; la forge par défaut.
static func signature(sig: String) -> Dictionary:
	var all: Dictionary = settings().get("signatures", {})
	return all.get(sig, all.get("forge", {}))


## Vague prête (invisible tant que `advance` ne l'a pas lancée) : centre au sol, rayon maximal `r1` m, largeur de la
## bande touchée `width` m, hauteur de crête `height` m (sous la hauteur de saut qui l'évite), matière `sig`.
## `event` non vide : l'effet est marqué pour être rejoué chez les invités (`fx_event`, host_replicator.gd).
## `sig` peut aussi être une couleur (appels des morts de boss, vague décorative sans dégâts) : la vague prend alors la
## signature « poussiere » (crête basse, poussière qui roule, braise de cette couleur) et s'efface d'elle-même sur la
## fin de son trajet. Audit P1-21 : une vague inoffensive ne doit pas ressembler à celle qu'il faut sauter.
static func make(parent: Node, center: Vector3, r1: float, width: float, height: float, sig: Variant = "forge",
		event: Array = []) -> MeshInstance3D:
	if _shader == null:
		_shader = Shader.new()
		_shader.code = SHADER
	var decor := sig is Color
	var look := signature("poussiere") if decor else signature(str(sig))
	if decor:
		look = look.duplicate()
		look["ember"] = "#" + (sig as Color).to_html(false)
		height *= float(look.get("height_mult", 0.4))
	var mat := ShaderMaterial.new()
	mat.shader = _shader
	mat.set_shader_parameter("half_width", width * 0.5)
	mat.set_shader_parameter("height", height)
	mat.set_shader_parameter("stone", _rgb(look.get("stone", "#2B2622")))
	mat.set_shader_parameter("ember", _rgb(look.get("ember", "#FF7A1A")))
	mat.set_shader_parameter("dust_rim", _rgb(look.get("rim", "#9E958C")))
	mat.set_shader_parameter("ember_energy", float(look.get("ember_energy", 3.0)))
	mat.set_shader_parameter("molten", float(look.get("molten", 0.0)))
	mat.set_shader_parameter("metal", float(look.get("metal", 0.0)))
	mat.set_shader_parameter("crack_scale", float(look.get("crack_scale", 1.0)))
	var node := MeshInstance3D.new()
	node.mesh = ribbon()
	node.material_override = mat
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	# Le ruban est déplacé par le shader : boîte englobante à la taille finale
	var reach := r1 + width
	node.custom_aabb = AABB(Vector3(-reach, -0.5, -reach), Vector3(reach * 2.0, height + 1.5, reach * 2.0))
	node.add_to_group(&"fx")
	if not event.is_empty():
		node.set_meta(&"fx_event", event)
	node.set_meta(&"wave_cfg", {"width": width, "height": height, "decor": decor})
	parent.add_child(node)
	node.global_position = Vector3(center.x, 0.02, center.z)
	node.visible = false
	_add_front(node, look, width, height)
	return node


## Ruban partagé : `RIBBON_SEGMENTS` × `RIBBON_ROWS` quads, cercle unité, UV.y = position dans la bande.
static func ribbon() -> ArrayMesh:
	if _ribbon != null:
		return _ribbon
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for s in RIBBON_SEGMENTS + 1:
		var a := TAU * float(s) / float(RIBBON_SEGMENTS)
		for r in RIBBON_ROWS + 1:
			st.set_uv(Vector2(float(s) / float(RIBBON_SEGMENTS), float(r) / float(RIBBON_ROWS)))
			st.set_normal(Vector3.UP)
			st.add_vertex(Vector3(cos(a), 0.0, sin(a)))
	var row := RIBBON_ROWS + 1
	for s in RIBBON_SEGMENTS:
		for r in RIBBON_ROWS:
			var i := s * row + r
			st.add_index(i)
			st.add_index(i + row)
			st.add_index(i + 1)
			st.add_index(i + 1)
			st.add_index(i + row)
			st.add_index(i + row + 1)
	_ribbon = st.commit()
	return _ribbon


## Avance la vague au rayon `radius` (`k` = part du trajet faite, 0..1). Elle reste pleine jusqu'au bout : c'est
## `retire` qui la fait retomber, une fois qu'elle ne frappe plus. `delta` est gardé pour l'appelant (compatibilité).
static func advance(node: MeshInstance3D, radius: float, k: float, _delta := 0.0) -> void:
	if not is_instance_valid(node):
		return
	node.visible = true
	var mat := node.material_override as ShaderMaterial
	mat.set_shader_parameter("radius", radius)
	var cfg: Dictionary = node.get_meta(&"wave_cfg")
	# Montée très brève au départ (le sol se soulève), puis crête pleine tant que la vague frappe ; une vague décorative
	# (mort de boss) s'efface d'elle-même sur son dernier quart
	var fade := clampf(k / 0.04, 0.35, 1.0)
	if bool(cfg.get("decor", false)):
		fade *= clampf((1.0 - k) / 0.25, 0.0, 1.0)
	mat.set_shader_parameter("fade", fade)
	for p: GPUParticles3D in node.get_meta(&"front", []):
		if is_instance_valid(p):
			var pm := p.process_material as ParticleProcessMaterial
			pm.emission_ring_radius = radius + float(cfg["width"]) * 0.45
			pm.emission_ring_inner_radius = maxf(radius - float(cfg["width"]) * 0.2, 0.0)
			p.emitting = k < 0.97


## La vague a fini de frapper : elle retombe en poussière en `fade_out_s` s (`boss_impacts > wave`), puis disparaît.
static func retire(node: MeshInstance3D) -> void:
	if not is_instance_valid(node):
		return
	for p: GPUParticles3D in node.get_meta(&"front", []):
		if is_instance_valid(p):
			p.emitting = false
	var mat := node.material_override as ShaderMaterial
	var span := float((settings().get("wave", {}) as Dictionary).get("fade_out_s", 0.15))
	var tw := node.create_tween()
	tw.tween_method(func(f: float) -> void: mat.set_shader_parameter("fade", f), 1.0, 0.0, span)
	# Les dernières particules du front finissent leur vol avant que le nœud parte
	tw.tween_interval(1.0)
	tw.tween_callback(node.queue_free)


## Vague autonome (invités, effets sans dégâts) : de `r0` à `r1` m en `dur` s après `delay` s, puis retombée.
static func play(parent: Node, center: Vector3, r0: float, r1: float, dur: float, width: float, height: float,
		sig := "forge", delay := 0.0) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var start := func() -> void:
		if not is_instance_valid(parent) or not parent.is_inside_tree():
			return
		var node := make(parent, center, r1, width, height, sig)
		var tw := node.create_tween()
		tw.tween_method(func(k: float) -> void: advance(node, lerpf(r0, r1, k), k), 0.0, 1.0, maxf(dur, 0.05))
		tw.tween_callback(func() -> void: retire(node))
	if delay > 0.0:
		parent.get_tree().create_timer(delay, false).timeout.connect(start)
	else:
		start.call()


# Émetteurs du front : éclats de la matière, poussière, étincelles ; un anneau qui suit la crête (local_coords faux :
# les particules restent où elles sont nées)
static func _add_front(node: MeshInstance3D, look: Dictionary, width: float, height: float) -> void:
	var wave: Dictionary = settings().get("wave", {})
	var list: Array = []
	var debris := str(look.get("debris", "debris"))
	var kinds := [[_kind(debris), _color(look.get("debris_color", "#5E564F")), int(wave.get("debris_amount", 56)),
			Vector2(3.0, 7.0), 0.75]]
	kinds.append([FxBursts.SMOKE, _color(look.get("dust", "#6E655C"), 0.7), int(wave.get("dust_amount", 28)),
			Vector2(0.6, 1.8), 1.1])
	if float(look.get("sparks", 0.0)) > 0.0:
		kinds.append([FxBursts.SPARKS, _color(look.get("ember", "#FF7A1A")), int(float(look.get("sparks", 0.0)) * 40.0),
				Vector2(4.0, 9.0), 0.4])
	for k: Array in kinds:
		var p := make_emitter(int(k[0]), 1.5)
		p.amount = maxi(int(k[2]), 4)
		p.one_shot = false
		p.explosiveness = 0.0
		p.emitting = false
		p.lifetime = float(FxBursts.PRESETS[int(k[0])]["life"]) * float(k[4])
		p.visibility_aabb = AABB(Vector3(-30, -2, -30), Vector3(60, 10, 60))
		var pm := p.process_material as ParticleProcessMaterial
		pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_RING
		pm.emission_ring_axis = Vector3.UP
		pm.emission_ring_height = 0.05
		pm.emission_ring_radius = 1.0
		pm.emission_ring_inner_radius = 0.8
		pm.direction = Vector3.UP
		pm.spread = 25.0
		var v: Vector2 = k[3]
		pm.initial_velocity_min = v.x
		pm.initial_velocity_max = v.y
		# Projetés vers l'extérieur, dans le sens de la vague
		if "radial_velocity_min" in pm:
			pm.set("radial_velocity_min", v.x * 0.5)
			pm.set("radial_velocity_max", v.y * 0.6)
		pm.color = k[1]
		node.add_child(p)
		p.position = Vector3(0.0, height * 0.5 + width * 0.05, 0.0)
		list.append(p)
	node.set_meta(&"front", list)


## Émetteur `FxBursts` de type `kind` créé hors réservoir, à la taille de particule de son préréglage × `mult`
## (`_make` laisse l'échelle à 1 : des éclats d'1 m, boîtes plein écran sur les captures du 2026-12-13).
static func make_emitter(kind: int, mult := 1.0) -> GPUParticles3D:
	var p := FxBursts._make(kind)
	var s: Array = FxBursts.PRESETS[kind]["size"]
	var pm := p.process_material as ParticleProcessMaterial
	pm.scale_min = float(s[0]) * mult
	pm.scale_max = float(s[1]) * mult
	return p


static func _kind(name: String) -> int:
	match name:
		"scrap":
			return FxBursts.SCRAP
		"embers":
			return FxBursts.EMBERS
		"smoke":
			return FxBursts.SMOKE
	return FxBursts.DEBRIS


static func _rgb(v: Variant) -> Vector3:
	var c := Color(str(v))
	return Vector3(c.r, c.g, c.b)


static func _color(v: Variant, alpha := 1.0) -> Color:
	var c := Color(str(v))
	c.a = alpha
	return c
