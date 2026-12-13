extends RefCounted
## Gerbes de particules GPU des effets AAA (chantier « attaques AAA », 2026-11-23) : étincelles d'acier étirées dans le
## sens de la vitesse, braises d'énergie, fumée animée, éclats en étoile, débris de pierre et de ferraille éclairés.
## Les émetteurs sont RÉUTILISÉS : un réservoir par scène et par type (au plus `POOL_MAX`), rangé sous un nœud du
## parent ; une gerbe demandée quand tous sont occupés est simplement omise (budget ADR-0012). Aucun nœud créé par
## coup une fois le réservoir rempli.
## Présentation seulement (ADR-0005) : le hasard des particules est celui du GPU, jamais un flux de hasard de jeu.
##
## Exemple : `FxBursts.emit(get_parent(), FxBursts.SPARKS, point, sens, Color("#40F2D9"), 14)`

const PARTICLE_SHADER := preload("res://assets/shaders/fx_particle.gdshader")
const SMOKE_SHADER := preload("res://assets/shaders/fx_particle_smoke.gdshader")
const TEX_SHARDS := preload("res://assets/vfx/textures/fx_shards.png")
const TEX_FLARE := preload("res://assets/vfx/textures/fx_flare.png")
const TEX_SMOKE := preload("res://assets/vfx/textures/fx_smoke.png")
const FxFreeze := preload("res://src/vfx/aaa/fx_freeze.gd")
const RockMesh := preload("res://src/vfx/rock_mesh.gd")
const ROCK_SHADER := preload("res://assets/shaders/fx_fissure_rock.gdshader")
const STONE_TEX := preload("res://assets/textures/arena/pierre_albedo.png")

## ROCK (2026-12-13) : gros éclats de basalte chauds (fissures du Fissureur), qui rougeoient et refroidissent en vol.
enum { SPARKS, EMBERS, SMOKE, FLARE, DEBRIS, SCRAP, ROCK }

const POOL_MAX := 10
const POOL_META := &"fx_bursts_pool"

## Réglages de base par type : [quantité max, vie (s), vitesse min, vitesse max, gravité, étalement (°), taille min, max]
const PRESETS := {
	SPARKS: {"amount": 28, "life": 0.42, "v": [6.0, 15.0], "gravity": -16.0, "spread": 38.0, "size": [0.06, 0.12],
		"damping": 6.0},
	EMBERS: {"amount": 20, "life": 0.9, "v": [0.8, 3.2], "gravity": 1.2, "spread": 180.0, "size": [0.08, 0.16],
		"damping": 2.5},
	SMOKE: {"amount": 10, "life": 1.0, "v": [0.8, 2.6], "gravity": 0.6, "spread": 70.0, "size": [1.0, 2.0],
		"damping": 3.0},
	FLARE: {"amount": 2, "life": 0.16, "v": [0.0, 0.0], "gravity": 0.0, "spread": 0.0, "size": [1.0, 1.0],
		"damping": 0.0},
	DEBRIS: {"amount": 14, "life": 0.75, "v": [4.0, 9.0], "gravity": -20.0, "spread": 55.0, "size": [0.06, 0.16],
		"damping": 0.5},
	ROCK: {"amount": 10, "life": 0.95, "v": [3.0, 7.0], "gravity": -18.0, "spread": 40.0, "size": [0.12, 0.26],
		"damping": 0.3},
	SCRAP: {"amount": 14, "life": 0.7, "v": [5.0, 11.0], "gravity": -20.0, "spread": 50.0, "size": [0.04, 0.1],
		"damping": 0.5},
}

static var _box: BoxMesh
static var _rock: ArrayMesh
static var _stone_rock: ShaderMaterial
static var _hot_rock: ShaderMaterial
static var _quad: QuadMesh
static var _stone: StandardMaterial3D
static var _iron: StandardMaterial3D


## Lance une gerbe de `count` particules (borné à la quantité max du type) au point `pos`, vers `dir` (le cône
## d'étalement est autour de `dir` ; Vector3.UP par défaut). `speed`, `size` et `life` multiplient les réglages de base ;
## `spread_deg` ≥ 0 remplace l'étalement du type pour cette gerbe (impact > aaa > spread_deg), sinon celui du type.
## Renvoie vrai si la gerbe est partie.
static func emit(parent: Node, kind: int, pos: Vector3, dir: Vector3, color: Color, count: int, speed := 1.0,
		size := 1.0, life := 1.0, spread_deg := -1.0) -> bool:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return false
	var p := _take(parent, kind)
	if p == null or not p.is_inside_tree():
		return false
	var cfg: Dictionary = PRESETS[kind]
	var pm := p.process_material as ParticleProcessMaterial
	var d := dir.normalized() if dir.length() > 0.01 else Vector3.UP
	pm.direction = d
	# Émetteur réutilisé : l'étalement est toujours réécrit (sinon une gerbe étroite resterait étroite pour la suivante)
	pm.spread = spread_deg if spread_deg >= 0.0 else float(cfg["spread"])
	var v: Array = cfg["v"]
	pm.initial_velocity_min = float(v[0]) * speed
	pm.initial_velocity_max = float(v[1]) * speed
	var s: Array = cfg["size"]
	pm.scale_min = float(s[0]) * size
	pm.scale_max = float(s[1]) * size
	pm.color = color
	p.lifetime = float(cfg["life"]) * life
	p.amount_ratio = emit_ratio(p.amount, count)
	p.global_position = pos
	p.restart()
	FxFreeze.mark(p)   # suit l'arrêt sur image (constat 16)
	return true


## Part de `amount` à émettre pour que la gerbe compte exactement `count` particules (bornée à `amount`).
## Calculée sur la quantité RÉELLE de l'émetteur, jamais sur le préréglage : relever le plafond d'un type
## (SPARKS 24 → 28 le 2026-12-03) ne change pas le nombre émis par les appelants existants.
##   FxBursts.emit_ratio(28, 20) * 28 == 20
static func emit_ratio(amount: int, count: int) -> float:
	if amount <= 0:
		return 0.0
	return clampf(float(count) / float(amount), 0.0, 1.0)


## Nombre d'émetteurs créés dans la scène de `parent` (tests, diagnostic).
static func pool_size(parent: Node) -> int:
	var holder := _holder(parent, false)
	return holder.get_child_count() if holder != null else 0


static func _holder(parent: Node, create: bool) -> Node3D:
	var host: Node = parent.get_tree().current_scene if parent.get_tree().current_scene != null else parent
	if host.has_meta(POOL_META):
		var kept: Variant = host.get_meta(POOL_META)
		if is_instance_valid(kept) and (kept as Node).get_parent() == host:
			return kept
		# Réservoir resté hors de l'arbre (ajout refusé) : on le jette, sinon chaque gerbe suivante plaçait un émetteur
		# hors de l'arbre (erreurs `!is_inside_tree()` en combat, audit du 2026-11-30)
		if is_instance_valid(kept) and (kept as Node).get_parent() == null:
			(kept as Node).free()
		host.remove_meta(POOL_META)
	# Scène encore en train de préparer ses enfants : `add_child()` serait refusé ; la gerbe est omise
	if not create or not host.is_node_ready():
		return null
	var holder := Node3D.new()
	holder.name = "FxBurstsPool"
	host.add_child(holder)
	host.set_meta(POOL_META, holder)
	return holder


static func _take(parent: Node, kind: int) -> GPUParticles3D:
	var holder := _holder(parent, true)
	if holder == null:
		return null
	var count := 0
	for c in holder.get_children():
		if int(c.get_meta(&"kind", -1)) != kind:
			continue
		count += 1
		if not (c as GPUParticles3D).emitting:
			return c
	if count >= POOL_MAX:
		return null
	var p := _make(kind)
	holder.add_child(p)
	return p


static func _make(kind: int) -> GPUParticles3D:
	var cfg: Dictionary = PRESETS[kind]
	var p := GPUParticles3D.new()
	p.set_meta(&"kind", kind)
	p.amount = int(cfg["amount"])
	p.one_shot = true
	p.emitting = false
	p.explosiveness = 1.0
	p.local_coords = false
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.visibility_aabb = AABB(Vector3(-6, -3, -6), Vector3(12, 9, 12))
	var pm := ParticleProcessMaterial.new()
	pm.spread = float(cfg["spread"])
	pm.gravity = Vector3(0.0, float(cfg["gravity"]), 0.0)
	pm.damping_min = float(cfg["damping"]) * 0.6
	pm.damping_max = float(cfg["damping"])
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_SPHERE
	pm.emission_sphere_radius = 0.08
	p.process_material = pm
	var fade := Gradient.new()
	if _quad == null:
		_quad = QuadMesh.new()
		_quad.size = Vector2(1.0, 1.0)
	match kind:
		SPARKS:
			pm.particle_flag_align_y = true
			fade.set_color(0, Color(1, 1, 1, 1))
			fade.set_color(1, Color(1, 1, 1, 0))
			pm.scale_curve = _curve([Vector2(0, 1.0), Vector2(1, 0.2)])
			p.draw_pass_1 = _quad
			p.material_override = _particle_mat(0, TEX_SHARDS, 4.5)
		EMBERS:
			fade.set_color(0, Color(1, 1, 1, 0))
			fade.add_point(0.12, Color(1, 1, 1, 1))
			fade.set_color(fade.get_point_count() - 1, Color(1, 1, 1, 0))
			pm.turbulence_enabled = true
			pm.turbulence_noise_strength = 0.6
			pm.turbulence_noise_scale = 2.5
			pm.scale_curve = _curve([Vector2(0, 0.4), Vector2(0.15, 1.0), Vector2(1, 0.3)])
			p.draw_pass_1 = _quad
			p.material_override = _particle_mat(1, null, 3.2)
		SMOKE:
			fade.set_color(0, Color(1, 1, 1, 0.55))
			fade.set_color(1, Color(1, 1, 1, 0.0))
			pm.angle_min = -180.0
			pm.angle_max = 180.0
			pm.scale_curve = _curve([Vector2(0, 0.5), Vector2(1, 1.6)])
			p.draw_pass_1 = _quad
			var m := ShaderMaterial.new()
			m.shader = SMOKE_SHADER
			m.set_shader_parameter("tex", TEX_SMOKE)
			m.set_shader_parameter("shape", 2)
			m.set_shader_parameter("energy", 2.2)
			p.material_override = m
		FLARE:
			pm.emission_sphere_radius = 0.0
			pm.angle_min = -40.0
			pm.angle_max = 40.0
			fade.set_color(0, Color(1, 1, 1, 1))
			fade.set_color(1, Color(1, 1, 1, 0))
			pm.scale_curve = _curve([Vector2(0, 0.35), Vector2(0.18, 1.0), Vector2(1, 0.6)])
			p.draw_pass_1 = _quad
			p.material_override = _particle_mat(3, TEX_FLARE, 4.0)
		DEBRIS, SCRAP:
			if _box == null:
				_box = BoxMesh.new()
				_box.size = Vector3(1.0, 0.55, 0.8)
				_stone = StandardMaterial3D.new()
				_stone.albedo_color = Color(0.22, 0.23, 0.26)
				_stone.roughness = 0.9
				_stone.vertex_color_use_as_albedo = false
				_iron = StandardMaterial3D.new()
				_iron.albedo_color = Color(0.62, 0.32, 0.17)
				_iron.metallic = 0.7
				_iron.roughness = 0.4
			pm.angular_velocity_min = -720.0
			pm.angular_velocity_max = 720.0
			pm.particle_flag_rotate_y = true
			fade.set_color(0, Color(1, 1, 1, 1))
			fade.set_color(1, Color(1, 1, 1, 1))
			pm.scale_curve = _curve([Vector2(0, 1.0), Vector2(0.7, 1.0), Vector2(1, 0.0)])
			# Débris de pierre : bloc cassé texturé (pierre de l'arène), plus de cube gris lisse (audit du 2026-12-12)
			p.draw_pass_1 = _rock_mesh() if kind == DEBRIS else _box
			p.material_override = _rock_mat(false) if kind == DEBRIS else _iron
		ROCK:
			pm.angular_velocity_min = -540.0
			pm.angular_velocity_max = 540.0
			pm.particle_flag_rotate_y = true
			# L'alpha de la couleur porte la chaleur (lue par le shader) : la pierre refroidit en vol
			fade.set_color(0, Color(1, 1, 1, 1))
			fade.set_color(1, Color(1, 1, 1, 0.15))
			pm.scale_curve = _curve([Vector2(0, 1.0), Vector2(0.75, 1.0), Vector2(1, 0.0)])
			p.draw_pass_1 = _rock_mesh()
			p.material_override = _rock_mat(true)
	var ramp := GradientTexture1D.new()
	ramp.gradient = fade
	pm.color_ramp = ramp
	return p


static func _rock_mesh() -> ArrayMesh:
	if _rock == null:
		_rock = RockMesh.box(0.2, 7.0, Vector3(1.0, 0.6, 0.85))
	return _rock


## Pierre des éclats : `hot` = basalte sombre qui rougeoit (ROCK), sinon pierre grise de l'arène (DEBRIS).
static func _rock_mat(hot: bool) -> ShaderMaterial:
	if hot and _hot_rock != null:
		return _hot_rock
	if not hot and _stone_rock != null:
		return _stone_rock
	var m := ShaderMaterial.new()
	m.shader = ROCK_SHADER
	m.set_shader_parameter("stone_tex", STONE_TEX)
	m.set_shader_parameter("heat_from_custom", 0.0)
	m.set_shader_parameter("tex_scale", 4.0)
	if hot:
		m.set_shader_parameter("tint", Color(0.36, 0.33, 0.31))
		m.set_shader_parameter("heat", 1.0)
		# Roche sombre dont seule la base rougeoit (relecture DA : « des carrés orange » à 3,0)
		m.set_shader_parameter("glow_energy", 0.6)
		_hot_rock = m
	else:
		m.set_shader_parameter("tint", Color(0.5, 0.5, 0.52))
		m.set_shader_parameter("heat", 0.0)
		_stone_rock = m
	return m


static func _particle_mat(shape: int, tex: Texture2D, energy: float) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = PARTICLE_SHADER
	m.set_shader_parameter("shape", shape)
	m.set_shader_parameter("energy", energy)
	if tex != null:
		m.set_shader_parameter("tex", tex)
	return m


static func _curve(points: Array) -> CurveTexture:
	var c := Curve.new()
	for pt: Vector2 in points:
		c.add_point(pt)
	var t := CurveTexture.new()
	t.curve = c
	return t
