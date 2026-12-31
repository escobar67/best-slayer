extends RefCounted
## Dissolution de la dépouille d'un ennemi (2026-12-02, Claude ; GDD Feedback & juice « Mort d'un ennemi :
## dissolution »). Avant, la dépouille jouait `death`, restait 0,35 s au sol puis s'enfonçait d'un bloc de 0,9 m :
## le corps « disparaissait d'un coup ». Désormais, pendant la chute, la matière se calcine et part en morceaux
## irréguliers bordés d'un liseré clair (de la tête vers les pieds), dans un souffle de braises et de suie.
## Présentation seule (ADR-0005) : aucun effet sur la simulation, aucun tirage de hasard de jeu (le motif du bruit
## dépend d'une graine dérivée de l'identifiant du nœud).
## Réglages : assets/data/feedback.json > enemy_dissolve. Shader : assets/shaders/enemy_dissolve.gdshader.
##
## Exemple :
##   var cfg := EnemyDissolve.config(GameData.get_domain("feedback"))
##   var mats := EnemyDissolve.apply(modele, cfg, EnemyDissolve.edge_tint(couleur_du_corps, cfg), 3.0)
##   tween.tween_method(func(v: float) -> void: EnemyDissolve.set_progress(mats, v), 0.0, 1.0, cfg["duration_s"])

const SHADER := preload("res://assets/shaders/enemy_dissolve.gdshader")

## Valeurs par défaut : celles de feedback.json au 2026-12-02 (un bloc absent ou partiel garde un rendu correct).
const DEFAULTS := {
	"enabled": true, "start_frac": 0.3, "duration_s": 0.9, "sink_m": 0.12,
	"edge_width": 0.015, "char_width": 0.14, "char_strength": 0.7, "edge_energy": 0.8,
	"edge_color": "#FFE9C4", "hot_color": "#FFF1DA", "body_mix": 0.85, "char_color": "#120E0D",
	"noise_scale": 1.6, "height_bias": 0.75, "height_m": 2.0, "inside_dim": 0.3,
	"embers": 6, "ember_size": 0.9, "smoke": 4, "smoke_color": "#2B2523", "smoke_alpha": 0.35,
}


## Réglages complets : `feedback` est le domaine feedback.json ; les clés absentes prennent DEFAULTS.
static func config(feedback: Dictionary) -> Dictionary:
	var out := DEFAULTS.duplicate()
	var block: Variant = feedback.get("enemy_dissolve", {})
	if block is Dictionary:
		for key: String in block:
			if not key.begins_with("_"):
				out[key] = block[key]
	return out


## Calendrier de la dépouille (s, depuis le début du clip `death` de durée `death_len`) :
## `start` = début de la dissolution, `end` = corps entièrement dissous (la dépouille est libérée).
## Exemple : death_len 1,0 s, start_frac 0,3, duration_s 0,9 → {start 0,3, end 1,2}.
static func timeline(cfg: Dictionary, death_len: float) -> Dictionary:
	var start := maxf(death_len, 0.0) * clampf(float(cfg.get("start_frac", DEFAULTS["start_frac"])), 0.0, 1.0)
	var duration := maxf(float(cfg.get("duration_s", DEFAULTS["duration_s"])), 0.05)
	return {"start": start, "duration": duration, "end": start + duration}


## Seuil de dissolution du shader pour un avancement `progress` (0..1) : un point de valeur v < seuil a disparu.
## À 0, le seuil est sous les deux bandes (rien ne brûle) ; à 1, il vaut 1 (tout est parti).
static func threshold(progress: float, edge_width: float, char_width: float) -> float:
	return lerpf(-(edge_width + char_width), 1.0, clampf(progress, 0.0, 1.0))


## Valeur de dissolution d'un point (même formule que le shader) : `noise` 0..1, `height` hauteur relative 0..1.
static func point_value(noise: float, height: float, height_bias: float) -> float:
	return lerpf(noise, 1.0 - clampf(height, 0.0, 1.0), clampf(height_bias, 0.0, 1.0))


## Vrai si le point de valeur `value` est encore visible à l'avancement `progress`.
static func is_visible(value: float, progress: float, cfg: Dictionary) -> bool:
	return value >= threshold(progress, float(cfg.get("edge_width", 0.07)), float(cfg.get("char_width", 0.22)))


## Couleur du liseré : la couleur de braise pâle, teintée de la couleur du corps (même règle que la gerbe de mort,
## `death_burst.white_mix`) — un Faucheur brûle rosé, un Tireur verdâtre, sans jamais reprendre une couleur réservée.
static func edge_tint(body: Color, cfg: Dictionary) -> Color:
	var c := Color(str(cfg.get("edge_color", "#FFE9C4"))).lerp(body, clampf(float(cfg.get("body_mix", 0.3)), 0.0, 1.0))
	c.a = 1.0
	return c


## Matériau de dissolution reprenant l'aspect de `src` (texture peinte, teinte, rugosité, liseré).
static func make_material(src: BaseMaterial3D, cfg: Dictionary, tint: Color, pattern_seed: float) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = SHADER
	if src != null:
		m.set_shader_parameter("albedo_tex", src.albedo_texture)
		# Une texture projetée (triplanaire) n'a pas d'UV à relire ; un corps peint au sommet garde ses couleurs
		m.set_shader_parameter("use_tex", src.albedo_texture != null and not src.uv1_triplanar)
		m.set_shader_parameter("use_vertex_color", src.vertex_color_use_as_albedo)
		m.set_shader_parameter("vertex_color_srgb", src.vertex_color_is_srgb)
		m.set_shader_parameter("albedo_color", src.albedo_color)
		m.set_shader_parameter("roughness", src.roughness)
		m.set_shader_parameter("metallic", src.metallic)
		m.set_shader_parameter("specular", src.metallic_specular)
		m.set_shader_parameter("rim", src.rim if src.rim_enabled else 0.0)
		m.set_shader_parameter("rim_tint", src.rim_tint)
	else:
		m.set_shader_parameter("use_tex", false)
	m.set_shader_parameter("edge_color", tint)
	m.set_shader_parameter("hot_color", Color(str(cfg.get("hot_color", "#FFF1DA"))))
	m.set_shader_parameter("char_color", Color(str(cfg.get("char_color", "#120E0D"))))
	for key: String in ["edge_energy", "edge_width", "char_width", "char_strength", "noise_scale", "height_bias",
			"height_m", "inside_dim"]:
		m.set_shader_parameter(key, float(cfg.get(key, DEFAULTS[key])))
	m.set_shader_parameter("seed", pattern_seed)
	m.set_shader_parameter("progress", 0.0)
	return m


## Remplace le matériau de chaque surface des maillages sous `root` par un matériau de dissolution (aspect identique
## à avancement 0 : aucun saut visible au changement). Renvoie les matériaux créés, à piloter par `set_progress`. Les
## surfaces qui partageaient une matière partagent sa version dissoute (un Volant : 45 maillages, moins de 10 matières).
static func apply(root: Node, cfg: Dictionary, tint: Color, pattern_seed: float) -> Array[ShaderMaterial]:
	var out: Array[ShaderMaterial] = []
	if root == null:
		return out
	var made := {}
	var meshes: Array[Node] = root.find_children("*", "MeshInstance3D", true, false)
	if root is MeshInstance3D:
		meshes.push_front(root)
	for node: Node in meshes:
		var mi := node as MeshInstance3D
		if mi.mesh == null or not mi.visible:
			continue
		for i in mi.mesh.get_surface_count():
			var src: Material = mi.get_surface_override_material(i)
			if src == null:
				src = mi.mesh.surface_get_material(i)
			if not made.has(src):
				made[src] = make_material(src as BaseMaterial3D, cfg, tint, pattern_seed)
				out.append(made[src])
			mi.set_surface_override_material(i, made[src])
	return out


## Avance la dissolution de tous les matériaux de `mats` (0..1).
static func set_progress(mats: Array, progress: float) -> void:
	var p := clampf(progress, 0.0, 1.0)
	for m: ShaderMaterial in mats:
		if m != null:
			m.set_shader_parameter("progress", p)


## Axe « pieds → tête » actuel d'un corps riggé, relatif à `origin` (monde) : vecteur de l'origine vers l'os le plus
## haut de la pose de repos (la tête), dont la longueur est la hauteur du corps. Vector3.ZERO sans squelette.
## Suivi à chaque image de la dissolution : un corps qui tombe continue de partir de la tête.
static func body_axis(skeleton: Skeleton3D, origin: Vector3) -> Vector3:
	if skeleton == null or skeleton.get_bone_count() == 0:
		return Vector3.ZERO
	var top := int(skeleton.get_meta(&"dissolve_top_bone", -1))
	if top < 0:
		var best := -INF
		for i in skeleton.get_bone_count():
			var y := skeleton.get_bone_global_rest(i).origin.y
			if y > best:
				best = y
				top = i
		skeleton.set_meta(&"dissolve_top_bone", top)
	return (skeleton.global_transform * skeleton.get_bone_global_pose(top).origin) - origin


## Oriente la dissolution selon `axis` (voir body_axis) ; un axe nul garde la verticale et la hauteur des réglages.
static func set_axis(mats: Array, axis: Vector3) -> void:
	if axis.length() < 0.05:
		return
	for m: ShaderMaterial in mats:
		if m != null:
			m.set_shader_parameter("up_dir", axis.normalized())
			m.set_shader_parameter("height_m", axis.length())


## Pieds du corps dans le monde quand la dépouille n'est plus à l'endroit de sa mort (pantin projeté).
static func set_origin(mats: Array, feet: Vector3) -> void:
	for m: ShaderMaterial in mats:
		if m != null:
			m.set_shader_parameter("use_origin", true)
			m.set_shader_parameter("origin_world", feet)


## Graine du motif propre à une dépouille (hachage de l'identifiant d'instance, jamais un flux de hasard de jeu).
static func seed_for(id: int) -> float:
	return float(absi(id) % 997) * 0.731
