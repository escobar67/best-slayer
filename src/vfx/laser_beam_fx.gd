extends RefCounted
## Laser du Crapaud (Mère-Crachat, attaque `jet`), refait au niveau AAA le 2026-12-10 (retour de Juan David : « pas un
## vrai rayon, pas pro », « il ne sort pas toujours de la bouche » ; puis « un gros laser qui traverse toute la map »,
## « une charge plus longue où l'on sent la gueule chauffer »). Trois temps :
##  - charge : un trait de visée file de la bouche à travers l'arène ; la gueule chauffe (éclat qui grossit et
##    vacille, lueur verte qui monte sur le boss), aspire des grains d'énergie et crépite d'étincelles ;
##  - tir : un gros faisceau en volume (couches de tubes `laser_tube.gdshader`, 4e retour du 2026-12-11 : cœur fin,
##    gaine verte striée, volutes d'énergie érodées (v6 : plus de ressort), halo doux ; plus de ruban plat ni de blanc qui noie la tête) part
##    d'un coup, s'élargit puis se stabilise ; éclat à la bouche, explosion à l'impact (éclat, gerbes, fumée, onde au
##    sol, brûlure qui reste), lumières à la bouche et à l'impact ;
##  - extinction : le faisceau s'amincit et s'éteint.
## Les extrémités sont posées en coordonnées monde par le shader : le faisceau colle à la bouche quelle que soit la
## pose. Purement visuel : le coup est décidé par le boss (`laser_lock.gd`). Réglages : `jet > beam` de `bosses.json`.
##
## Exemple : var fx := LaserBeamFx.make(get_parent(), cfg)
##           LaserBeamFx.aim(fx, bouche, impact, delta)   # à chaque image (après l'animation)
##           LaserBeamFx.set_charge(fx, 0.6) ; LaserBeamFx.fire(fx) ; LaserBeamFx.set_fire(fx, 1.0)

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const BEAM_SHADER := preload("res://assets/shaders/laser_beam.gdshader")
const FLARE_SHADER := preload("res://assets/shaders/laser_flare.gdshader")
const RETICLE_SHADER := preload("res://assets/shaders/laser_reticle.gdshader")
const TUBE_SHADER := preload("res://assets/shaders/laser_tube.gdshader")
const HEAT_SHADER := preload("res://assets/shaders/laser_heat.gdshader")
const POOL_SHADER := preload("res://assets/shaders/fx_light_pool.gdshader")
## Tours du tube autour de l'axe (24 côtés : les volutes restent rondes près de la caméra).
const TUBE_SIDES := 24
## Couches du faisceau si `beam > layers` manque : cœur fin, gaine striée, volutes d'énergie érodées (rayon × `radius` ; le halo vient du bloom).
const DEFAULT_LAYERS := [
	{"id": "Faisceau", "radius": 0.15, "tint": "core", "energy": 2.0, "edge_power": 0.7, "streaks": 0.5, "wobble": 0.1},
	{"id": "Gaine", "radius": 0.7, "tint": "color", "energy": 0.35, "edge_power": 1.1, "streaks": 1.0, "rings": 0.5,
			"wobble": 0.12},
	{"id": "Energie", "radius": 0.9, "tint": "spiral", "energy": 0.55, "edge_power": 0.7, "erosion": 0.5, "wobble": 0.15},
	{"id": "Volutes", "radius": 1.0, "tint": "color", "energy": 0.3, "edge_power": 1.2, "erosion": 0.68,
			"wisp_stretch": 9.0, "wisp_speed": 18.0, "wobble": 0.25},
]
## Segments du ruban le long du faisceau (le pincement à la bouche et les ondes restent lisses).
const SEGMENTS := 48
## Boîte de visibilité du ruban : ses sommets sont placés en monde par le shader, la boîte doit couvrir l'arène.
const CULL_BOX := AABB(Vector3(-200.0, -20.0, -200.0), Vector3(400.0, 80.0, 400.0))


## Effet prêt, enfant de `parent`, éteint (visée et tir à zéro). `cfg` : `jet > beam` de `bosses.json`.
static func make(parent: Node, cfg: Dictionary) -> Node3D:
	var root := Node3D.new()
	root.name = "Laser"
	var color := Color(str(cfg.get("color", "#9BFF3C")))
	var core := Color(str(cfg.get("core", "#F2FFD8")))
	var halo := Color(str(cfg.get("halo", "#4CFF1E")))
	var energy := float(cfg.get("energy", 3.0))
	var tints := {"core": core, "color": color, "halo": halo, "spiral": Color(str(cfg.get("spiral", "#5CFF2A")))}
	var layer_names: Array[String] = []
	for layer: Dictionary in cfg.get("layers", DEFAULT_LAYERS):
		var tube := _tube(layer, float(cfg.get("radius", 0.6)), tints.get(str(layer.get("tint", "color")), color))
		root.add_child(tube)
		layer_names.append(tube.name)
	root.add_child(_ribbon("Visee", float(cfg.get("sight_width", 0.22)), halo, color, core, energy * 0.6, 0.3))
	root.add_child(_flare("Bouche", float(cfg.get("muzzle_flare", 2.4)), color, core, energy))
	root.add_child(_flare("Impact", float(cfg.get("impact_flare", 4.5)), color, core, energy))
	root.add_child(_light("Lueur", color, float(cfg.get("light_range", 7.0))))
	root.add_child(_light("LueurBouche", color, float(cfg.get("light_range", 7.0)) * 0.7))
	root.add_child(_motes(cfg, color, core))
	# v5 : brume de chaleur autour du faisceau, lumières qui éclairent le sol tout du long, flux de particules
	var heat := _tube({"id": "Chaleur", "radius": float(cfg.get("heat_radius", 1.1))}, float(cfg.get("radius", 0.6)),
			color, HEAT_SHADER)
	heat.material_override.render_priority = -1
	(heat.material_override as ShaderMaterial).set_shader_parameter("distortion", float(cfg.get("heat_distortion", 0.006)))
	root.add_child(heat)
	for i in int(cfg.get("ground_lights", 5)):
		root.add_child(_light("Sol%d" % i, color, float(cfg.get("ground_light_range", 6.0))))
	root.add_child(_flux(cfg, color, core))
	# v7 : poussières d'énergie et étincelles qui se détachent du rayon et filent vers le mur
	root.add_child(_dust(cfg, color, core))
	root.add_child(_shed_sparks(cfg, color, core))
	root.add_child(_ground_pool(cfg, color))
	root.set_meta(&"beam", {"cfg": cfg, "layers": layer_names, "color": color, "from": Vector3.ZERO, "to": Vector3.ZERO, "fire": 0.0,
			"charge": 0.0, "fx_t": 0.0, "fired_t": -1.0, "crackle_t": 0.0})
	parent.add_child(root)
	set_charge(root, 0.0)
	set_fire(root, 0.0)
	return root


## Extrémités courantes `[bouche, impact]` (posées par `aim`).
static func endpoints(beam: Node3D) -> Array:
	var data: Dictionary = beam.get_meta(&"beam")
	return [data["from"], data["to"]]


## Pose le faisceau de `from` (bouche du canon) à `to` (impact). À appeler à chaque image, après l'animation.
static func aim(beam: Node3D, from: Vector3, to: Vector3, delta: float) -> void:
	if not is_instance_valid(beam):
		return
	var data: Dictionary = beam.get_meta(&"beam")
	data["from"] = from
	data["to"] = to
	for ribbon_name: String in data["layers"] + ["Visee", "Chaleur"]:
		var mat := (beam.get_node(ribbon_name) as MeshInstance3D).material_override as ShaderMaterial
		mat.set_shader_parameter("p0", from)
		mat.set_shader_parameter("p1", to)
	(beam.get_node("Bouche") as Node3D).global_position = from
	(beam.get_node("Aspiration") as Node3D).global_position = from
	(beam.get_node("LueurBouche") as Node3D).global_position = from
	# Lumières de sol réparties le long du faisceau, au-dessus du sol (le rayon éclaire tout son trajet)
	var n_ground := int(data["cfg"].get("ground_lights", 5))
	for i in n_ground:
		var at := from.lerp(to, (float(i) + 0.5) / float(n_ground))
		(beam.get_node("Sol%d" % i) as Node3D).global_position = Vector3(at.x, maxf(at.y - 0.6, 0.6), at.z)
	# Lueur verte couchée sur le sol sous tout le faisceau (éclairage visible quel que soit le moteur de rendu)
	var pool := beam.get_node("SolLueur") as MeshInstance3D
	var flat := Vector3(to.x - from.x, 0.0, to.z - from.z)
	if flat.length() > 0.1:
		var mid := (from + to) * 0.5
		pool.global_position = Vector3(mid.x, to.y - float(data["cfg"].get("far_height", 1.4)) + 0.04, mid.z)
		pool.global_basis = Basis.looking_at(flat.normalized(), Vector3.UP) * Basis.from_scale(Vector3(1.0, 1.0, flat.length()))
	var flux := beam.get_node("Flux") as Node3D
	flux.global_position = from
	if (to - from).length() > 0.1:
		flux.look_at(to, Vector3.UP if absf((to - from).normalized().y) < 0.95 else Vector3.RIGHT)
	# Poussières et étincelles : émises dans une boîte qui couvre tout le faisceau, tournée comme lui
	var reach := (to - from).length()
	for shed_name: String in ["Poussieres", "Etincelles"]:
		var shed := beam.get_node(shed_name) as CPUParticles3D
		shed.global_position = (from + to) * 0.5
		if reach > 0.1:
			shed.look_at(to, Vector3.UP if absf((to - from).normalized().y) < 0.95 else Vector3.RIGHT)
		var r := float(data["cfg"].get("radius", 0.6)) * float(data["cfg"].get(
				"dust_spread" if shed_name == "Poussieres" else "shed_spread", 1.2))
		shed.emission_box_extents = Vector3(r, r, maxf(reach * 0.5, 0.1))
	(beam.get_node("Impact") as Node3D).global_position = to + Vector3.UP * 0.6
	(beam.get_node("Lueur") as Node3D).global_position = to + Vector3.UP * 1.0
	_tick_charge(beam, data, delta)
	_tick_impact(beam, data, delta)


## Charge de la gueule pendant la visée, 0..1 : trait de visée, éclat et lueur de la bouche qui grossissent.
static func set_charge(beam: Node3D, k: float) -> void:
	if not is_instance_valid(beam):
		return
	var data: Dictionary = beam.get_meta(&"beam")
	data["charge"] = clampf(k, 0.0, 1.0)
	_refresh(beam, data)


## Intensité du tir, 0..1 (enveloppe `LaserLock.fire_envelope`) : largeur et éclat du faisceau, de l'impact et des lumières.
static func set_fire(beam: Node3D, k: float) -> void:
	if not is_instance_valid(beam):
		return
	var data: Dictionary = beam.get_meta(&"beam")
	data["fire"] = clampf(k, 0.0, 1.0)
	_refresh(beam, data)


## Départ du tir : éclat d'ouverture (le faisceau part plus large puis se resserre), explosion à l'impact, brûlure au
## sol. Appelé une fois, au moment où le laser part.
static func fire(beam: Node3D) -> void:
	if not is_instance_valid(beam):
		return
	var data: Dictionary = beam.get_meta(&"beam")
	data["fired_t"] = 0.0
	# Le flux de particules traverse tout le faisceau pendant sa durée de vie
	var flux := beam.get_node("Flux") as CPUParticles3D
	var reach := (Vector3(data["to"]) - Vector3(data["from"])).length()
	flux.initial_velocity_min = reach / flux.lifetime
	flux.initial_velocity_max = reach / flux.lifetime * 1.08
	data["charge"] = 0.0
	var to: Vector3 = data["to"]
	var from: Vector3 = data["from"]
	var color: Color = data["color"]
	var parent := beam.get_parent()
	# Coup de départ à la gueule : la charge accumulée explose d'un coup
	FxBursts.emit(parent, FxBursts.FLARE, from, Vector3.UP, Color(color.lightened(0.6), 1.0), 2, 1.3, 7.0, 1.4)
	FxBursts.emit(parent, FxBursts.SPARKS, from, (to - from).normalized(), color.lightened(0.4), 36, 1.6, 1.6, 1.2, 40.0)
	FxBursts.emit(parent, FxBursts.SMOKE, from, Vector3.UP, Color(0.24, 0.3, 0.18, 0.7), 6, 1.2, 1.4, 1.2)
	FxBursts.emit(parent, FxBursts.FLARE, to + Vector3.UP * 0.5, Vector3.UP, Color(color.lightened(0.5), 1.0), 2, 1.0, 6.0, 1.6)
	FxBursts.emit(parent, FxBursts.SPARKS, to + Vector3.UP * 0.2, Vector3.UP, color.lightened(0.3), 28, 1.5, 1.4, 1.3, 75.0)
	FxBursts.emit(parent, FxBursts.DEBRIS, to + Vector3.UP * 0.2, Vector3.UP, Color(0.2, 0.22, 0.18), 6, 0.8, 1.2, 1.0, 60.0)
	FxBursts.emit(parent, FxBursts.SMOKE, to + Vector3.UP * 0.4, Vector3.UP, Color(0.24, 0.3, 0.18, 0.8), 8, 1.4, 1.6, 1.5)
	FxBursts.emit(parent, FxBursts.EMBERS, to + Vector3.UP * 0.3, Vector3.UP, color, 18, 1.6, 1.0, 1.4)
	_refresh(beam, data)


static func _refresh(beam: Node3D, data: Dictionary) -> void:
	var cfg: Dictionary = data["cfg"]
	var k := float(data["fire"])
	var charge := float(data["charge"])
	var fired := float(data["fired_t"])
	# Éclat d'ouverture : le faisceau part `open_burst` fois plus large et se resserre en `open_time` s
	var open := 1.0
	if fired >= 0.0:
		open = 1.0 + float(cfg.get("open_burst", 0.8)) * (1.0 - clampf(fired / float(cfg.get("open_time", 0.14)), 0.0, 1.0))
	for layer_name: String in data["layers"]:
		var tube := beam.get_node(layer_name) as MeshInstance3D
		tube.visible = k > 0.001
		var mat := tube.material_override as ShaderMaterial
		mat.set_shader_parameter("intensity", k * lerpf(1.0, 1.4, open - 1.0))
		# En s'éteignant, le faisceau s'amincit (il ne fait pas que pâlir) ; au départ il part plus large
		mat.set_shader_parameter("radius", float(tube.get_meta(&"radius")) * open * lerpf(0.3, 1.0, k))
	var sight := beam.get_node("Visee") as MeshInstance3D
	sight.visible = charge > 0.001 and k <= 0.001
	var sight_mat := sight.material_override as ShaderMaterial
	sight_mat.set_shader_parameter("intensity", 0.35 + 0.65 * charge * (0.75 + 0.25 * sin(Time.get_ticks_msec() * 0.03)))
	sight_mat.set_shader_parameter("width", float(sight.get_meta(&"width")) * lerpf(0.6, 1.6, charge))
	var muzzle := beam.get_node("Bouche") as MeshInstance3D
	# La gueule chauffe : l'éclat grossit avec la charge et vacille de plus en plus vite
	var now := Time.get_ticks_msec() * 0.001
	var flicker := 1.0 - 0.18 * charge * (0.5 + 0.5 * sin(now * lerpf(9.0, 38.0, charge)))
	var m_k := maxf(charge * charge * flicker, k * open)
	muzzle.visible = m_k > 0.001
	muzzle.scale = Vector3.ONE * lerpf(0.2, 1.0, m_k) * (1.0 + 0.6 * k)
	(muzzle.material_override as ShaderMaterial).set_shader_parameter("intensity", m_k)
	var motes := beam.get_node("Aspiration") as CPUParticles3D
	motes.emitting = charge > 0.05 and k <= 0.001
	motes.speed_scale = lerpf(0.8, 1.6, charge)
	var impact := beam.get_node("Impact") as MeshInstance3D
	impact.visible = k > 0.001
	impact.scale = Vector3.ONE * open * lerpf(0.5, 1.0, k)
	(impact.material_override as ShaderMaterial).set_shader_parameter("intensity",
			k * open * (0.85 + 0.15 * sin(now * 31.0)))
	(beam.get_node("Lueur") as OmniLight3D).light_energy = float(cfg.get("light", 6.0)) * k * open
	var heat := beam.get_node("Chaleur") as MeshInstance3D
	heat.visible = k > 0.001
	(heat.material_override as ShaderMaterial).set_shader_parameter("intensity", k)
	(beam.get_node("Flux") as CPUParticles3D).emitting = k > 0.05
	(beam.get_node("Poussieres") as CPUParticles3D).emitting = k > 0.05
	(beam.get_node("Etincelles") as CPUParticles3D).emitting = k > 0.05
	var pool := beam.get_node("SolLueur") as MeshInstance3D
	pool.visible = k > 0.001
	(pool.material_override as ShaderMaterial).set_shader_parameter("energy", float(cfg.get("ground_glow", 1.2)) * k * open)
	for i in int(cfg.get("ground_lights", 5)):
		(beam.get_node("Sol%d" % i) as OmniLight3D).light_energy = float(cfg.get("ground_light", 4.0)) * k * open
	(beam.get_node("LueurBouche") as OmniLight3D).light_energy = maxf(float(cfg.get("light", 6.0)) * k,
			float(cfg.get("charge_light", 8.0)) * charge * charge * flicker)


## Crépitement de la gueule pendant la charge : étincelles de plus en plus fréquentes.
static func _tick_charge(beam: Node3D, data: Dictionary, delta: float) -> void:
	var charge := float(data["charge"])
	if charge < 0.25 or float(data["fire"]) > 0.001:
		return
	data["crackle_t"] = float(data["crackle_t"]) - delta
	if float(data["crackle_t"]) > 0.0:
		return
	data["crackle_t"] = lerpf(0.22, 0.05, charge)
	var color: Color = data["color"]
	FxBursts.emit(beam.get_parent(), FxBursts.SPARKS, data["from"], Vector3.UP, color.lightened(0.4),
			int(lerpf(3.0, 9.0, charge)), 0.7, 0.8, 0.6, 180.0)


## Grains d'énergie aspirés par la gueule pendant la charge (cosmétique, moteur de particules).
static func _motes(cfg: Dictionary, color: Color, core: Color) -> CPUParticles3D:
	var radius := float(cfg.get("charge_radius", 3.5))
	var life := 0.45
	var ps := CPUParticles3D.new()
	ps.name = "Aspiration"
	ps.emitting = false
	ps.amount = int(cfg.get("charge_motes", 70))
	ps.lifetime = life
	ps.local_coords = true
	ps.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE_SURFACE
	ps.emission_sphere_radius = radius
	ps.gravity = Vector3.ZERO
	ps.initial_velocity_min = 0.0
	ps.initial_velocity_max = 0.0
	# Accélération vers le centre réglée pour que chaque grain atteigne la gueule en fin de vie : r = a·t² / 2
	var pull := 2.0 * radius / (life * life)
	ps.radial_accel_min = -pull
	ps.radial_accel_max = -pull * 0.9
	ps.orbit_velocity_min = 0.1
	ps.orbit_velocity_max = 0.3
	ps.scale_amount_min = 0.6
	ps.scale_amount_max = 1.3
	var ramp := Gradient.new()
	ramp.set_color(0, Color(color, 0.0))
	ramp.add_point(0.35, Color(color.lightened(0.2), 1.0))
	ramp.set_color(ramp.get_point_count() - 1, Color(core, 1.0))
	ps.color_ramp = ramp
	var quad := QuadMesh.new()
	quad.size = Vector2(0.14, 0.14)
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	mat.vertex_color_use_as_albedo = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	var dot := GradientTexture2D.new()
	dot.fill = GradientTexture2D.FILL_RADIAL
	dot.fill_from = Vector2(0.5, 0.5)
	dot.fill_to = Vector2(0.5, 0.0)
	dot.width = 32
	dot.height = 32
	var g := Gradient.new()
	g.set_color(0, Color.WHITE)
	g.set_color(1, Color(1, 1, 1, 0))
	dot.gradient = g
	mat.albedo_texture = dot
	quad.material = mat
	ps.mesh = quad
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return ps


## Flux d'énergie qui file de la bouche à l'impact pendant le tir : traits fins couchés le long du faisceau
## (cosmétique, moteur de particules). Le nœud est tourné vers l'impact par `aim` (−Z = sens du tir).
static func _flux(cfg: Dictionary, color: Color, core: Color) -> CPUParticles3D:
	var ps := CPUParticles3D.new()
	ps.name = "Flux"
	ps.emitting = false
	ps.amount = int(cfg.get("flux_count", 90))
	ps.lifetime = float(cfg.get("flux_life", 0.8))
	ps.local_coords = true
	ps.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	ps.emission_sphere_radius = float(cfg.get("radius", 0.6)) * float(cfg.get("flux_spread", 0.6))
	ps.direction = Vector3(0.0, 0.0, -1.0)
	ps.spread = 2.0
	ps.gravity = Vector3.ZERO
	ps.initial_velocity_min = 60.0
	ps.initial_velocity_max = 66.0
	ps.scale_amount_min = 0.6
	ps.scale_amount_max = 1.4
	var ramp := Gradient.new()
	ramp.set_color(0, Color(core, 0.0))
	ramp.add_point(0.1, Color(core, 1.0))
	ramp.set_color(ramp.get_point_count() - 1, Color(color, 0.0))
	ps.color_ramp = ramp
	# Trait = deux quads croisés couchés le long de −Z (le sens du tir) : lisible de profil comme d'au-dessus,
	# toujours aligné sur le faisceau, jamais un carré face caméra.
	var half_w := 0.035
	var half_l := float(cfg.get("flux_length", 1.8)) * 0.5
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for side: Vector3 in [Vector3.RIGHT, Vector3.UP]:
		var c: Array[Vector3] = [side * -half_w + Vector3(0, 0, -half_l), side * half_w + Vector3(0, 0, -half_l),
				side * half_w + Vector3(0, 0, half_l), side * -half_w + Vector3(0, 0, half_l)]
		for idx: int in [0, 1, 2, 0, 2, 3]:
			st.add_vertex(c[idx])
	var streak := st.commit()
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.vertex_color_use_as_albedo = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	# Près de la caméra, les traits deviendraient de grosses barres plates : ils s'effacent avant
	mat.distance_fade_mode = BaseMaterial3D.DISTANCE_FADE_PIXEL_ALPHA
	mat.distance_fade_min_distance = 3.0
	mat.distance_fade_max_distance = 10.0
	streak.surface_set_material(0, mat)
	ps.mesh = streak
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return ps


## Poussières d'énergie : points fins et lumineux semés tout le long du faisceau, qui s'en écartent en dérivant vers
## le mur (coordonnées monde : quand le rayon balaie, elles restent en traînée derrière lui). Cosmétique.
static func _dust(cfg: Dictionary, color: Color, core: Color) -> CPUParticles3D:
	var ps := CPUParticles3D.new()
	ps.name = "Poussieres"
	ps.emitting = false
	ps.amount = int(cfg.get("dust_count", 220))
	ps.lifetime = float(cfg.get("dust_life", 1.1))
	ps.local_coords = false
	ps.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	ps.emission_box_extents = Vector3.ONE
	ps.direction = Vector3(0.0, 0.0, -1.0)
	ps.spread = 50.0
	ps.gravity = Vector3(0.0, float(cfg.get("dust_lift", 0.6)), 0.0)
	var speed := float(cfg.get("dust_speed", 5.0))
	ps.initial_velocity_min = speed * 0.4
	ps.initial_velocity_max = speed
	ps.damping_min = speed * 0.5
	ps.damping_max = speed * 0.9
	ps.scale_amount_min = 0.4
	ps.scale_amount_max = 1.2
	var ramp := Gradient.new()
	ramp.set_color(0, Color(core, 0.0))
	ramp.add_point(0.08, Color(core, 1.0))
	ramp.add_point(0.45, Color(color.lightened(0.2), 0.9))
	ramp.set_color(ramp.get_point_count() - 1, Color(color, 0.0))
	ps.color_ramp = ramp
	ps.mesh = _dot_quad(float(cfg.get("dust_size", 0.07)))
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return ps


## Étincelles qui jaillissent des flancs du faisceau : traits fins alignés sur leur vitesse, projetés vers le mur et
## qui retombent (gravité). Coordonnées monde. Cosmétique.
static func _shed_sparks(cfg: Dictionary, color: Color, core: Color) -> CPUParticles3D:
	var ps := CPUParticles3D.new()
	ps.name = "Etincelles"
	ps.emitting = false
	ps.amount = int(cfg.get("shed_count", 70))
	ps.lifetime = float(cfg.get("shed_life", 0.55))
	ps.local_coords = false
	ps.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	ps.emission_box_extents = Vector3.ONE
	ps.direction = Vector3(0.0, 0.0, -1.0)
	ps.spread = 65.0
	ps.gravity = Vector3(0.0, -float(cfg.get("shed_gravity", 9.0)), 0.0)
	var speed := float(cfg.get("shed_speed", 11.0))
	ps.initial_velocity_min = speed * 0.5
	ps.initial_velocity_max = speed
	ps.damping_min = 2.0
	ps.damping_max = 4.0
	ps.particle_flag_align_y = true
	ps.scale_amount_min = 0.5
	ps.scale_amount_max = 1.2
	var ramp := Gradient.new()
	ramp.set_color(0, Color(core, 1.0))
	ramp.add_point(0.5, Color(color.lightened(0.3), 1.0))
	ramp.set_color(ramp.get_point_count() - 1, Color(color, 0.0))
	ps.color_ramp = ramp
	# Trait = deux quads croisés le long de Y (aligné sur la vitesse par particle_flag_align_y)
	var half_w := 0.03
	var half_l := float(cfg.get("shed_length", 0.35)) * 0.5
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for side: Vector3 in [Vector3.RIGHT, Vector3.BACK]:
		var c: Array[Vector3] = [side * -half_w + Vector3(0, -half_l, 0), side * half_w + Vector3(0, -half_l, 0),
				side * half_w + Vector3(0, half_l, 0), side * -half_w + Vector3(0, half_l, 0)]
		for idx: int in [0, 1, 2, 0, 2, 3]:
			st.add_vertex(c[idx])
	var streak := st.commit()
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.vertex_color_use_as_albedo = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.distance_fade_mode = BaseMaterial3D.DISTANCE_FADE_PIXEL_ALPHA
	mat.distance_fade_min_distance = 1.5
	mat.distance_fade_max_distance = 4.0
	streak.surface_set_material(0, mat)
	ps.mesh = streak
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return ps


## Point lumineux doux face caméra (disque en dégradé, additif), `size` m de côté.
static func _dot_quad(size: float) -> QuadMesh:
	var quad := QuadMesh.new()
	quad.size = Vector2(size, size)
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	mat.vertex_color_use_as_albedo = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	var dot := GradientTexture2D.new()
	dot.fill = GradientTexture2D.FILL_RADIAL
	dot.fill_from = Vector2(0.5, 0.5)
	dot.fill_to = Vector2(0.5, 0.0)
	dot.width = 32
	dot.height = 32
	var g := Gradient.new()
	g.set_color(0, Color.WHITE)
	g.add_point(0.3, Color(1, 1, 1, 0.8))
	g.set_color(g.get_point_count() - 1, Color(1, 1, 1, 0))
	dot.gradient = g
	mat.albedo_texture = dot
	quad.material = mat
	return quad


## Lueur posée au sol sous le faisceau (`fx_light_pool.gdshader` étiré : une traînée de lumière douce, aucun bord ni
## anneau). Quad couché de `ground_glow_width` m de large sur 1 m de long, étiré par `aim` à la longueur du tir.
static func _ground_pool(cfg: Dictionary, color: Color) -> MeshInstance3D:
	var quad := QuadMesh.new()
	quad.orientation = PlaneMesh.FACE_Y
	quad.size = Vector2(float(cfg.get("ground_glow_width", 5.0)), 1.0)
	var node := MeshInstance3D.new()
	node.name = "SolLueur"
	node.mesh = quad
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	node.extra_cull_margin = 80.0
	var mat := ShaderMaterial.new()
	mat.shader = POOL_SHADER
	mat.set_shader_parameter("color", color)
	mat.set_shader_parameter("energy", 0.0)
	mat.set_shader_parameter("falloff", float(cfg.get("ground_glow_falloff", 1.4)))
	mat.set_shader_parameter("breakup", 0.5)
	node.material_override = mat
	node.visible = false
	return node


static func _tick_impact(beam: Node3D, data: Dictionary, delta: float) -> void:
	if float(data["fired_t"]) >= 0.0:
		data["fired_t"] = float(data["fired_t"]) + delta
		_refresh(beam, data)
	if float(data["fire"]) <= 0.001:
		return
	data["fx_t"] = float(data["fx_t"]) - delta
	if float(data["fx_t"]) > 0.0:
		return
	data["fx_t"] = 0.04
	var to: Vector3 = data["to"]
	var from: Vector3 = data["from"]
	var color: Color = data["color"]
	var back := -Vector3(to.x - from.x, 0.0, to.z - from.z).normalized()
	var parent := beam.get_parent()
	# Le mur encaisse : gerbes d'étincelles qui rebondissent vers le boss, éclats, fumée épaisse, éclair toutes les 0,12 s
	data["impact_n"] = int(data.get("impact_n", 0)) + 1
	var spray := (Vector3.UP * 0.6 + back).normalized()
	FxBursts.emit(parent, FxBursts.SPARKS, to, spray, color.lightened(0.3), 26, 1.9, 1.7, 1.3, 75.0)
	FxBursts.emit(parent, FxBursts.SMOKE, to + Vector3.UP * 0.3, Vector3.UP, Color(0.22, 0.28, 0.16, 0.75), 2, 1.1, 1.6, 1.2)
	if int(data["impact_n"]) % 2 == 0:
		FxBursts.emit(parent, FxBursts.FLARE, to, Vector3.UP, Color(color.lightened(0.6), 1.0), 1, 1.0, 5.0, 1.2)
		FxBursts.emit(parent, FxBursts.DEBRIS, to, spray, Color(0.2, 0.22, 0.18), 3, 0.8, 1.2, 1.0, 50.0)
	# Le rayon rase le sol : braises et étincelles qui jaillissent quelque part le long du faisceau (cosmétique)
	# Point suivant le long du faisceau : pas du nombre d'or, réparti sans hasard global (déterminisme des parties)
	data["trail_k"] = fposmod(float(data.get("trail_k", 0.0)) + 0.618034, 1.0)
	var along := Vector3(from.x, 0.1, from.z).lerp(Vector3(to.x, 0.1, to.z), 0.15 + 0.8 * float(data["trail_k"]))
	FxBursts.emit(parent, FxBursts.EMBERS, along, Vector3.UP, color, 4, 1.0, 1.0, 1.0)


## Le laser frappe un héros en `at` : éclair, gerbe d'étincelles et braises sur lui (cosmétique).
static func hit_fx(beam: Node3D, at: Vector3) -> void:
	if not is_instance_valid(beam):
		return
	var data: Dictionary = beam.get_meta(&"beam")
	var color: Color = data["color"]
	var parent := beam.get_parent()
	FxBursts.emit(parent, FxBursts.FLARE, at, Vector3.UP, Color(color.lightened(0.6), 1.0), 1, 1.0, 4.0, 1.0)
	FxBursts.emit(parent, FxBursts.SPARKS, at, Vector3.UP, color.lightened(0.3), 20, 1.4, 1.4, 1.1, 120.0)
	FxBursts.emit(parent, FxBursts.EMBERS, at, Vector3.UP, color, 8, 1.2, 1.0, 1.2)


## Une couche du faisceau en volume (`laser_tube.gdshader`) : tube de `layer.radius × radius` m, teinte `tint`.
static func _tube(layer: Dictionary, radius: float, tint: Color, shader: Shader = TUBE_SHADER) -> MeshInstance3D:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in SEGMENTS:
		var v0 := float(i) / SEGMENTS
		var v1 := float(i + 1) / SEGMENTS
		for j in TUBE_SIDES:
			var u0 := float(j) / TUBE_SIDES
			var u1 := float(j + 1) / TUBE_SIDES
			for uv: Vector2 in [Vector2(u0, v0), Vector2(u1, v0), Vector2(u1, v1), Vector2(u0, v0), Vector2(u1, v1), Vector2(u0, v1)]:
				st.set_uv(uv)
				st.add_vertex(Vector3(uv.x, uv.y, 0.0))
	var node := MeshInstance3D.new()
	node.name = str(layer.get("id", "Couche"))
	node.mesh = st.commit()
	node.custom_aabb = CULL_BOX
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = shader
	var r := float(layer.get("radius", 0.5)) * radius
	mat.set_shader_parameter("radius", r)
	mat.set_shader_parameter("color", tint)
	for key: String in ["energy", "edge_power", "streaks", "helix", "helix_strands", "helix_pitch", "helix_warp",
			"helix_flicker", "wobble", "rings", "erosion", "wisp_stretch", "wisp_speed"]:
		if layer.has(key):
			mat.set_shader_parameter(key, float(layer[key]))
	node.material_override = mat
	node.set_meta(&"radius", r)
	return node


static func _ribbon(ribbon_name: String, width: float, halo: Color, sheath: Color, core: Color, energy: float,
		core_share: float) -> MeshInstance3D:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in SEGMENTS:
		var v0 := float(i) / SEGMENTS
		var v1 := float(i + 1) / SEGMENTS
		for uv: Vector2 in [Vector2(0, v0), Vector2(1, v0), Vector2(1, v1), Vector2(0, v0), Vector2(1, v1), Vector2(0, v1)]:
			st.set_uv(uv)
			st.add_vertex(Vector3(uv.x - 0.5, uv.y, 0.0))
	var node := MeshInstance3D.new()
	node.name = ribbon_name
	node.mesh = st.commit()
	node.custom_aabb = CULL_BOX
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = BEAM_SHADER
	mat.set_shader_parameter("width", width)
	mat.set_shader_parameter("halo_color", halo)
	mat.set_shader_parameter("sheath_color", sheath)
	mat.set_shader_parameter("core_color", core)
	mat.set_shader_parameter("energy", energy)
	mat.set_shader_parameter("core_share", core_share)
	node.material_override = mat
	node.set_meta(&"width", width)
	return node


static func _flare(flare_name: String, size: float, color: Color, core: Color, energy: float) -> MeshInstance3D:
	var quad := QuadMesh.new()
	quad.size = Vector2(size, size)
	var node := MeshInstance3D.new()
	node.name = flare_name
	node.mesh = quad
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	node.extra_cull_margin = size
	var mat := ShaderMaterial.new()
	mat.shader = FLARE_SHADER
	mat.set_shader_parameter("color", color)
	mat.set_shader_parameter("core_color", core)
	mat.set_shader_parameter("energy", energy)
	node.material_override = mat
	return node


## Cible verticale (face caméra) du laser : quad de `radius` m de demi-côté, `laser_reticle.gdshader`.
static func _sight_quad(radius: float, color: Color) -> MeshInstance3D:
	var quad := QuadMesh.new()
	quad.size = Vector2(radius * 2.0, radius * 2.0)
	var node := MeshInstance3D.new()
	node.name = "Cible"
	node.mesh = quad
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	node.extra_cull_margin = radius * 4.0
	var mat := ShaderMaterial.new()
	mat.shader = RETICLE_SHADER
	mat.set_shader_parameter("color", color)
	mat.set_shader_parameter("lock_color", color.lightened(0.4))
	mat.set_shader_parameter("locked", 0.0)
	node.material_override = mat
	return node


static func _light(light_name: String, color: Color, light_range: float) -> OmniLight3D:
	var light := OmniLight3D.new()
	light.name = light_name
	light.light_color = color
	light.omni_range = light_range
	light.light_energy = 0.0
	light.shadow_enabled = false
	return light


## Cible verticale qui suit le héros visé, à hauteur de son buste (`laser_reticle.gdshader`, face caméra), enfant de
## `parent`. Pas de cercle au sol (règle de Juan David du 2026-12-10). `cfg` : `jet > reticle`.
static func make_reticle(parent: Node, cfg: Dictionary, color: Color) -> MeshInstance3D:
	var node := _sight_quad(1.0, color)
	node.name = "CibleLaser"
	var mat := node.material_override as ShaderMaterial
	mat.set_shader_parameter("locked", 0.0)
	mat.set_shader_parameter("energy", float(cfg.get("energy", 2.4)))
	mat.set_shader_parameter("lock_color", Color(str(cfg.get("lock_color", "#E4FF9A"))))
	parent.add_child(node)
	return node


## Place la cible en `at` (point visé, hauteur comprise), de rayon `radius` m ; `locked` 0..1 (figée), `alpha` 0..1.
static func set_reticle(node: MeshInstance3D, at: Vector3, radius: float, locked: float, alpha: float) -> void:
	if not is_instance_valid(node):
		return
	node.global_position = at
	node.scale = Vector3.ONE * radius
	var mat := node.material_override as ShaderMaterial
	mat.set_shader_parameter("locked", locked)
	mat.set_shader_parameter("alpha", alpha)
