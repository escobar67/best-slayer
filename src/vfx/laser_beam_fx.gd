extends RefCounted
## Laser du Crapaud (Mère-Crachat, attaque `jet`), refait au niveau AAA le 2026-12-10 (retour de Juan David : « pas un
## vrai rayon, pas pro », « il ne sort pas toujours de la bouche »). Trois temps :
##  - visée : un trait fin relie la bouche du canon à la cible, la gueule se charge (éclat qui grossit, lueur) ;
##  - tir : un gros faisceau (ruban face caméra, `laser_beam.gdshader` : cœur blanc, gaine acide, halo, ondes) part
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
	root.add_child(_ribbon("Faisceau", float(cfg.get("radius", 0.6)) * 2.0 * float(cfg.get("halo_scale", 3.0)),
			halo, color, core, energy, float(cfg.get("core_share", 0.16))))
	root.add_child(_ribbon("Visee", float(cfg.get("sight_width", 0.22)), halo, color, core, energy * 0.6, 0.3))
	root.add_child(_flare("Bouche", float(cfg.get("muzzle_flare", 2.4)), color, core, energy))
	root.add_child(_flare("Impact", float(cfg.get("impact_flare", 4.5)), color, core, energy))
	var ground := _ground_glow(float(cfg.get("impact_radius_fx", 2.6)), color)
	root.add_child(ground)
	root.add_child(_light("Lueur", color, float(cfg.get("light_range", 7.0))))
	root.add_child(_light("LueurBouche", color, float(cfg.get("light_range", 7.0)) * 0.7))
	root.set_meta(&"beam", {"cfg": cfg, "color": color, "from": Vector3.ZERO, "to": Vector3.ZERO, "fire": 0.0,
			"charge": 0.0, "fx_t": 0.0, "fired_t": -1.0})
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
	for ribbon_name: String in ["Faisceau", "Visee"]:
		var mat := (beam.get_node(ribbon_name) as MeshInstance3D).material_override as ShaderMaterial
		mat.set_shader_parameter("p0", from)
		mat.set_shader_parameter("p1", to)
	(beam.get_node("Bouche") as Node3D).global_position = from
	(beam.get_node("LueurBouche") as Node3D).global_position = from
	(beam.get_node("Impact") as Node3D).global_position = to + Vector3.UP * 0.6
	(beam.get_node("Sol") as Node3D).global_position = Vector3(to.x, 0.04, to.z)
	(beam.get_node("Lueur") as Node3D).global_position = to + Vector3.UP * 1.0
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
	data["charge"] = 0.0
	var to: Vector3 = data["to"]
	var color: Color = data["color"]
	var parent := beam.get_parent()
	FxBursts.emit(parent, FxBursts.FLARE, to + Vector3.UP * 0.5, Vector3.UP, Color(color.lightened(0.5), 1.0), 2, 1.0, 6.0, 1.6)
	FxBursts.emit(parent, FxBursts.SPARKS, to + Vector3.UP * 0.2, Vector3.UP, color.lightened(0.3), 28, 1.5, 1.4, 1.3, 75.0)
	FxBursts.emit(parent, FxBursts.DEBRIS, to + Vector3.UP * 0.2, Vector3.UP, Color(0.2, 0.22, 0.18), 6, 0.8, 1.2, 1.0, 60.0)
	FxBursts.emit(parent, FxBursts.SMOKE, to + Vector3.UP * 0.4, Vector3.UP, Color(0.24, 0.3, 0.18, 0.8), 8, 1.4, 1.6, 1.5)
	FxBursts.emit(parent, FxBursts.EMBERS, to + Vector3.UP * 0.3, Vector3.UP, color, 18, 1.6, 1.0, 1.4)
	_scorch(parent, to, data)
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
	var main := beam.get_node("Faisceau") as MeshInstance3D
	main.visible = k > 0.001
	var mat := main.material_override as ShaderMaterial
	mat.set_shader_parameter("intensity", k * open)
	# En s'éteignant, le faisceau s'amincit (il ne fait pas que pâlir)
	mat.set_shader_parameter("width", float(main.get_meta(&"width")) * open * lerpf(0.35, 1.0, k))
	var sight := beam.get_node("Visee") as MeshInstance3D
	sight.visible = charge > 0.001 and k <= 0.001
	(sight.material_override as ShaderMaterial).set_shader_parameter("intensity",
			0.35 + 0.65 * charge * (0.75 + 0.25 * sin(Time.get_ticks_msec() * 0.03)))
	var muzzle := beam.get_node("Bouche") as MeshInstance3D
	var m_k := maxf(charge * charge, k * open)
	muzzle.visible = m_k > 0.001
	muzzle.scale = Vector3.ONE * lerpf(0.25, 1.0, m_k) * (1.0 + 0.6 * k)
	(muzzle.material_override as ShaderMaterial).set_shader_parameter("intensity", m_k)
	var impact := beam.get_node("Impact") as MeshInstance3D
	impact.visible = k > 0.001
	impact.scale = Vector3.ONE * open * lerpf(0.5, 1.0, k)
	(impact.material_override as ShaderMaterial).set_shader_parameter("intensity", k * open)
	var ground := beam.get_node("Sol") as MeshInstance3D
	ground.visible = k > 0.001
	(ground.material_override as ShaderMaterial).set_shader_parameter("alpha", k)
	(ground.material_override as ShaderMaterial).set_shader_parameter("fire", clampf(open - 1.0, 0.0, 1.0))
	(beam.get_node("Lueur") as OmniLight3D).light_energy = float(cfg.get("light", 6.0)) * k * open
	(beam.get_node("LueurBouche") as OmniLight3D).light_energy = float(cfg.get("light", 6.0)) * maxf(k, charge * 0.6)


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
	FxBursts.emit(parent, FxBursts.SPARKS, to + Vector3.UP * 0.1, (Vector3.UP + back * 0.7).normalized(), color.lightened(0.2), 7, 1.2)
	FxBursts.emit(parent, FxBursts.SMOKE, to + Vector3.UP * 0.3, Vector3.UP, Color(0.26, 0.32, 0.2, 0.6), 1, 0.8, 1.3, 0.9)


## Brûlure acide qui reste au sol quelques secondes après l'impact (s'efface seule).
static func _scorch(parent: Node, at: Vector3, data: Dictionary) -> void:
	var cfg: Dictionary = data["cfg"]
	var node := _ground_glow(float(cfg.get("scorch_radius", 2.0)), data["color"])
	node.name = "Brulure"
	parent.add_child(node)
	node.global_position = Vector3(at.x, 0.03, at.z)
	var mat := node.material_override as ShaderMaterial
	mat.set_shader_parameter("locked", 1.0)
	mat.set_shader_parameter("energy", 1.2)
	var tw := node.create_tween()
	tw.tween_method(func(a: float) -> void: mat.set_shader_parameter("alpha", a), 0.9, 0.0,
			float(cfg.get("scorch_time", 2.5)))
	tw.tween_callback(node.queue_free)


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


## Lueur ronde posée au sol (cible figée + éclat) sous l'impact.
static func _ground_glow(radius: float, color: Color) -> MeshInstance3D:
	var plane := PlaneMesh.new()
	plane.size = Vector2(radius * 2.0, radius * 2.0)
	var node := MeshInstance3D.new()
	node.name = "Sol"
	node.mesh = plane
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = RETICLE_SHADER
	mat.set_shader_parameter("color", color)
	mat.set_shader_parameter("lock_color", color.lightened(0.4))
	mat.set_shader_parameter("locked", 1.0)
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


## Cible au sol qui suit le héros visé (`laser_reticle.gdshader`), enfant de `parent`. `cfg` : `jet > reticle`.
static func make_reticle(parent: Node, cfg: Dictionary, color: Color) -> MeshInstance3D:
	var node := _ground_glow(1.0, color)
	node.name = "CibleLaser"
	var mat := node.material_override as ShaderMaterial
	mat.set_shader_parameter("locked", 0.0)
	mat.set_shader_parameter("energy", float(cfg.get("energy", 2.4)))
	mat.set_shader_parameter("lock_color", Color(str(cfg.get("lock_color", "#E4FF9A"))))
	parent.add_child(node)
	return node


## Place la cible en `at` (au sol), de rayon `radius` m ; `locked` 0..1 (figée), `alpha` 0..1.
static func set_reticle(node: MeshInstance3D, at: Vector3, radius: float, locked: float, alpha: float) -> void:
	if not is_instance_valid(node):
		return
	node.global_position = Vector3(at.x, 0.05, at.z)
	node.scale = Vector3(radius, 1.0, radius)
	var mat := node.material_override as ShaderMaterial
	mat.set_shader_parameter("locked", locked)
	mat.set_shader_parameter("alpha", alpha)
