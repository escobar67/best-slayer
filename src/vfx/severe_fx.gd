extends RefCounted
## Effets de Sévère, refaits depuis zéro (2026-11-22, demande de Juan David : « des effets vraiment très différents entre
## chaque personnage », plus de cercles ni d'éclairs génériques au sol). Langage visuel propre : la **braise royale**.
## Langues de flamme qui lèchent vers le haut, braises qui montent en tourbillonnant, fumée sombre, sol roussi semé de
## braises (bord rongé, jamais un anneau net), obsidienne noire aux fêlures incandescentes. Couleur : orange de feu
## (ses dégâts sont de feu), cœur jaune pâle, bords rouge sombre.
## Présentation seulement (ADR-0005) : aucune lecture de hasard de jeu, aucune écriture dans la simulation.
## Réglages : `assets/data/heroes/severe.json` > `vfx`.
##
## Exemple :
##   SevereFx.eruption(get_parent(), centre, 3.4)        # onde de l'attaque aérienne
##   var zone := SevereFx.seal_zone(get_parent(), sol, 2.2)   # sceau de braise (à libérer avec free_zone)

const FLAME_SHADER := preload("res://assets/shaders/fx_flame_tongue.gdshader")
const CINDERS_SHADER := preload("res://assets/shaders/fx_cinders.gdshader")
const DUST_SHADER := preload("res://assets/shaders/fx_dust.gdshader")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const HitImpact := preload("res://src/vfx/hit_impact.gd")
const GameData := preload("res://src/core/game_data.gd")
const FxMeshes := preload("res://src/vfx/aaa/fx_meshes.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const FxTrail := preload("res://src/vfx/aaa/fx_trail.gd")
const FxShock := preload("res://src/vfx/aaa/fx_shock.gd")
const FIRE_SHADER := preload("res://assets/shaders/fx_fire_volume.gdshader")
const HAZE_SHADER := preload("res://assets/shaders/fx_heat_haze.gdshader")
const VOLUME_SHADER := preload("res://assets/shaders/fx_energy_volume.gdshader")
const TRAIL_SHADER := preload("res://assets/shaders/fx_energy_trail.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")
const SealLight := preload("res://src/vfx/seal_light.gd")

const FIRE := Color(1.0, 0.42, 0.1)
const CORE := Color(1.0, 0.86, 0.45)
const SMOKE := Color(0.16, 0.13, 0.12)
## Rampe AAA de Sévère (2026-11-24) : fond rouge sombre → orange de feu (FIRE) → jaune pâle (CORE)
const DEEP := Color(0.45, 0.04, 0.02)
## Teinte de la fumée AAA (suie chaude) et du liseré de poussière des ondes
const SOOT := Color(0.34, 0.27, 0.24)

static var _count := 0
static var _quad: QuadMesh
static var _plane: PlaneMesh
static var _ember_process: ParticleProcessMaterial
static var _ember_mesh: QuadMesh
static var _trail_process: ParticleProcessMaterial
static var _trail_mat: ShaderMaterial
static var _blade_mat: ShaderMaterial
## Langues de flamme AAA vivantes (plafond `vfx > aaa > max_tongues`, divisé par deux en qualité d'effets basse)
static var _tongues_alive := 0


## Rendu « peint » actif (options vidéo) : sinon le jeu garde les anciens effets, pour comparer.
static func enabled(tree_node: Node) -> bool:
	if tree_node == null or not tree_node.is_inside_tree():
		return true
	var settings := tree_node.get_node_or_null("/root/Settings")
	var v: Variant = settings.get("video") if settings != null else null
	return not (v is Dictionary and int((v as Dictionary).get("render_look", 1)) == 0)


static func cfg() -> Dictionary:
	return GameData.get_domain("hero_severe").get("vfx", {})


# --- Briques -------------------------------------------------------------------------------------------------------

## Langue de flamme debout à `pos` (pied de la flamme), haute de `height` m, vivant `life` s.
static func flame(parent: Node, pos: Vector3, height: float, width: float, life: float, energy := 1.6) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	if aaa():
		tongue(parent, pos, height, width * float(_a().get("tongue_width_ratio", 0.36)), life * 1.15, energy * 0.85)
		return
	_count += 1
	if _quad == null:
		_quad = QuadMesh.new()
		_quad.size = Vector2(2.0, 2.0)
	var mi := MeshInstance3D.new()
	mi.mesh = _quad
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.extra_cull_margin = height + width
	var mat := ShaderMaterial.new()
	mat.shader = FLAME_SHADER
	mat.set_shader_parameter("height", height)
	mat.set_shader_parameter("width", width)
	mat.set_shader_parameter("energy", energy)
	mat.set_shader_parameter("seed", float(_count % 29) * 2.1)
	mi.material_override = mat
	parent.add_child(mi)
	mi.global_position = pos
	var tw := mi.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 1.0, life)
	tw.tween_callback(mi.queue_free)


## Couronne de flammes : `count` langues réparties sur un cercle (positions décalées, hauteurs variées).
static func flame_ring(parent: Node, center: Vector3, radius: float, count: int, height: float, life: float, stagger := 0.0) -> void:
	for i in count:
		_count += 1
		var a := TAU * (float(i) + _h(_count, 0) * 0.5) / float(count)
		var p := center + Vector3(cos(a), 0.0, sin(a)) * radius * lerpf(0.75, 1.05, _h(_count, 1))
		var h := height * lerpf(0.6, 1.15, _h(_count, 2))
		if stagger > 0.0:
			var t := parent.get_tree().create_timer(stagger * _h(_count, 3))
			t.timeout.connect(func() -> void: flame(parent, p, h, h * 0.45, life))
		else:
			flame(parent, p, h, h * 0.45, life)


## Sol roussi semé de braises (bord rongé). `hold` : la tache reste allumée jusqu'à `free_zone` (sceau). Renvoie le nœud.
static func scorch(parent: Node, center: Vector3, radius: float, life := 1.6, hold := false) -> MeshInstance3D:
	if parent == null or not parent.is_inside_tree():
		return null
	_count += 1
	if _plane == null:
		_plane = PlaneMesh.new()
		_plane.size = Vector2(2.0, 2.0)
	var mi := MeshInstance3D.new()
	mi.mesh = _plane
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = CINDERS_SHADER
	mat.set_shader_parameter("seed", float(_count % 31) * 1.7)
	mat.set_shader_parameter("hold", 1.0 if hold else 0.0)
	mat.set_shader_parameter("energy", float(cfg().get("cinders_energy", 3.0)))
	mi.material_override = mat
	parent.add_child(mi)
	mi.global_position = center + Vector3.UP * 0.035
	mi.global_rotation.y = _h(_count, 4) * TAU
	mi.scale = Vector3(radius, 1.0, radius)
	var tw := mi.create_tween()
	if hold:
		tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 0.4, 0.25)
	else:
		tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 1.0, life)
		tw.tween_callback(mi.queue_free)
	return mi


## Pulsation d'une tache roussie tenue (sceau) : les braises s'embrasent un instant.
static func pulse_scorch(zone: MeshInstance3D) -> void:
	if zone == null or not is_instance_valid(zone):
		return
	var mat := zone.material_override as ShaderMaterial
	var tw := zone.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("pulse", v), 1.0, 0.0, 0.3)


## Éteint une tache tenue : elle refroidit puis s'efface.
static func free_zone(zone: MeshInstance3D) -> void:
	if zone == null or not is_instance_valid(zone):
		return
	var mat := zone.material_override as ShaderMaterial
	mat.set_shader_parameter("hold", 0.0)
	var light := _seal_light_of(zone)
	if light != null:
		light.call("fade", float(cfg().get("seal_light", {}).get("fade_s", 0.5)))
	var tw := zone.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.4, 1.0, 0.8)
	tw.tween_callback(zone.queue_free)


## Braises qui montent en tourbillonnant (particules GPU, un seul tir).
static func embers(parent: Node, center: Vector3, count: int, radius := 0.6, life := 1.0, speed := 2.5) -> void:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return
	if aaa():
		# Braises GPU du réservoir commun (plafonné), qui montent en tourbillonnant
		FxBursts.emit(parent, FxBursts.EMBERS, center, Vector3.UP, FIRE.lerp(CORE, 0.25), count,
			speed / 2.5 * (0.8 + radius * 0.5), 1.0, life)
		return
	_prepare_ember_resources()
	var p := GPUParticles3D.new()
	p.amount = count
	p.lifetime = life
	p.one_shot = true
	p.explosiveness = 0.85
	p.process_material = _ember_process
	p.draw_pass_1 = _ember_mesh
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.visibility_aabb = AABB(Vector3(-4, -1, -4), Vector3(8, 8, 8))
	parent.add_child(p)
	p.global_position = center
	p.scale = Vector3.ONE * maxf(radius, 0.05)
	p.speed_scale = speed / 2.5
	p.emitting = true
	var t := parent.get_tree().create_timer(life + 0.3)
	t.timeout.connect(func() -> void:
		if is_instance_valid(p):
			p.queue_free())


## Traînée de braises accrochée à un croissant : émet en continu, les braises restent dans le monde derrière lui.
## `parent_scale` : échelle du nœud porteur, compensée pour garder des braises de taille constante.
static func ember_trail(parent_scale: float) -> GPUParticles3D:
	_prepare_ember_resources()
	var p := GPUParticles3D.new()
	p.name = "TraineeBraises"
	p.amount = int(cfg().get("crescent_trail_embers", 18))
	p.lifetime = 0.55
	p.local_coords = false
	if _trail_process == null:
		_trail_process = _ember_process.duplicate() as ParticleProcessMaterial
		_trail_process.emission_sphere_radius = 0.15
		_trail_process.initial_velocity_min = 0.2
		_trail_process.initial_velocity_max = 0.6
	p.process_material = _trail_process
	p.draw_pass_1 = _ember_mesh
	p.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	p.visibility_aabb = AABB(Vector3(-3, -3, -3), Vector3(6, 6, 6))
	p.scale = Vector3.ONE / maxf(parent_scale, 0.01)
	p.emitting = true
	return p


## Volutes de fumée sombre qui montent.
static func smoke(parent: Node, center: Vector3, count: int, radius: float, size := 1.0, life := 1.1) -> void:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return
	if aaa():
		# Fumée animée qui gonfle et se déchire (planche fx_smoke.png), un seul émetteur du réservoir
		FxBursts.emit(parent, FxBursts.SMOKE, center + Vector3.UP * 0.3, Vector3.UP, SOOT, count * 2,
			0.6 + radius * 0.6, size * 0.9, life / 0.95)
		return
	if _quad == null:
		_quad = QuadMesh.new()
		_quad.size = Vector2(2.0, 2.0)
	for i in count:
		_count += 1
		var a := TAU * (float(i) + _h(_count, 0)) / float(count)
		var off := Vector3(cos(a), 0.0, sin(a)) * radius * lerpf(0.3, 1.0, _h(_count, 1))
		var mi := MeshInstance3D.new()
		mi.mesh = _quad
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		mi.extra_cull_margin = size * 2.0
		var mat := ShaderMaterial.new()
		mat.shader = DUST_SHADER
		mat.set_shader_parameter("tint", SMOKE)
		mat.set_shader_parameter("glow_color", FIRE)
		mat.set_shader_parameter("glow", 0.5)
		mat.set_shader_parameter("size", size * lerpf(0.7, 1.2, _h(_count, 2)))
		mat.set_shader_parameter("seed", float(_count % 31) * 1.3)
		mat.set_shader_parameter("opacity", float(cfg().get("smoke_opacity", 0.55)))
		mi.material_override = mat
		parent.add_child(mi)
		var p0 := center + off + Vector3.UP * size * 0.5
		mi.global_position = p0
		var l := life * lerpf(0.8, 1.2, _h(_count, 3))
		var tw := mi.create_tween().set_parallel()
		tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 1.0, l)
		tw.tween_property(mi, "global_position", p0 + Vector3.UP * size * 1.6 + off * 0.3, l).set_ease(Tween.EASE_OUT)
		tw.chain().tween_callback(mi.queue_free)


# --- Pièces du kit -------------------------------------------------------------------------------------------------

## Éruption (onde de l'attaque aérienne, détonation du sceau, Envol de braise) : sol roussi, colonne de feu centrale,
## langues de flamme qui jaillissent vers l'extérieur ; en AAA, onde de choc qui déforme l'image, gerbe d'étincelles,
## braises, fumée de suie, éclats de dalle et éclat lumineux.
static func eruption(parent: Node, center: Vector3, radius: float, strength := 1.0) -> void:
	var e: Dictionary = cfg().get("eruption", {})
	if not aaa():
		scorch(parent, center, radius * 1.05, float(e.get("scorch_life_s", 1.8)))
		flame(parent, center, float(e.get("core_height", 2.6)) * strength, 1.2 * strength, 0.55, 2.0)
		flame_ring(parent, center, radius * 0.45, int(e.get("inner_flames", 5)), 1.7 * strength, 0.5, 0.06)
		flame_ring(parent, center, radius * 0.85, int(e.get("outer_flames", 9)), 1.2 * strength, 0.45, 0.14)
		embers(parent, center + Vector3.UP * 0.3, int(e.get("embers", 40)), radius * 0.6, 1.2, 3.5)
		smoke(parent, center, int(e.get("smoke", 5)), radius * 0.6, 1.2, 1.3)
		HitImpact.flash_light(parent, center + Vector3.UP * 1.2, FIRE, float(e.get("light_energy", 3.5)) * strength, radius * 2.5, 0.3)
		return
	if parent == null or not parent.is_inside_tree():
		return
	var a: Dictionary = _a().get("eruption", {})
	var zone := scorch(parent, center, radius * float(a.get("scorch_ratio", 0.85)), float(e.get("scorch_life_s", 1.8)))
	if zone != null:
		# Sol roussi plus sombre en AAA : la lecture vient des flammes debout, pas d'une nappe dorée au sol
		(zone.material_override as ShaderMaterial).set_shader_parameter("energy", float(a.get("scorch_energy", 1.4)))
	# Colonne centrale tordue, avec brume de chaleur
	tongue(parent, center, float(a.get("pillar_height", 2.4)) * strength, float(a.get("pillar_radius", 0.5)) * strength,
		float(a.get("pillar_life_s", 0.7)), 1.9, Vector3.ZERO, true)
	# Langues qui jaillissent vers l'extérieur, penchées, en léger décalé (le feu court du centre vers le bord)
	var n := int(a.get("tongues", 7))
	for i in n:
		_count += 1
		var ang := TAU * (float(i) + _h(_count, 0) * 0.6) / float(n)
		var d := Vector3(cos(ang), 0.0, sin(ang))
		var p := center + d * radius * lerpf(0.28, 0.62, _h(_count, 1))
		var h := lerpf(1.0, 1.7, _h(_count, 2)) * strength * float(a.get("tongue_height", 1.0))
		var delay := float(a.get("stagger_s", 0.05)) * (0.4 + _h(_count, 3))
		var lean := d * float(a.get("lean", 0.55))
		# Minuterie portée par `parent` : si la scène est libérée avant, elle meurt avec elle (jamais un rappel orphelin)
		parent.create_tween().tween_callback(func() -> void:
			tongue(parent, p, h, h * 0.2, float(a.get("tongue_life_s", 0.55)), 1.6, lean)).set_delay(delay)
	FxShock.spawn(parent, center, radius * float(a.get("shock_ratio", 1.3)), 0.5, 1.2 * strength, SOOT)
	FxBursts.emit(parent, FxBursts.SPARKS, center + Vector3.UP * 0.3, Vector3.UP, CORE.lerp(FIRE, 0.3),
		int(a.get("sparks", 18)), 1.1)
	embers(parent, center + Vector3.UP * 0.4, int(e.get("embers", 40)) / 2, radius * 0.5, 1.2, 3.5)
	FxBursts.emit(parent, FxBursts.EMBERS, center + Vector3.UP * 1.2, Vector3.UP, CORE, int(e.get("embers", 40)) / 2, 1.6)
	smoke(parent, center, int(e.get("smoke", 5)), radius * 0.6, 1.2, 1.3)
	FxBursts.emit(parent, FxBursts.DEBRIS, center + Vector3.UP * 0.15, Vector3.UP, Color.WHITE, int(a.get("debris", 9)), 0.9)
	FxBursts.emit(parent, FxBursts.FLARE, center + Vector3.UP * 0.9, Vector3.UP, CORE, 1, 1.0, float(a.get("flare_size", 3.2)) * strength)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.2, FIRE, float(e.get("light_energy", 3.5)) * strength, radius * 2.5, 0.3)


## Sceau de braise posé : tache roussie tenue + flammes basses éparses (jamais une couronne régulière). Renvoie la tache.
static func seal_zone(parent: Node, center: Vector3, radius: float) -> MeshInstance3D:
	var zone := scorch(parent, center, radius, 0.0, true)
	if aaa():
		var sk: Dictionary = _a().get("seal", {})
		# Colonne à la pose : le sceau s'annonce au-dessus des ennemis, puis des flammes éparses le tiennent
		tongue(parent, center, float(sk.get("cast_height", 2.4)), float(sk.get("cast_height", 2.4)) * 0.17, 0.6, 1.9,
			Vector3.ZERO, true)
		var n := int(sk.get("rest_flames", 4))
		for i in n:
			_count += 1
			var ang := TAU * (float(i) + _h(_count, 0)) / float(n)
			var p := center + Vector3(cos(ang), 0.0, sin(ang)) * radius * lerpf(0.35, 0.75, _h(_count, 1))
			tongue(parent, p, lerpf(1.1, 1.6, _h(_count, 2)), 0.22, 0.8, 1.5)
	else:
		flame_ring(parent, center, radius * 0.9, int(cfg().get("seal", {}).get("rim_flames", 7)), 0.7, 0.6, 0.1)
	embers(parent, center + Vector3.UP * 0.1, 14, radius * 0.7, 1.0, 2.0)
	seal_light(zone, center, radius)
	return zone


## Lumière tenue du sceau (src/vfx/seal_light.gd), portée par la tache : elle jaillit à la pose, vacille avec les
## flammes, claque à chaque pulsation et chauffe avec elles, puis refroidit avec la tache. Rien en qualité d'effets
## basse (`vfx > seal_light > min_quality`) ou si `vfx > seal_light` manque. Renvoie la lumière (ou null).
static func seal_light(zone: MeshInstance3D, center: Vector3, radius: float) -> OmniLight3D:
	var c: Dictionary = cfg().get("seal_light", {})
	if zone == null or not is_instance_valid(zone) or not zone.is_inside_tree() or c.is_empty():
		return null
	if _fx_quality(zone) < int(c.get("min_quality", 1)):
		return null
	var light := SealLight.new()
	light.name = "SealLight"
	var fb := zone.get_tree().root.get_node_or_null(^"Feedback")
	light.setup(c, radius, fb != null and bool(fb.get("photosensitive")))
	light.light_color = FIRE.lerp(CORE, float(c.get("core_mix", 0.3)))
	# La tache est mise à l'échelle du rayon : la lumière se place dans le monde, pas dans la tache
	light.top_level = true
	zone.add_child(light)
	light.global_position = center + Vector3.UP * float(c.get("height", 1.0))
	return light


static func _seal_light_of(zone: MeshInstance3D) -> Node:
	if zone == null or not is_instance_valid(zone):
		return null
	return zone.get_node_or_null(^"SealLight")


static func _fx_quality(node: Node) -> int:
	var settings := node.get_node_or_null(^"/root/Settings")
	var v: Variant = settings.get("video") if settings != null else null
	return clampi(int((v as Dictionary).get("fx_quality", 2)), 0, 2) if v is Dictionary else 2


## Pulsation du sceau : les braises s'embrasent, quelques langues de flamme jaillissent dans la zone.
static func seal_pulse(parent: Node, zone: MeshInstance3D, center: Vector3, radius: float) -> void:
	pulse_scorch(zone)
	var s: Dictionary = cfg().get("seal", {})
	var tall := float(_a().get("seal", {}).get("pulse_height_mult", 1.0)) if aaa() else 1.0
	for i in int(s.get("pulse_flames", 4)):
		_count += 1
		var ang := TAU * _h(_count, 0)
		var p := center + Vector3(cos(ang), 0.0, sin(ang)) * radius * sqrt(_h(_count, 1)) * 0.8
		flame(parent, p, lerpf(0.9, 1.6, _h(_count, 2)) * tall, 0.5 * tall, 0.42)
	embers(parent, center + Vector3.UP * 0.2, int(s.get("pulse_embers", 16)), radius * 0.6, 0.9, 2.8)
	if aaa():
		FxBursts.emit(parent, FxBursts.SPARKS, center + Vector3.UP * 0.2, Vector3.UP, CORE.lerp(FIRE, 0.4), 8, 0.7)
	# La lumière tenue du sceau claque avec les flammes ; sans elle (qualité basse), un éclair bref comme avant
	var light := _seal_light_of(zone)
	if light != null:
		light.call("kick")
	else:
		HitImpact.flash_light(parent, center + Vector3.UP * 0.8, FIRE, 1.6, radius * 2.2, 0.2)


## Séparation des croissants (finisher) : en AAA, chaque croissant s'ouvre dans un croissant de feu EN VOLUME tourné
## vers son côté (`dir`), étincelles, braises, éclat et petite onde de choc.
static func split_burst(parent: Node, pos: Vector3, dir := Vector3.ZERO) -> void:
	if not aaa():
		flame(parent, pos - Vector3.UP * 0.4, 1.1, 0.6, 0.32, 2.0)
		ImpactSparks.spawn(parent, pos, Vector3.UP, CORE, 8, 7.0, 0.3, 1.0)
		return
	var k: Dictionary = _a().get("split", {})
	var flat := Vector3(dir.x, 0.0, dir.z)
	if flat.length() < 0.01:
		flat = Vector3.FORWARD
	# Croissant de feu dressé (incliné vers le haut) : il dépasse des ennemis au milieu desquels les croissants se posent
	fire_crescent(parent, pos + Vector3.UP * float(k.get("lift", 0.0)), flat.normalized(), float(k.get("radius", 1.2)),
		float(k.get("half_deg", 55.0)), 1.0, float(k.get("tilt_deg", 12.0)), k)
	tongue(parent, pos - Vector3.UP * 1.0, float(k.get("flame_height", 1.9)), float(k.get("flame_height", 1.9)) * 0.18, 0.45, 1.7,
		flat.normalized() * 0.3)
	FxBursts.emit(parent, FxBursts.FLARE, pos + Vector3.UP * float(k.get("lift", 0.0)), Vector3.UP, CORE, 1, 1.0,
		float(k.get("flare_size", 1.8)))
	FxShock.spawn(parent, pos - Vector3.UP * 1.0, float(k.get("shock_radius", 1.8)), 0.36, 0.7, SOOT)


## Finisher, côté héroïne (AAA) : elle ouvre les bras, une flamme jaillit de chaque main vers l'extérieur avec un
## éclat — le geste se lit près d'elle même quand les croissants s'écartent derrière un groupe d'ennemis.
static func split_cast(parent: Node, body: Node3D) -> void:
	if not aaa() or body == null or not body.is_inside_tree():
		return
	var k: Dictionary = _a().get("split_cast", {})
	var right := body.global_basis.x.normalized()
	var chest := body.global_position + Vector3.UP * float(k.get("height", 1.35))
	for side: float in [-1.0, 1.0]:
		var hand := chest + right * side * float(k.get("reach", 0.75))
		tongue(parent, hand - Vector3.UP * 0.2, float(k.get("flame_height", 0.9)), 0.16, 0.32, 1.9,
			right * side * 1.2 + Vector3.UP * 0.2)
		FxBursts.emit(parent, FxBursts.EMBERS, hand, right * side + Vector3.UP * 0.3, FIRE.lerp(CORE, 0.3), 6, 1.6)
	FxBursts.emit(parent, FxBursts.FLARE, chest, Vector3.UP, CORE, 1, 1.0, float(k.get("flare_size", 1.6)))
	FxShock.spawn(parent, body.global_position, float(k.get("shock_radius", 2.0)), 0.35, 0.6, SOOT)


## Envol / pose (lévitation) : souffle de chaleur, quelques braises et une fumée légère. Pas d'anneau.
static func lift(parent: Node, ground: Vector3, landing: bool) -> void:
	embers(parent, ground + Vector3.UP * 0.1, 10 if landing else 16, 0.5, 0.8, 2.0)
	smoke(parent, ground, 2, 0.4, 0.7, 0.8)


## Glissade (dash) : sillage de fumée et de braises ; en AAA, traîne de feu en tube accrochée à `body` (si donné) et
## flammes basses couchées vers l'arrière au départ.
static func dash(parent: Node, feet: Vector3, dir: Vector3, body: Node3D = null) -> void:
	smoke(parent, feet - dir * 0.4, 3, 0.35, 0.8, 0.8)
	embers(parent, feet + Vector3.UP * 0.4, 14, 0.4, 0.7, 2.5)
	if not aaa():
		scorch(parent, feet, 0.8, 1.0)
		return
	var k: Dictionary = _a().get("dash", {})
	scorch(parent, feet, float(k.get("scorch_radius", 0.6)), 0.9)
	for side: float in [-1.0, 1.0]:
		var across := Vector3(dir.z, 0.0, -dir.x) * side * 0.25
		tongue(parent, feet + across, float(k.get("flame_height", 0.9)), 0.17, 0.35, 1.5, -dir * 0.7)
	attach_trail(body, Vector3.UP * float(k.get("trail_height", 0.9)), float(k.get("trail_radius", 0.32)),
		float(k.get("trail_s", 0.3)))


## Geste de la main (lancer d'un croissant, attaque en dash) : langue de flamme brève au poing et braises.
static func cast_flick(parent: Node, hand: Vector3, dir: Vector3, finisher: bool) -> void:
	if aaa():
		var k: Dictionary = _a().get("flick", {})
		tongue(parent, hand - Vector3.UP * 0.25, float(k.get("height", 0.7)) * (1.3 if finisher else 1.0), 0.14, 0.26, 1.8,
			dir * 0.9)
		FxBursts.emit(parent, FxBursts.EMBERS, hand, dir + Vector3.UP * 0.4, FIRE.lerp(CORE, 0.3), 6 if finisher else 4, 1.5)
		# Plus d'éclair à la main (2026-12-08) : c'est l'éclat lancé qui porte sa lumière (HeroLight.attach_bolt_light)
		return
	flame(parent, hand - Vector3.UP * 0.5 + dir * 0.4, 1.0 if finisher else 0.7, 0.45, 0.25, 2.4)
	embers(parent, hand, 10 if finisher else 5, 0.25, 0.6, 3.0)


## Attaque en dash AAA : Sévère part en comète — lance de feu EN VOLUME dans l'axe de la ruée, traîne en tube sur elle,
## flammes couchées au départ, braises le long du trajet. Rendu « peint » : simple geste de la main.
static func comet(parent: Node, body: Node3D, from: Vector3, dir: Vector3, length: float) -> void:
	if not aaa():
		cast_flick(parent, from, dir, false)
		return
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("comet", {})
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	_count += 1
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = from - flat * 0.4
	pivot.global_rotation = Vector3(0.0, atan2(-flat.x, -flat.z), 0.0)
	var mi := MeshInstance3D.new()
	mi.mesh = FxMeshes.spear(length * float(k.get("length_ratio", 1.0)) + 0.6, float(k.get("width", 0.5)),
		float(k.get("thickness", 0.42)))
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var m := _volume_material(k, float(k.get("sweep_part", 0.35)))
	mi.material_override = m
	pivot.add_child(mi)
	var tw := pivot.create_tween()
	tw.tween_method(func(v: float) -> void: m.set_shader_parameter("life", v), 0.0, 1.0, float(k.get("life_s", 0.34)))
	tw.tween_callback(pivot.queue_free)
	attach_trail(body, Vector3.UP * 0.95, float(k.get("trail_radius", 0.38)), float(k.get("trail_s", 0.35)))
	tongue(parent, from - flat * 0.3 - Vector3.UP * 0.7, 0.9, 0.18, 0.3, 1.6, -flat * 0.8)
	for j in 3:
		FxBursts.emit(parent, FxBursts.EMBERS, from + flat * length * (float(j) + 0.5) / 3.0, Vector3.UP, FIRE, 5, 1.2)
	HitImpact.flash_light(parent, from + flat * length * 0.5, FIRE, float(k.get("light_energy", 1.8)), length, 0.18)


## Touche d'un croissant sur un ennemi : langue de flamme qui lèche dans le sens du coup, braises, étincelles.
static func crescent_hit(parent: Node, pos: Vector3, dir: Vector3, finisher: bool) -> void:
	if not aaa():
		return
	var k: Dictionary = _a().get("hit", {})
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	tongue(parent, pos - Vector3.UP * 0.55, float(k.get("height", 0.95)) * (1.3 if finisher else 1.0), 0.16, 0.32, 1.7,
		flat * 0.6)
	FxBursts.emit(parent, FxBursts.EMBERS, pos, flat + Vector3.UP, FIRE.lerp(CORE, 0.3), int(k.get("embers", 6)), 1.3)


## Ultime « Couronne ardente », préparation : en AAA, une vraie couronne de pointes de feu au-dessus de sa tête, qui
## tourne et grandit, braises aspirées, éclat ; « peint » : couronne de flammes au sol (2026-11-22).
static func crown_windup(parent: Node, center: Vector3, duration: float, facing := Vector3.ZERO) -> void:
	var u: Dictionary = cfg().get("ultimate", {})
	if not aaa():
		flame_ring(parent, center, float(u.get("crown_radius", 1.5)), int(u.get("crown_flames", 10)), 2.2, duration + 0.2, duration * 0.4)
		embers(parent, center + Vector3.UP * 0.5, 30, 1.2, duration + 0.4, 2.0)
		HitImpact.flash_light(parent, center + Vector3.UP * 1.5, FIRE, 2.0, 5.0, duration)
		return
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("crown", {})
	# Couronne penchée vers l'arrière (côté caméra) : vue de derrière, l'anneau de pointes se lit comme un cercle
	var tilt_node := Node3D.new()
	parent.add_child(tilt_node)
	tilt_node.global_position = center + Vector3.UP * float(k.get("height", 2.3))
	var back := -Vector3(facing.x, 0.0, facing.z).normalized() if facing.length() > 0.01 else Vector3.ZERO
	var normal := (Vector3.UP + back * tan(deg_to_rad(float(k.get("tilt_deg", 30.0))))).normalized()
	var bx := normal.cross(Vector3.FORWARD if absf(normal.dot(Vector3.FORWARD)) < 0.95 else Vector3.RIGHT).normalized()
	tilt_node.global_basis = Basis(bx, normal, bx.cross(normal).normalized())
	var pivot := Node3D.new()
	tilt_node.add_child(pivot)
	var n := int(k.get("spikes", 9))
	var r := float(k.get("radius", 0.55))
	var life := duration + float(k.get("linger_s", 0.35))
	for i in n:
		_count += 1
		var ang := TAU * float(i) / float(n)
		var d := Vector3(cos(ang), 0.0, sin(ang))
		# Hauteurs variées (la couronne n'est pas un peigne) : pointes hautes et basses en alternance irrégulière
		var h := float(k.get("spike_height", 0.75)) * lerpf(0.7, 1.35, _h(_count, 7)) * (1.15 if i % 2 == 0 else 0.85)
		var spike := tongue(pivot, pivot.global_position, h, h * 0.16, life, 2.2)
		if spike != null:
			var up := (Vector3.UP + d * 0.25).normalized()
			var sx := up.cross(Vector3.FORWARD if absf(up.dot(Vector3.FORWARD)) < 0.95 else Vector3.RIGHT).normalized()
			spike.transform = Transform3D(Basis(sx * h * 0.16, up * 0.01, sx.cross(up).normalized() * h * 0.16), d * r)
			spike.create_tween().tween_method(func(v: float) -> void:
				if is_instance_valid(spike):
					spike.transform.basis.y = up * v, 0.01, h, duration * 0.6).set_trans(Tween.TRANS_BACK) \
				.set_ease(Tween.EASE_OUT)
	var tw := pivot.create_tween()
	tw.tween_property(pivot, "rotation:y", TAU * float(k.get("turns", 0.35)), life)
	tw.tween_callback(tilt_node.queue_free)
	# Le bûcher : quelques langues montent autour d'elle en spirale, penchées vers elle (jamais un anneau régulier)
	var pyre := int(k.get("pyre_flames", 4))
	for i in pyre:
		_count += 1
		var ang := TAU * (float(i) + _h(_count, 0) * 0.5) / float(pyre)
		var d := Vector3(cos(ang), 0.0, sin(ang))
		var p := center + d * float(k.get("pyre_radius", 0.95)) * lerpf(0.85, 1.15, _h(_count, 1))
		var h := float(k.get("pyre_height", 1.7)) * lerpf(0.8, 1.2, _h(_count, 2))
		var delay := duration * 0.6 * float(i) / float(pyre)
		parent.create_tween().tween_callback(func() -> void:
			tongue(parent, p, h, h * 0.18, maxf(duration * 0.9, 0.3), 1.6, -d * 0.35, i == 0)).set_delay(delay)
	FxBursts.emit(parent, FxBursts.EMBERS, center + Vector3.UP * 0.6, Vector3.UP, FIRE.lerp(CORE, 0.3), 20, 1.4, 1.0, 1.2)
	FxBursts.emit(parent, FxBursts.FLARE, tilt_node.global_position, Vector3.UP, CORE, 1, 1.0, float(k.get("flare_size", 2.4)))
	HitImpact.flash_light(parent, center + Vector3.UP * 2.0, FIRE, 2.4, 6.0, duration + 0.1)


## Ultime, front de la vague : une rangée de flammes à la distance `reach` dans l'éventail (appelée pendant l'avancée).
## En AAA, les flammes sont en volume, couchées vers l'avant par la vague, avec brume de chaleur, braises et suie.
static func crown_front(parent: Node, origin: Vector3, dir: Vector3, reach: float, half_deg: float) -> void:
	var k: Dictionary = _a().get("front", {})
	var n := int(cfg().get("ultimate", {}).get("front_flames", 5))
	if aaa():
		n = int(k.get("count", n))
	for i in n:
		var t := (float(i) + 0.5) / float(n)
		var d := dir.rotated(Vector3.UP, deg_to_rad(lerpf(-half_deg, half_deg, t)))
		var h := lerpf(1.4, 2.2, 1.0 - absf(t - 0.5) * 2.0)
		if aaa():
			tongue(parent, origin + d * reach, h * float(k.get("height", 0.9)), h * 0.19, float(k.get("life_s", 0.5)), 1.8,
				d * float(k.get("lean", 0.6)), i == n / 2)
		else:
			flame(parent, origin + d * reach, h, 0.8, 0.4, 2.0)
	if aaa():
		var mid := origin + dir * reach
		FxBursts.emit(parent, FxBursts.EMBERS, mid + Vector3.UP * 0.6, dir + Vector3.UP, FIRE.lerp(CORE, 0.3), 10, 1.6)
		FxBursts.emit(parent, FxBursts.SMOKE, mid + Vector3.UP * 0.4, Vector3.UP, SOOT, 4, 1.0, 1.0)


## Ultime, déclenchement (AAA) : la couronne se rompt — éventail de feu EN VOLUME qui part devant elle dans l'axe de la
## vague (croissant plat, traîne et distorsion), onde de choc à ses pieds, éclat, braises. Le front de flammes
## (`crown_front`) prend ensuite le relais pendant l'avancée. « Peint » : gerbe de braises du 2026-11-22.
static func crown_release(parent: Node, origin: Vector3, dir: Vector3, half_deg: float) -> void:
	if not aaa():
		embers(parent, origin + Vector3.UP * 1.0, 40, 1.0, 1.2, 4.0)
		return
	var k: Dictionary = _a().get("release", {})
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	for side: float in [1.0, -1.0]:
		fire_crescent(parent, origin + Vector3.UP * float(k.get("height", 0.9)) + flat * 0.4, flat,
			float(k.get("radius", 2.6)), half_deg, side, side * float(k.get("tilt_deg", 8.0)), k)
	FxShock.spawn(parent, origin, float(k.get("shock_radius", 3.5)), 0.5, 1.3, SOOT)
	FxBursts.emit(parent, FxBursts.FLARE, origin + Vector3.UP * 1.6, Vector3.UP, CORE, 1, 1.0, float(k.get("flare_size", 3.0)))
	FxBursts.emit(parent, FxBursts.EMBERS, origin + Vector3.UP * 1.2, flat + Vector3.UP * 0.5, FIRE.lerp(CORE, 0.3), 20, 2.0)
	# Lumière dans l'éventail de feu, devant elle, à hauteur des flammes (2026-12-08 : elle partait de son buste)
	HitImpact.flash_light(parent, origin + flat * float(k.get("radius", 2.6)) * 0.7 + Vector3.UP * 0.8, FIRE,
		float(k.get("light_energy", 4.0)), 8.0, 0.3)


## Touche d'une flammèche ou d'un tesson : petite flamme et braises sur la cible.
static func bolt_hit(parent: Node, pos: Vector3) -> void:
	if not aaa():
		flame(parent, pos - Vector3.UP * 0.5, 0.9, 0.5, 0.3)
		embers(parent, pos, 6, 0.2, 0.6, 3.0)
		return
	var k: Dictionary = _a().get("bolt_hit", {})
	var h := float(k.get("height", 1.3))
	tongue(parent, pos - Vector3.UP * 0.6, h, h * 0.2, float(k.get("life_s", 0.4)), 1.8)
	embers(parent, pos, 8, 0.2, 0.6, 3.0)
	FxBursts.emit(parent, FxBursts.SPARKS, pos, Vector3.UP, CORE.lerp(FIRE, 0.3), 6, 0.9)
	FxBursts.emit(parent, FxBursts.FLARE, pos, Vector3.UP, CORE, 1, 1.0, float(k.get("flare_size", 1.2)))


## Départ de l'Éventail d'éclats (coup chargé) : une langue de flamme couchée dans l'axe de chaque éclat, éclat
## lumineux, étincelles. « Peint » : l'appelant garde l'ancienne nova.
static func fan_release(parent: Node, origin: Vector3, dirs: Array[Vector3], ratio: float) -> void:
	if parent == null or not parent.is_inside_tree() or dirs.is_empty():
		return
	# Éventail de feu en volume qui s'ouvre devant elle sur toute l'ouverture des éclats (lisible près d'elle)
	var k: Dictionary = _a().get("fan", {})
	var mid := Vector3.ZERO
	for d in dirs:
		mid += d
	mid = Vector3(mid.x, 0.0, mid.z).normalized()
	var half := 0.0
	for d in dirs:
		half = maxf(half, rad_to_deg(mid.angle_to(Vector3(d.x, 0.0, d.z).normalized())))
	fire_crescent(parent, origin - Vector3.UP * 0.2, mid, float(k.get("radius", 1.6)) * lerpf(0.8, 1.0, ratio),
		maxf(half + 8.0, 20.0), 1.0, 0.0, k)
	for d in dirs:
		tongue(parent, origin - Vector3.UP * 0.35, lerpf(0.6, 0.9, ratio), 0.13, 0.28, 1.8, d * 1.1)
	FxBursts.emit(parent, FxBursts.FLARE, origin, Vector3.UP, CORE, 1, 1.0, lerpf(1.4, 2.2, ratio))
	FxBursts.emit(parent, FxBursts.SPARKS, origin, Vector3.UP, CORE.lerp(FIRE, 0.3), 8 + dirs.size(), 1.0)
	# Lumière dans l'éventail qui s'ouvre devant elle, au ras des flammes (2026-12-08 : elle partait de sa main)
	HitImpact.flash_light(parent, origin + mid * float(k.get("radius", 1.6)) * 0.7 - Vector3.UP * 0.4, FIRE, 1.8 + ratio,
		4.0, 0.14)


## Visuel d'un éclat de feu en vol (éventail chargé, flammèches, tessons) : tête de comète EN VOLUME (langue couchée,
## pied rond vers l'avant) et traîne en tube. `kit_bolts.gd` la déplace ; `orient_bolt` la tourne avec son cap.
static func bolt_visual(dir: Vector3) -> MeshInstance3D:
	var k: Dictionary = _a().get("bolt", {})
	var mi := MeshInstance3D.new()
	mi.mesh = _tongue_mesh(0)
	mi.material_override = _shared_fire()
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.set_meta(&"comet_size", Vector3(float(k.get("radius", 0.17)), float(k.get("length", 0.6)), float(k.get("radius", 0.17))))
	orient_bolt(mi, dir)
	var trail := FxTrail.make(_shared_fire(), float(k.get("trail_radius", 0.13)), int(k.get("trail_points", 10)),
		float(k.get("trail_full_speed", 10.0)))
	trail.name = "Traine"
	mi.add_child(trail)
	# Petite lame de feu dressée face à la course (même langage que les croissants) : l'éclat se voit en vol
	var blade := crescent_blade()
	if blade != null:
		blade.name = "LameEclat"
		blade.top_level = false
		blade.visible = true
		mi.add_child(blade)
		var bs := float(k.get("blade_scale", 0.45))
		var size: Vector3 = mi.get_meta(&"comet_size", Vector3.ONE)
		# Le parent est mis à l'échelle (comète) : on compense pour garder une lame ronde, dressée face à la course
		blade.basis = Basis(Vector3.RIGHT * bs / size.x, Vector3.UP * bs / size.y, Vector3.BACK * bs / size.z)
	return mi


## Tourne la tête de comète d'un éclat vers son cap (la pointe de la flamme vers l'arrière).
static func orient_bolt(mi: Node3D, dir: Vector3) -> void:
	var back := -dir.normalized() if dir.length() > 0.01 else Vector3.UP
	var ref := Vector3.UP if absf(back.dot(Vector3.UP)) < 0.95 else Vector3.RIGHT
	var x := ref.cross(back).normalized()
	var z := x.cross(back).normalized()
	var size: Vector3 = mi.get_meta(&"comet_size", Vector3.ONE)
	mi.basis = Basis(x * size.x, back * size.y, z * size.z)


## Laisse la traîne d'un éclat finir sa course quand l'éclat disparaît.
static func release_bolt(mi: Node) -> void:
	var trail := mi.get_node_or_null("Traine") if mi != null else null
	if trail != null and trail.has_method("expire"):
		trail.call("expire", 0.18)


# --- Briques AAA (2026-11-24) ------------------------------------------------------------------------------------

## Rendu AAA (`vfx > style` = "aaa", valeur par défaut) ; "peint" rend les effets du 2026-11-22 pour comparer.
static func aaa() -> bool:
	return str(cfg().get("style", "aaa")) == "aaa"


static func _a() -> Dictionary:
	return cfg().get("aaa", {})


## Langue de flamme EN VOLUME : pied à `pos`, haute de `height` m, rayon `radius` m, vivant `life` s ; `lean` couche
## la pointe dans cette direction (m de déport par m de hauteur) ; `haze` ajoute une brume de chaleur (qualité
## moyenne et haute). Renvoie le nœud (null hors de l'arbre).
static func tongue(parent: Node, pos: Vector3, height: float, radius: float, life: float, energy := 1.5,
		lean := Vector3.ZERO, haze := false) -> MeshInstance3D:
	if parent == null or not parent.is_inside_tree() or height <= 0.0:
		return null
	var cap := int(_a().get("max_tongues", 64))
	if FxShock.quality(parent) < 1:
		cap /= 2
	if _tongues_alive >= cap:
		return null   # budget ADR-0012 : au-delà du plafond, la flamme est omise
	_count += 1
	_tongues_alive += 1
	var mi := MeshInstance3D.new()
	mi.tree_exited.connect(func() -> void: _tongues_alive = maxi(_tongues_alive - 1, 0), CONNECT_ONE_SHOT)
	mi.mesh = _tongue_mesh(_count % 3)
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.extra_cull_margin = height
	var mat := fire_material(energy, _h(_count, 5) * 7.0)
	mi.material_override = mat
	parent.add_child(mi)
	var up := (Vector3.UP + Vector3(lean.x, 0.0, lean.z)).normalized()
	var ref := Vector3.FORWARD if absf(up.dot(Vector3.FORWARD)) < 0.95 else Vector3.RIGHT
	var x := up.cross(ref).normalized().rotated(up, _h(_count, 6) * TAU)
	var z := x.cross(up).normalized()
	mi.global_transform = Transform3D(Basis(x * radius, up * height, z * radius), pos)
	var mats: Array[ShaderMaterial] = [mat]
	if haze and FxShock.quality(parent) >= 1:
		var hz := MeshInstance3D.new()
		hz.mesh = mi.mesh
		hz.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var hm := ShaderMaterial.new()
		hm.shader = HAZE_SHADER
		hm.render_priority = -1
		hm.set_shader_parameter("noise_tex", NOISE_TEX)
		hm.set_shader_parameter("distortion", float(_a().get("haze_distortion", 0.012)))
		hz.material_override = hm
		mi.add_child(hz)
		hz.scale = Vector3(1.6, 1.15, 1.6)
		mats.append(hm)
	var tw := mi.create_tween()
	tw.tween_method(func(v: float) -> void:
		for m in mats:
			m.set_shader_parameter("life", v), 0.0, 1.0, maxf(life, 0.05))
	tw.tween_callback(mi.queue_free)
	return mi


## Matériau de feu en volume (une instance par flamme : sa vie est animée).
static func fire_material(energy := 1.5, seed := 0.0) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = FIRE_SHADER
	m.set_shader_parameter("noise_tex", NOISE_TEX)
	m.set_shader_parameter("deep_color", DEEP)
	m.set_shader_parameter("body_color", FIRE)
	m.set_shader_parameter("core_color", CORE)
	var e := energy * float(_a().get("energy_scale", 1.0))
	m.set_shader_parameter("energy", e)
	m.set_shader_parameter("core_energy", e * float(_a().get("core_ratio", 2.1)))
	m.set_shader_parameter("opacity", float(_a().get("fire_opacity", 1.0)))
	m.set_shader_parameter("seed", seed)
	return m


## Feu entretenu partagé (traînes, éclats en vol) : vie ignorée, tête nette.
static func _shared_fire() -> ShaderMaterial:
	if _trail_mat == null:
		_trail_mat = fire_material(float(_a().get("trail_energy", 1.7)))
		_trail_mat.set_shader_parameter("core_energy", float(_a().get("trail_energy", 1.7)) \
			* float(_a().get("energy_scale", 1.0)) * float(_a().get("trail_core_ratio", 1.4)))
		_trail_mat.set_shader_parameter("persistent", 1.0)
		_trail_mat.set_shader_parameter("base_fade", 0.0)
		_trail_mat.set_shader_parameter("scroll", 2.2)
	return _trail_mat


## Traîne de feu en tube accrochée à un croissant (suit ses déplacements, s'efface au repos). Null en « peint ».
static func crescent_trail() -> MeshInstance3D:
	if not aaa():
		return null
	var k: Dictionary = _a().get("crescent_trail", {})
	var t := FxTrail.make(_shared_fire(), float(k.get("radius", 0.2)), int(k.get("points", 12)),
		float(k.get("full_speed", 9.0)))
	t.name = "TraineFeu"
	return t


## Gaine de feu d'un croissant (éclat d'obsidienne, pointe vers −Z) : lame de feu pleine un peu plus grande que la
## pierre, visible quand le croissant est lancé (`severe_crescents.gd` l'allume hors de l'orbite). Null en « peint ».
static func crescent_sheath() -> MeshInstance3D:
	if not aaa():
		return null
	var k: Dictionary = _a().get("sheath", {})
	var length := float(k.get("length", 0.72))
	var mi := MeshInstance3D.new()
	mi.name = "GaineFeu"
	mi.mesh = FxMeshes.spear(length, float(k.get("width", 0.16)), float(k.get("thickness", 0.1)))
	mi.material_override = _shared_fire()
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.position = Vector3(0.0, 0.0, length * 0.5)
	mi.visible = false
	return mi


## Lame de feu d'un croissant lancé (AAA) : croissant PLEIN de ~1,3 m qui tourne à plat autour de l'éclat, tête
## jaune-blanc, queue orange qui s'effiloche — c'est elle qu'on voit partir et revenir depuis la caméra de jeu.
## Nœud indépendant (`top_level`) : `severe_crescents.gd` le place sur l'éclat et le fait tourner. Null en « peint ».
static func crescent_blade() -> MeshInstance3D:
	if not aaa():
		return null
	var k: Dictionary = _a().get("blade", {})
	var mi := MeshInstance3D.new()
	mi.name = "LameFeu"
	mi.top_level = true
	mi.mesh = FxMeshes.crescent_volume(float(k.get("radius", 0.65)), float(k.get("half_deg", 75.0)),
		float(k.get("width", 0.3)), float(k.get("thickness", 0.14)), 1.0)
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	if _blade_mat == null:
		_blade_mat = fire_material(float(k.get("energy", 2.0)))
		_blade_mat.set_shader_parameter("persistent", 1.0)
		_blade_mat.set_shader_parameter("base_fade", 0.0)
		_blade_mat.set_shader_parameter("flip_x", 1.0)
		_blade_mat.set_shader_parameter("scroll", 2.6)
		_blade_mat.set_shader_parameter("core_color", Color(str(k.get("edge_color", "#FFF1B8"))))
		_blade_mat.set_shader_parameter("core_energy", float(k.get("energy", 2.0)) * float(_a().get("energy_scale", 1.0)) \
			* float(k.get("core_ratio", 2.4)))
	mi.material_override = _blade_mat
	mi.visible = false
	return mi


## Traîne de feu temporaire sur `body` (dash, comète) : suit le corps `seconds` s puis se résorbe.
static func attach_trail(body: Node3D, offset: Vector3, radius: float, seconds: float) -> void:
	if body == null or not body.is_inside_tree():
		return
	var t := FxTrail.make(_shared_fire(), radius, int(_a().get("body_trail_points", 10)),
		float(_a().get("body_trail_full_speed", 8.0)))
	t.set("offset", offset)
	body.add_child(t)
	t.create_tween().tween_callback(func() -> void: t.call("expire", 0.2)).set_delay(seconds)


## Croissant de feu EN VOLUME (finisher) : lame pleine à la rampe de Sévère, traîne lumineuse en retard, distorsion
## de l'air (qualité moyenne et haute), étincelles et braises le long du geste. Mêmes règles que l'entaille du
## Fantassin (R-A1, R-A2), sa propre matière : du feu qui coule, pas de l'acier.
static func fire_crescent(parent: Node, origin: Vector3, dir: Vector3, radius: float, half_deg: float, side: float,
		tilt_deg: float, k: Dictionary) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var life := float(k.get("life_s", 0.34))
	var sweep := float(k.get("sweep_part", 0.3))
	_count += 1
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = origin
	pivot.global_rotation = Vector3(0.0, atan2(-dir.x, -dir.z), 0.0)
	pivot.rotate_object_local(Vector3.FORWARD, deg_to_rad(tilt_deg))
	var mats: Array[ShaderMaterial] = []
	var vol := MeshInstance3D.new()
	vol.mesh = FxMeshes.crescent_volume(radius, half_deg, float(k.get("width", 0.6)), float(k.get("thickness", 0.26)), side)
	vol.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var vm := _volume_material(k, sweep)
	vol.material_override = vm
	pivot.add_child(vol)
	mats.append(vm)
	for mode in ([0, 1] if FxShock.quality(parent) >= 1 else [0]):
		var tr := MeshInstance3D.new()
		tr.mesh = FxMeshes.ribbon(radius * 1.04, half_deg * 1.05, float(k.get("trail_width", 0.9)) * (1.15 if mode == 1 else 1.0), side)
		tr.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var tm := ShaderMaterial.new()
		tm.shader = TRAIL_SHADER
		tm.set_shader_parameter("noise_tex", NOISE_TEX)
		tm.set_shader_parameter("mode", mode)
		tm.set_shader_parameter("color", FIRE)
		tm.set_shader_parameter("energy", float(k.get("trail_energy", 1.5)))
		tm.set_shader_parameter("opacity", float(k.get("trail_opacity", 0.5)))
		tm.set_shader_parameter("distortion", float(k.get("distortion", 0.02)))
		tm.set_shader_parameter("sweep_part", sweep)
		tm.set_shader_parameter("lag", 0.08 if mode == 0 else 0.12)
		tm.set_shader_parameter("seed", float(_count % 17) * 3.7 + 1.3)
		tr.material_override = tm
		pivot.add_child(tr)
		mats.append(tm)
	var tw := pivot.create_tween()
	tw.tween_method(func(v: float) -> void:
		for m in mats:
			m.set_shader_parameter("life", v), 0.0, 1.0, life)
	tw.tween_callback(pivot.queue_free)
	var xf := pivot.global_transform
	for j in 2:
		var t := (float(j) + 1.0) / 2.0
		var ang := lerpf(deg_to_rad(half_deg), -deg_to_rad(half_deg), t) * side
		var at := xf * (Vector3(-sin(ang), 0.0, -cos(ang)) * radius)
		pivot.create_tween().tween_callback(func() -> void:
			FxBursts.emit(parent, FxBursts.SPARKS, at, (at - origin + Vector3.UP * 0.4).normalized(), CORE.lerp(FIRE, 0.35),
				int(k.get("sparks", 10)) / 2, 1.0)
			FxBursts.emit(parent, FxBursts.EMBERS, at, Vector3.UP, FIRE, int(k.get("embers", 8)) / 2)
			if j == 1:
				HitImpact.flash_light(parent, at, FIRE, float(k.get("light_energy", 1.6)), radius * 2.0, 0.14)).set_delay(life * sweep * t)


## Matériau « énergie en volume » à la rampe de feu de Sévère (croissants, comète).
static func _volume_material(k: Dictionary, sweep: float) -> ShaderMaterial:
	var vm := ShaderMaterial.new()
	vm.shader = VOLUME_SHADER
	vm.set_shader_parameter("noise_tex", NOISE_TEX)
	vm.set_shader_parameter("deep_color", DEEP)
	vm.set_shader_parameter("body_color", FIRE)
	vm.set_shader_parameter("core_color", CORE)
	var scale := float(_a().get("volume_scale", 1.0))
	vm.set_shader_parameter("energy", float(k.get("energy", 1.7)) * scale)
	vm.set_shader_parameter("core_energy", float(k.get("core_energy", 3.6)) * scale)
	vm.set_shader_parameter("sweep_part", sweep)
	vm.set_shader_parameter("seed", float(_count % 17) * 3.7)
	return vm


## Trois variantes de langue de flamme unitaire (hauteur 1, rayon 1), mises à l'échelle par nœud : le cache de
## maillages ne grossit pas avec la variété des tailles.
static func _tongue_mesh(v: int) -> ArrayMesh:
	var twist: Array = [0.3, 0.45, 0.18]
	var lean: Array = [0.0, 0.16, -0.12]
	return FxMeshes.flame_tongue(1.0, 1.0, float(twist[v % 3]), float(lean[v % 3]))


static func _prepare_ember_resources() -> void:
	if _ember_process == null:
		_ember_process = ParticleProcessMaterial.new()
		_ember_process.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_SPHERE
		_ember_process.emission_sphere_radius = 1.0
		_ember_process.direction = Vector3.UP
		_ember_process.spread = 35.0
		_ember_process.initial_velocity_min = 0.6
		_ember_process.initial_velocity_max = 1.0
		_ember_process.gravity = Vector3(0.0, 1.2, 0.0)
		_ember_process.damping_min = 0.8
		_ember_process.damping_max = 1.6
		_ember_process.turbulence_enabled = true
		_ember_process.turbulence_noise_strength = 2.0
		_ember_process.turbulence_noise_scale = 3.0
		_ember_process.scale_min = 0.5
		_ember_process.scale_max = 1.3
		var ramp := Gradient.new()
		ramp.set_color(0, Color(1.0, 0.9, 0.55, 1.0))
		ramp.set_color(1, Color(0.7, 0.1, 0.02, 0.0))
		ramp.add_point(0.35, Color(1.0, 0.45, 0.1, 1.0))
		var tex := GradientTexture1D.new()
		tex.gradient = ramp
		_ember_process.color_ramp = tex
		_ember_mesh = QuadMesh.new()
		_ember_mesh.size = Vector2(0.06, 0.06)
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
		m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
		m.vertex_color_use_as_albedo = true
		m.albedo_color = Color(2.5, 2.5, 2.5)
		_ember_mesh.material = m


static func _h(n: int, k: int) -> float:
	return fposmod(sin(float(n * 131 + k * 17)) * 43758.5453, 1.0)
