extends "res://src/levels/fonderie/fonderie_test.gd"
## Scène de test de l'arène « Le Radôme 12 », version jour (phase 1 de l'équipe Arène : blocage en volumes gris).
## Toute la géométrie est construite depuis `assets/data/arena_radome.json` par `radome_layout.gd` : piste ronde de
## 60 m, muret, couverts bas, points d'apparition (héros 1 à 4, ennemis), et en périphérie le dôme, les annexes et le
## portail, sans collision. Même héros, même contrôleur et même caméra qu'en partie.
##
## Touches (en plus de celles de la Fonderie : B = un Tank, R = replacer le héros, F6-F8 = boss) :
## V = une vague de 12 Faucheurs depuis les points d'apparition les plus loin (circulation autour des blocs).

const RadomeTerrain := preload("res://src/levels/radome/radome_terrain.gd")
const FaucheurScene := preload("res://src/gameplay/enemies/enemy.tscn")
const GameData := preload("res://src/core/game_data.gd")

const HERO_MARK := Color(0.35, 0.65, 0.95, 0.8)
const ENEMY_MARK := Color(0.85, 0.3, 0.25, 0.55)

var layout: Dictionary


func _ready() -> void:
	var terrain := RadomeTerrain.new()
	terrain.name = "Terrain"
	add_child(terrain)
	layout = terrain.layout
	_build_markers()
	super._ready()


func _unhandled_input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key != null and key.pressed and not key.echo and key.physical_keycode == KEY_V:
		spawn_wave(12)
		return
	super._unhandled_input(event)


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
