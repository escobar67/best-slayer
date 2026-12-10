extends Node3D
## Décor et collisions de l'arène « Le Radôme 12 » (planche design/art/PNG/arene_radome_12_jour.png), construits
## depuis `assets/data/arena_radome.json` par `radome_layout.gd` : piste ronde, muret, couverts bas, et en périphérie
## le dôme, le porche, les annexes et le portail (sans collision). Blocage en volumes gris (phase 1) en attendant les
## modules de la planche.
##
## Dans la scène de partie (`radome_arena.tscn`, héritée de `arena.tscn`), ce nœud remplace le relief de la Cour : il
## masque le sol et les murs carrés hérités (leurs collisions restent hors du muret rond) ; la scène de test
## (`radome_test.gd`) le crée aussi.

const RadomeLayout := preload("res://src/levels/radome/radome_layout.gd")
const GameData := preload("res://src/core/game_data.gd")
const RadomeDecor := preload("res://src/levels/radome/radome_decor.gd")
const FloorWetMask := preload("res://src/levels/arena/floor_wet_mask.gd")
const ASPHALT_SHADER := preload("res://assets/shaders/radome/radome_asphalt.gdshader")
const CONCRETE_SHADER := preload("res://assets/shaders/radome/radome_concrete.gdshader")
const GRATE_SHADER := preload("res://assets/shaders/fonderie_grate.gdshader")
## Îlots de props à mi-distance (audit AAA 2026-12-09, constat 6), même constructeur que La Fonderie
const ArenaIslands := preload("res://src/levels/fonderie/fonderie_islands.gd")
const FonderieTerrain := preload("res://src/levels/fonderie/fonderie_terrain.gd")

## Couleurs du blocage : piste plus sombre et mate que la périphérie (art bible : centre sombre, mat, dégagé).
const PAD_COLOR := Color(0.2, 0.21, 0.22)
const GROUND_COLOR := Color(0.27, 0.29, 0.25)
const CONCRETE_COLOR := Color(0.42, 0.42, 0.4)
const DOME_COLOR := Color(0.47, 0.46, 0.43)

## Disposition construite (voir RadomeLayout.build)
var layout: Dictionary
## Décor détaillé de la planche (phase 3, 2026-11-26) : arena_radome.json > decor_detail ; vide ou `enabled: false`
## = volumes gris du blocage. Ne change aucune collision.
var detail: Dictionary
var _concrete_mat: Material
var _rail_mat: Material
## Îlots bas à 11-15 m du centre, avec collision (`arena_radome.json > islands`)
var islands: Array[StaticBody3D] = []


func _ready() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var data: Dictionary = GameData.get_domain("arena_radome")
	layout = RadomeLayout.build(data)
	detail = data.get("decor_detail", {})
	if not bool(detail.get("enabled", false)):
		detail = {}
	_hide_inherited_bounds()
	_build_geometry()


## Scène de partie : le sol et les murs carrés de `arena.tscn` ne se voient plus (le muret rond les remplace).
func _hide_inherited_bounds() -> void:
	var root := get_parent()
	for n: String in ["Floor/Mesh", "WallN/Mesh", "WallS/Mesh", "WallE/Mesh", "WallW/Mesh"]:
		var mesh := root.get_node_or_null(n) as Node3D
		if mesh != null:
			mesh.visible = false


func _build_geometry() -> void:
	var geo := Node3D.new()
	geo.name = "Geometry"
	add_child(geo)
	var r := float(layout["play_radius"])
	# Sol : grande dalle de collision (la piste et la périphérie) ; la piste est un disque plus sombre posé dessus
	var floor_body := StaticBody3D.new()
	floor_body.name = "Floor"
	geo.add_child(floor_body)
	var floor_shape := BoxShape3D.new()
	floor_shape.size = Vector3(200, 1, 200)
	_shape(floor_body, floor_shape, Vector3(0, -0.5, 0))
	var ground := PlaneMesh.new()
	ground.size = Vector2(200, 200)
	var ground_mi := _mesh(geo, ground, Vector3(0, 0, 0), GROUND_COLOR, "Ground")
	ground_mi.visible = detail.is_empty()   # le décor détaillé pose sa toundra
	var pad := CylinderMesh.new()
	pad.top_radius = r + 0.6
	pad.bottom_radius = r + 0.6
	pad.height = 0.04
	pad.radial_segments = 96
	var pad_mi := _mesh(geo, pad, Vector3(0, 0.02, 0), PAD_COLOR, "Pad")
	if not detail.is_empty():
		var asphalt := ShaderMaterial.new()
		asphalt.shader = ASPHALT_SHADER
		asphalt.set_shader_parameter("line_r", r - 1.9)
		asphalt.set_shader_parameter("inner_r", r - 4.0)
		var wet: Dictionary = detail.get("puddles", {})
		asphalt.set_shader_parameter("puddles", float(wet.get("amount", 0.5)))
		asphalt.set_shader_parameter("puddle_level", float(wet.get("level", 0.68)))
		asphalt.set_shader_parameter("puddle_rough", float(wet.get("rough", 0.03)))
		# Flaques en périphérie seulement : pas de reflet du boss au centre (audit du 2026-12-04, point 15)
		FloorWetMask.apply(asphalt, wet)
		var asphalt_cfg: Dictionary = detail.get("asphalt", {})
		asphalt.set_shader_parameter("detail_bias", float(asphalt_cfg.get("detail_bias", 0.0)))
		asphalt.set_shader_parameter("speckle", float(asphalt_cfg.get("speckle", 1.0)))
		var pavers: Dictionary = detail.get("pavers", {})
		asphalt.set_shader_parameter("paver_r", float(pavers.get("inner", r)))
		asphalt.set_shader_parameter("paver_w", float(pavers.get("width", 0.0)))
		pad_mi.material_override = RadomeDecor.textured(asphalt, "asphalt", 5.0, float(asphalt_cfg.get("normal_depth", 0.8)))
	var drain: Dictionary = layout["drain"]
	if not drain.is_empty():
		var ring := TorusMesh.new()
		ring.inner_radius = float(drain.get("inner", r - 1.6))
		ring.outer_radius = ring.inner_radius + float(drain.get("width", 0.9))
		ring.rings = 96
		var drain_mi := _mesh(geo, ring, Vector3(0, 0.03, 0), PAD_COLOR.darkened(0.45), "Drain")
		drain_mi.scale = Vector3(1, 0.05, 1)
		if not detail.is_empty():
			var grate := ShaderMaterial.new()
			grate.shader = GRATE_SHADER
			grate.set_shader_parameter("bars", 600.0)
			drain_mi.material_override = grate
	if not detail.is_empty():
		var cm := ShaderMaterial.new()
		cm.shader = CONCRETE_SHADER
		_concrete_mat = RadomeDecor.textured(cm, "concrete", 3.0)
		var rail := StandardMaterial3D.new()
		rail.albedo_color = Color(0.55, 0.44, 0.17)   # jaune de sécurité passé (planche), pas un aplat vif
		rail.roughness = 0.6
		rail.metallic = 0.25
		var rust_n := "res://assets/textures/radome/rust_normal.png"
		if ResourceLoader.exists(rust_n):   # écaillures et coups sur le tube
			rail.normal_enabled = true
			rail.normal_texture = load(rust_n)
			rail.roughness_texture = load("res://assets/textures/radome/rust_rough.png")
			rail.uv1_triplanar = true
			rail.uv1_world_triplanar = true
			rail.uv1_scale = Vector3.ONE / 0.8
		_rail_mat = rail
	_build_wall(geo, r)
	var barriers := Node3D.new()
	barriers.name = "Barriers"
	geo.add_child(barriers)
	for b: Dictionary in layout["barriers"]:
		var size: Vector3 = b["size"]
		var body := StaticBody3D.new()
		body.add_to_group("radome_barrier")
		barriers.add_child(body)
		body.position = Vector3((b["pos"] as Vector2).x, size.y * 0.5, (b["pos"] as Vector2).y)
		body.rotation.y = float(b["rot"])
		var shape := BoxShape3D.new()
		shape.size = size
		_shape(body, shape, Vector3.ZERO)
		if detail.is_empty():
			var box := BoxMesh.new()
			box.size = size
			_mesh(body, box, Vector3.ZERO, CONCRETE_COLOR)
		else:
			var jersey := _mesh(body, jersey_mesh(size), Vector3(0, -size.y * 0.5, 0), CONCRETE_COLOR)
			jersey.material_override = _concrete_mat
	if detail.is_empty():
		_build_decor(geo, r)
	else:
		var decor: Node3D = RadomeDecor.new()
		decor.call("setup", layout, detail)
		geo.add_child(decor)
	_build_islands(geo)


## Îlots de props bas à mi-distance (audit AAA 2026-12-09, constat 6) : fûts, caisses, parabole tombée, poutrelles
## d'antenne ; collision (couche 1) comme les blocs, matières du Radôme (béton, acier rouillé). Toujours construits :
## la jouabilité ne dépend pas du décor détaillé.
func _build_islands(geo: Node3D) -> void:
	var data: Dictionary = GameData.get_domain("arena_radome")
	var cfg: Dictionary = data.get("islands", {})
	if cfg.is_empty():
		return
	var root := Node3D.new()
	root.name = "Islands"
	geo.add_child(root)
	var concrete: Material = _concrete_mat
	if concrete == null:
		var c := StandardMaterial3D.new()
		c.albedo_color = CONCRETE_COLOR
		concrete = c
	var steel := StandardMaterial3D.new()
	steel.albedo_color = Color(str(cfg.get("steel_color", "#3A3C40")))
	steel.roughness = 0.6
	steel.metallic = 0.4
	var mats := {"rust": RadomeDecor.rusted_steel(), "steel": steel, "stone": concrete}
	islands = ArenaIslands.build(root, ArenaIslands.islands_from(data), mats, cfg)
	for body in islands:
		FonderieTerrain.merge_by_material(body.get_node("Props") as Node3D)
		FonderieTerrain.merge_by_material(body, false)


## Muret de la piste : `segments` pans ; collision haute (`block_height`) pour qu'on ne l'enjambe pas, muret visible bas.
func _build_wall(geo: Node3D, r: float) -> void:
	var w: Dictionary = layout["wall"]
	var segments := int(w.get("segments", 48))
	var thick := float(w.get("thickness", 0.8))
	var height := float(w.get("height", 1.1))
	var block := float(w.get("block_height", 6.0))
	var wall := Node3D.new()
	wall.name = "Wall"
	geo.add_child(wall)
	var mid := r + thick * 0.5
	var length := 2.0 * mid * tan(PI / segments) + 0.05
	for i in segments:
		var a := 360.0 * i / segments
		var d := RadomeLayout.dir(a)
		var body := StaticBody3D.new()
		wall.add_child(body)
		body.position = Vector3(d.x * mid, 0, d.y * mid)
		body.rotation.y = -deg_to_rad(a) + PI * 0.5
		var shape := BoxShape3D.new()
		shape.size = Vector3(length, block, thick)
		_shape(body, shape, Vector3(0, block * 0.5, 0))
		var box := BoxMesh.new()
		box.size = Vector3(length, height, thick)
		var wall_mi := _mesh(body, box, Vector3(0, height * 0.5, 0), CONCRETE_COLOR)
		if _concrete_mat != null:
			wall_mi.material_override = _concrete_mat
		# Garde-corps au-dessus du muret : montre qu'on ne l'enjambe pas (la collision monte à `block_height`)
		var rail_h := float(w.get("rail_height", 0.0))
		if rail_h > 0.0:
			var rail := CylinderMesh.new()   # main courante ronde (tube de 5 cm)
			rail.top_radius = 0.025
			rail.bottom_radius = 0.025
			rail.height = length
			rail.radial_segments = 8
			rail.rings = 1
			var rail_mi := _mesh(body, rail, Vector3(0, height + rail_h, 0), CONCRETE_COLOR.darkened(0.4))
			rail_mi.rotation.z = PI * 0.5
			var post := BoxMesh.new()
			post.size = Vector3(0.05, rail_h, 0.05)
			var post_mi := _mesh(body, post, Vector3(0, height + rail_h * 0.5, 0), CONCRETE_COLOR.darkened(0.4))
			if _rail_mat != null:
				rail_mi.material_override = _rail_mat
				post_mi.material_override = _rail_mat


## Périphérie sans collision : dôme géodésique (sphère facettée), annexes, portail du sud.
func _build_decor(geo: Node3D, r: float) -> void:
	var decor := Node3D.new()
	decor.name = "Decor"
	geo.add_child(decor)
	var dome: Dictionary = layout["dome"]
	if not dome.is_empty():
		var sphere := SphereMesh.new()
		sphere.radius = float(dome.get("radius", 23.0))
		sphere.height = sphere.radius * 2.0
		sphere.radial_segments = 20
		sphere.rings = 10
		var mi := _mesh(decor, sphere, Vector3(0, float(dome.get("center_y", 8.0)), float(dome.get("center_z", -55.0))),
			DOME_COLOR, "Dome")
		(mi.material_override as StandardMaterial3D).shading_mode = BaseMaterial3D.SHADING_MODE_PER_VERTEX
		var base := CylinderMesh.new()
		base.top_radius = sphere.radius * 0.93
		base.bottom_radius = sphere.radius * 0.95
		base.height = 4.0
		base.radial_segments = 20
		_mesh(decor, base, Vector3(0, 2.0, float(dome.get("center_z", -55.0))), CONCRETE_COLOR.darkened(0.2), "DomeBase")
	var porch: Dictionary = layout["porch"]
	if not porch.is_empty():
		var ps: Array = porch.get("size", [10.0, 6.0, 4.0])
		var box := BoxMesh.new()
		box.size = Vector3(float(ps[0]), float(ps[1]), float(ps[2]))
		_mesh(decor, box, Vector3(0, box.size.y * 0.5, float(porch.get("center_z", -33.0))), CONCRETE_COLOR.darkened(0.3),
			"Porch")
	for a: Dictionary in layout["annexes"]:
		var s: Array = a.get("size", [12.0, 6.0, 10.0])
		var d := RadomeLayout.dir(float(a.get("angle", 0.0))) * float(a.get("distance", r + 10.0))
		var box := BoxMesh.new()
		box.size = Vector3(float(s[0]), float(s[1]), float(s[2]))
		var mi := _mesh(decor, box, Vector3(d.x, box.size.y * 0.5, d.y), CONCRETE_COLOR.darkened(0.15), "Annex")
		mi.rotation.y = -deg_to_rad(float(a.get("angle", 0.0))) + PI * 0.5
	var gate: Dictionary = layout["gate"]
	if not gate.is_empty():
		var d := RadomeLayout.dir(float(gate.get("angle", 90.0)))
		var width := float(gate.get("width", 8.0))
		var height := float(gate.get("height", 5.0))
		var tangent := Vector2(-d.y, d.x)
		for side: float in [-1.0, 1.0]:
			var p := d * (r + 2.5) + tangent * side * (width * 0.5 + 0.6)
			var post := BoxMesh.new()
			post.size = Vector3(1.2, height, 1.2)
			_mesh(decor, post, Vector3(p.x, height * 0.5, p.y), CONCRETE_COLOR.darkened(0.25), "GatePost")


## Bloc « jersey » de la planche (« Couvert bas ») : profil trapézoïdal à pied élargi, posé au sol, même emprise
## que la collision en boîte (`size`). Exemple : `jersey_mesh(Vector3(2.6, 0.75, 1.0))`.
static func jersey_mesh(size: Vector3) -> ArrayMesh:
	var hx := size.x * 0.5
	var d := size.z * 0.5
	var h := size.y
	# Profil (z, y) de bas en haut : pied plein, pente, fût étroit
	var prof := [Vector2(-d, 0.0), Vector2(-d, 0.12 * h), Vector2(-d * 0.62, 0.32 * h), Vector2(-d * 0.3, h),
		Vector2(d * 0.3, h), Vector2(d * 0.62, 0.32 * h), Vector2(d, 0.12 * h), Vector2(d, 0.0)]
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	st.set_smooth_group(-1)   # arêtes vives : normales plates par face
	# Ordre horaire vu de l'extérieur (face avant Godot) : l'ancien ordre tournait les faces vers l'intérieur et le
	# bloc paraissait noir (2026-11-27).
	for i in prof.size() - 1:
		var a: Vector2 = prof[i]
		var b: Vector2 = prof[i + 1]
		var p := [Vector3(-hx, a.y, a.x), Vector3(hx, a.y, a.x), Vector3(hx, b.y, b.x), Vector3(-hx, b.y, b.x)]
		st.add_vertex(p[0])
		st.add_vertex(p[1])
		st.add_vertex(p[2])
		st.add_vertex(p[0])
		st.add_vertex(p[2])
		st.add_vertex(p[3])
	for side: float in [-1.0, 1.0]:
		for i in range(1, prof.size() - 1):
			var a: Vector2 = prof[0]
			var b: Vector2 = prof[i]
			var c: Vector2 = prof[i + 1]
			var pa := Vector3(side * hx, a.y, a.x)
			var pb := Vector3(side * hx, b.y, b.x)
			var pc := Vector3(side * hx, c.y, c.x)
			if side > 0.0:
				st.add_vertex(pa)
				st.add_vertex(pb)
				st.add_vertex(pc)
			else:
				st.add_vertex(pa)
				st.add_vertex(pc)
				st.add_vertex(pb)
	st.generate_normals()
	return st.commit()


func _shape(body: CollisionObject3D, shape: Shape3D, offset: Vector3) -> void:
	var cs := CollisionShape3D.new()
	cs.shape = shape
	cs.position = offset
	body.add_child(cs)


func _mesh(parent: Node3D, mesh: Mesh, pos: Vector3, color: Color, node_name := "") -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	if not node_name.is_empty():
		mi.name = node_name
	mi.mesh = mesh
	mi.position = pos
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.roughness = 0.95
	mi.material_override = mat
	parent.add_child(mi)
	return mi
