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

## Couleurs du blocage : piste plus sombre et mate que la périphérie (art bible : centre sombre, mat, dégagé).
const PAD_COLOR := Color(0.2, 0.21, 0.22)
const GROUND_COLOR := Color(0.27, 0.29, 0.25)
const CONCRETE_COLOR := Color(0.42, 0.42, 0.4)
const DOME_COLOR := Color(0.47, 0.46, 0.43)

## Disposition construite (voir RadomeLayout.build)
var layout: Dictionary


func _ready() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	layout = RadomeLayout.build(GameData.get_domain("arena_radome"))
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
	_mesh(geo, ground, Vector3(0, 0, 0), GROUND_COLOR, "Ground")
	var pad := CylinderMesh.new()
	pad.top_radius = r + 0.6
	pad.bottom_radius = r + 0.6
	pad.height = 0.04
	pad.radial_segments = 96
	_mesh(geo, pad, Vector3(0, 0.02, 0), PAD_COLOR, "Pad")
	var drain: Dictionary = layout["drain"]
	if not drain.is_empty():
		var ring := TorusMesh.new()
		ring.inner_radius = float(drain.get("inner", r - 1.6))
		ring.outer_radius = ring.inner_radius + float(drain.get("width", 0.9))
		ring.rings = 96
		_mesh(geo, ring, Vector3(0, 0.03, 0), PAD_COLOR.darkened(0.45), "Drain").scale = Vector3(1, 0.05, 1)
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
		var box := BoxMesh.new()
		box.size = size
		_mesh(body, box, Vector3.ZERO, CONCRETE_COLOR)
	_build_decor(geo, r)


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
		_mesh(body, box, Vector3(0, height * 0.5, 0), CONCRETE_COLOR)
		# Garde-corps au-dessus du muret : montre qu'on ne l'enjambe pas (la collision monte à `block_height`)
		var rail_h := float(w.get("rail_height", 0.0))
		if rail_h > 0.0:
			var rail := BoxMesh.new()
			rail.size = Vector3(length, 0.08, 0.08)
			_mesh(body, rail, Vector3(0, height + rail_h, 0), CONCRETE_COLOR.darkened(0.4))
			var post := BoxMesh.new()
			post.size = Vector3(0.08, rail_h, 0.08)
			_mesh(body, post, Vector3(0, height + rail_h * 0.5, 0), CONCRETE_COLOR.darkened(0.4))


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
