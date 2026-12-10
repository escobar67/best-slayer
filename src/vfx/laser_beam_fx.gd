extends RefCounted
## Faisceau laser 3D (Jet de la Mère-Crachat) : un rayon qui part de la bouche du canon et frappe le sol, gaine
## acide, cœur presque blanc, éclair à la bouche et gerbe à l'impact. Remplace la bande au sol qui glissait (retour de
## Juan David, 2026-12-10 : « un vrai laser par le canon »). Purement visuel : le coup est décidé par le boss.
##
## Exemple : `var beam := LaserBeamFx.make(get_parent(), cfg)` puis à chaque image
## `LaserBeamFx.aim(beam, bouche, impact, delta)` ; `beam.queue_free()` à la fin.

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")


## Faisceau prêt (`cfg` : radius m, color, core, energy) ; enfant de `parent`.
static func make(parent: Node, cfg: Dictionary) -> Node3D:
	var root := Node3D.new()
	root.name = "Laser"
	var radius := float(cfg.get("radius", 0.35))
	var color := Color(str(cfg.get("color", "#9BFF3C")))
	var core_color := Color(str(cfg.get("core", "#F2FFD8")))
	var energy := float(cfg.get("energy", 4.0))
	root.add_child(_tube("Gaine", radius, color, energy * 0.5, 0.55))
	root.add_child(_tube("Coeur", radius * 0.38, core_color, energy, 1.0))
	var flash := MeshInstance3D.new()
	flash.name = "Bouche"
	var ball := SphereMesh.new()
	ball.radius = radius * 1.6
	ball.height = radius * 3.2
	flash.mesh = ball
	flash.material_override = _glow(color, energy * 0.8, 0.7)
	root.add_child(flash)
	var hit := MeshInstance3D.new()
	hit.name = "Impact"
	var disc := SphereMesh.new()
	disc.radius = radius * 3.0
	disc.height = radius * 1.2
	hit.mesh = disc
	hit.material_override = _glow(color, energy, 0.8)
	root.add_child(hit)
	var light := OmniLight3D.new()
	light.name = "Lueur"
	light.light_color = color
	light.light_energy = float(cfg.get("light", 2.5))
	light.omni_range = float(cfg.get("light_range", 5.0))
	light.shadow_enabled = false
	root.add_child(light)
	root.set_meta(&"beam", {"color": color, "fx_t": 0.0})
	parent.add_child(root)
	return root


## Place le faisceau de `from` (bouche du canon) à `to` (impact au sol) ; gerbes d'impact au fil des images.
static func aim(beam: Node3D, from: Vector3, to: Vector3, delta: float) -> void:
	if not is_instance_valid(beam):
		return
	var axis := to - from
	var length := axis.length()
	if length < 0.01:
		return
	var mid := from + axis * 0.5
	var y := axis / length
	var x := y.cross(Vector3.UP)
	if x.length_squared() < 0.0001:
		x = Vector3.RIGHT
	x = x.normalized()
	var z := x.cross(y).normalized()
	# Léger frémissement de largeur : le faisceau « pousse », il ne reste pas figé
	var wobble := 1.0 + 0.08 * sin(Time.get_ticks_msec() * 0.045)
	for tube_name: String in ["Gaine", "Coeur"]:
		var tube := beam.get_node(tube_name) as MeshInstance3D
		tube.global_transform = Transform3D(Basis(x * wobble, y * length, z * wobble), mid)
	(beam.get_node("Bouche") as Node3D).global_position = from
	(beam.get_node("Impact") as Node3D).global_position = to
	(beam.get_node("Lueur") as Node3D).global_position = to + Vector3.UP * 0.6
	var data: Dictionary = beam.get_meta(&"beam")
	data["fx_t"] = float(data["fx_t"]) - delta
	if float(data["fx_t"]) > 0.0:
		return
	data["fx_t"] = 0.05
	var color: Color = data["color"]
	var back := -Vector3(axis.x, 0.0, axis.z).normalized()
	FxBursts.emit(beam.get_parent(), FxBursts.SPARKS, to + Vector3.UP * 0.1, (Vector3.UP + back * 0.6).normalized(), color, 5, 0.9)
	FxBursts.emit(beam.get_parent(), FxBursts.SMOKE, to + Vector3.UP * 0.2, Vector3.UP, Color(0.30, 0.36, 0.22, 0.7), 1, 0.6, 1.2, 0.8)


static func _tube(tube_name: String, radius: float, color: Color, energy: float, alpha: float) -> MeshInstance3D:
	var tube := MeshInstance3D.new()
	tube.name = tube_name
	var cyl := CylinderMesh.new()
	cyl.top_radius = radius
	cyl.bottom_radius = radius
	cyl.height = 1.0
	cyl.radial_segments = 16
	cyl.rings = 1
	tube.mesh = cyl
	tube.material_override = _glow(color, energy, alpha)
	tube.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return tube


static func _glow(color: Color, energy: float, alpha: float) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	# Couleur gardée (pas de saturation vers le blanc) ; `energy` > 1 pousse le halo de l'environnement (glow)
	var k := clampf(energy * 0.25, 0.2, 1.0)
	mat.albedo_color = Color(color.r * k, color.g * k, color.b * k, alpha)
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.no_depth_test = false
	return mat
