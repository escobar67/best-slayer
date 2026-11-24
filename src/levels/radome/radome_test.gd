extends "res://src/levels/fonderie/fonderie_test.gd"
## Scène de test de l'arène « Le Radôme 12 », version jour (phase 1 de l'équipe Arène : blocage en volumes gris).
## Toute la géométrie est construite depuis `assets/data/arena_radome.json` par `radome_layout.gd` : piste ronde de
## 60 m, muret, couverts bas, points d'apparition (héros 1 à 4, ennemis), et en périphérie le dôme, les annexes et le
## portail, sans collision. Même héros, même contrôleur et même caméra qu'en partie.
##
## Touches (en plus de celles de la Fonderie : B = un Tank, R = replacer le héros, F6-F8 = boss) :
## V = une vague de 12 Faucheurs depuis les points d'apparition les plus loin (circulation autour des blocs).

const RadomeLayout := preload("res://src/levels/radome/radome_layout.gd")
const FaucheurScene := preload("res://src/gameplay/enemies/enemy.tscn")
const GameData := preload("res://src/core/game_data.gd")

## Couleurs du blocage : piste plus sombre et mate que la périphérie (art bible : centre sombre, mat, dégagé).
const PAD_COLOR := Color(0.2, 0.21, 0.22)
const GROUND_COLOR := Color(0.27, 0.29, 0.25)
const CONCRETE_COLOR := Color(0.42, 0.42, 0.4)
const DOME_COLOR := Color(0.47, 0.46, 0.43)
const HERO_MARK := Color(0.35, 0.65, 0.95, 0.8)
const ENEMY_MARK := Color(0.85, 0.3, 0.25, 0.55)

var layout: Dictionary


func _ready() -> void:
	layout = RadomeLayout.build(_config())
	_build_geometry()
	_build_markers()
	super._ready()


func _unhandled_input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key != null and key.pressed and not key.echo and key.physical_keycode == KEY_V:
		spawn_wave(12)
		return
	super._unhandled_input(event)


func _config() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return GameData.get_domain("arena_radome")


## Fait apparaître `count` Faucheurs aux points d'apparition les plus éloignés du héros (test de circulation).
func spawn_wave(count: int) -> Array[Node3D]:
	var markers := enemy_spawns()
	markers.sort_custom(func(a: Marker3D, b: Marker3D) -> bool:
		return a.global_position.distance_to(player.global_position) > b.global_position.distance_to(player.global_position))
	var out: Array[Node3D] = []
	for i in mini(count, markers.size()):
		var e := FaucheurScene.instantiate() as Node3D
		e.position = markers[i].global_position + Vector3.UP * 0.1
		add_child(e)
		out.append(e)
	return out


# --- Construction ------------------------------------------------------------------------------------------------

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


func _build_markers() -> void:
	var markers := Node3D.new()
	markers.name = "Markers"
	add_child(markers)
	for group: String in ["HeroSpawns", "EnemySpawns"]:
		var holder := Node3D.new()
		holder.name = group
		markers.add_child(holder)
		var points: Array = layout["hero_spawns"] if group == "HeroSpawns" else layout["enemy_spawns"]
		for p: Vector2 in points:
			var m := Marker3D.new()
			m.position = Vector3(p.x, 0.0, p.y)
			holder.add_child(m)
			var disc := CylinderMesh.new()
			disc.top_radius = 0.6 if group == "HeroSpawns" else 0.45
			disc.bottom_radius = disc.top_radius
			disc.height = 0.02
			var mi := _mesh(m, disc, Vector3(0, 0.05, 0), HERO_MARK if group == "HeroSpawns" else ENEMY_MARK)
			(mi.material_override as StandardMaterial3D).transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
			(mi.material_override as StandardMaterial3D).shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED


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
