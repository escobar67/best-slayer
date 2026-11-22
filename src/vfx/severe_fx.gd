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

const FIRE := Color(1.0, 0.42, 0.1)
const CORE := Color(1.0, 0.86, 0.45)
const SMOKE := Color(0.16, 0.13, 0.12)

static var _count := 0
static var _quad: QuadMesh
static var _plane: PlaneMesh
static var _ember_process: ParticleProcessMaterial
static var _ember_mesh: QuadMesh
static var _trail_process: ParticleProcessMaterial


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
	var tw := zone.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.4, 1.0, 0.8)
	tw.tween_callback(zone.queue_free)


## Braises qui montent en tourbillonnant (particules GPU, un seul tir).
static func embers(parent: Node, center: Vector3, count: int, radius := 0.6, life := 1.0, speed := 2.5) -> void:
	if parent == null or not parent.is_inside_tree() or count <= 0:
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

## Éruption (onde de l'attaque aérienne, détonation du sceau) : sol roussi, couronne de flammes qui jaillit du centre
## vers le bord, gerbe de braises, fumée, lumière chaude.
static func eruption(parent: Node, center: Vector3, radius: float, strength := 1.0) -> void:
	var e: Dictionary = cfg().get("eruption", {})
	scorch(parent, center, radius * 1.05, float(e.get("scorch_life_s", 1.8)))
	flame(parent, center, float(e.get("core_height", 2.6)) * strength, 1.2 * strength, 0.55, 2.0)
	flame_ring(parent, center, radius * 0.45, int(e.get("inner_flames", 5)), 1.7 * strength, 0.5, 0.06)
	flame_ring(parent, center, radius * 0.85, int(e.get("outer_flames", 9)), 1.2 * strength, 0.45, 0.14)
	embers(parent, center + Vector3.UP * 0.3, int(e.get("embers", 40)), radius * 0.6, 1.2, 3.5)
	smoke(parent, center, int(e.get("smoke", 5)), radius * 0.6, 1.2, 1.3)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.2, FIRE, float(e.get("light_energy", 3.5)) * strength, radius * 2.5, 0.3)


## Sceau de braise posé : tache roussie tenue + flammes basses sur son bord rongé. Renvoie la tache (à libérer).
static func seal_zone(parent: Node, center: Vector3, radius: float) -> MeshInstance3D:
	var zone := scorch(parent, center, radius, 0.0, true)
	flame_ring(parent, center, radius * 0.9, int(cfg().get("seal", {}).get("rim_flames", 7)), 0.7, 0.6, 0.1)
	embers(parent, center + Vector3.UP * 0.1, 14, radius * 0.7, 1.0, 2.0)
	return zone


## Pulsation du sceau : les braises s'embrasent, quelques langues de flamme jaillissent dans la zone.
static func seal_pulse(parent: Node, zone: MeshInstance3D, center: Vector3, radius: float) -> void:
	pulse_scorch(zone)
	var s: Dictionary = cfg().get("seal", {})
	for i in int(s.get("pulse_flames", 4)):
		_count += 1
		var a := TAU * _h(_count, 0)
		var p := center + Vector3(cos(a), 0.0, sin(a)) * radius * sqrt(_h(_count, 1)) * 0.8
		flame(parent, p, lerpf(0.9, 1.6, _h(_count, 2)), 0.5, 0.42)
	embers(parent, center + Vector3.UP * 0.2, int(s.get("pulse_embers", 16)), radius * 0.6, 0.9, 2.8)
	HitImpact.flash_light(parent, center + Vector3.UP * 0.8, FIRE, 1.6, radius * 2.2, 0.2)


## Séparation des croissants (troisième clic) : éclat de flamme à chaque croissant.
static func split_burst(parent: Node, pos: Vector3) -> void:
	flame(parent, pos - Vector3.UP * 0.4, 1.1, 0.6, 0.32, 2.0)
	ImpactSparks.spawn(parent, pos, Vector3.UP, CORE, 8, 7.0, 0.3, 1.0)


## Envol / pose (lévitation) : souffle de chaleur, quelques braises et une fumée légère. Pas d'anneau.
static func lift(parent: Node, ground: Vector3, landing: bool) -> void:
	embers(parent, ground + Vector3.UP * 0.1, 10 if landing else 16, 0.5, 0.8, 2.0)
	smoke(parent, ground, 2, 0.4, 0.7, 0.8)


## Glissade (dash) : sillage de fumée et de braises.
static func dash(parent: Node, feet: Vector3, dir: Vector3) -> void:
	smoke(parent, feet - dir * 0.4, 3, 0.35, 0.8, 0.8)
	embers(parent, feet + Vector3.UP * 0.4, 14, 0.4, 0.7, 2.5)
	scorch(parent, feet, 0.8, 1.0)


## Geste de la main (lancer des croissants) : langue de flamme brève au poing et braises.
static func cast_flick(parent: Node, hand: Vector3, dir: Vector3, finisher: bool) -> void:
	flame(parent, hand - Vector3.UP * 0.5 + dir * 0.4, 1.0 if finisher else 0.7, 0.45, 0.25, 2.4)
	embers(parent, hand, 10 if finisher else 5, 0.25, 0.6, 3.0)


## Ultime « Couronne ardente », préparation : une couronne de flammes s'élève autour d'elle.
static func crown_windup(parent: Node, center: Vector3, duration: float) -> void:
	var u: Dictionary = cfg().get("ultimate", {})
	flame_ring(parent, center, float(u.get("crown_radius", 1.5)), int(u.get("crown_flames", 10)), 2.2, duration + 0.2, duration * 0.4)
	embers(parent, center + Vector3.UP * 0.5, 30, 1.2, duration + 0.4, 2.0)
	HitImpact.flash_light(parent, center + Vector3.UP * 1.5, FIRE, 2.0, 5.0, duration)


## Ultime, front de la vague : une rangée de flammes à la distance `reach` dans l'éventail (appelée pendant l'avancée).
static func crown_front(parent: Node, origin: Vector3, dir: Vector3, reach: float, half_deg: float) -> void:
	var n := int(cfg().get("ultimate", {}).get("front_flames", 5))
	for i in n:
		var t := (float(i) + 0.5) / float(n)
		var d := dir.rotated(Vector3.UP, deg_to_rad(lerpf(-half_deg, half_deg, t)))
		flame(parent, origin + d * reach, lerpf(1.4, 2.2, 1.0 - absf(t - 0.5) * 2.0), 0.8, 0.4, 2.0)


## Touche d'une flammèche ou d'un tesson : petite flamme et braises sur la cible.
static func bolt_hit(parent: Node, pos: Vector3) -> void:
	flame(parent, pos - Vector3.UP * 0.5, 0.9, 0.5, 0.3)
	embers(parent, pos, 6, 0.2, 0.6, 3.0)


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
