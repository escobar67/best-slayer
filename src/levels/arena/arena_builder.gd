extends RefCounted
## Construit dans la scène d'arène le plan tiré par le serveur (GDD Arène procédurale) : collisions des obstacles
## et du contour, puis décor de l'univers. L'autorité du plan reste au MatchServer ; ici, on l'instancie.
## Exemple : `ArenaBuilder.build(arena, server.arena_layout, GameData.get_domain("arena_gen"))`.

const ArenaLayout := preload("res://src/gameplay/arena/arena_layout.gd")
const ArenaTheme := preload("res://src/levels/arena/arena_theme.gd")
const StaticBatch := preload("res://src/core/static_batch.gd")

const THEMES := {
	"fonderie": preload("res://src/levels/arena/themes/fonderie.gd"),
	"astres_morts": preload("res://src/levels/arena/themes/astres_morts.gd"),
	"terminus": preload("res://src/levels/arena/themes/terminus.gd"),
}
const DEFAULT_THEME := "fonderie"
## Obstacles fixes de l'arène d'origine, retirés quand un plan est généré.
const LEGACY_OBSTACLES := ["Block1", "Block2", "Block3", "Pillar", "Step"]
const ROOT_NAME := "ArenaBuilt"


static func theme_for(layout: ArenaLayout) -> ArenaTheme:
	var script: GDScript = THEMES.get(layout.biome, THEMES[DEFAULT_THEME])
	var theme := script.new() as ArenaTheme
	theme.setup(layout)
	return theme


## Renvoie la racine construite (collisions sous « Collisions », décor sous « Decor »).
static func build(arena: Node, layout: ArenaLayout, cfg: Dictionary, theme: ArenaTheme = null) -> Node3D:
	for name: String in LEGACY_OBSTACLES:
		var old := arena.get_node_or_null(name) as CollisionObject3D
		if old != null:
			old.collision_layer = 0
			old.collision_mask = 0
			old.visible = false
			old.queue_free()
	if theme == null:
		theme = theme_for(layout)
	var root := Node3D.new()
	root.name = ROOT_NAME
	var collisions := Node3D.new()
	collisions.name = "Collisions"
	root.add_child(collisions)
	var decor := Node3D.new()
	decor.name = "Decor"
	root.add_child(decor)
	var obstacles := Node3D.new()
	obstacles.name = "Obstacles"
	decor.add_child(obstacles)
	var blocks := Node3D.new()
	blocks.name = "Massifs"
	decor.add_child(blocks)
	for o in layout.obstacles:
		var center := layout.obstacle_center(o)
		var size := layout.obstacle_size(o)
		var shape: Shape3D
		if bool(o["round"]):
			var c := CylinderShape3D.new()
			c.radius = minf(size.x, size.z) * 0.5
			c.height = size.y
			shape = c
		else:
			var b := BoxShape3D.new()
			b.size = size
			shape = b
		_body(collisions, "Obstacle_%s" % o["kind"], shape, center + Vector3.UP * size.y * 0.5)
		theme.build_obstacle(obstacles, o, center, size)
	var wall_height := float(cfg.get("wall_height", 4.0))
	for r: Rect2i in layout.wall_rects():
		var size := Vector3(r.size.x * layout.cell_size, wall_height, r.size.y * layout.cell_size)
		var center := Vector3((r.position.x + r.size.x * 0.5) * layout.cell_size - layout.half(), 0.0,
			(r.position.y + r.size.y * 0.5) * layout.cell_size - layout.half())
		var b := BoxShape3D.new()
		b.size = size
		_body(collisions, "Massif", b, center + Vector3.UP * wall_height * 0.5)
		theme.build_wall_block(blocks, center, size)
	for wedge in layout.wall_wedges():
		var triangle := layout.wedge_triangle(wedge)
		var hull := ConvexPolygonShape3D.new()
		var points := PackedVector3Array()
		for p: Vector2 in triangle:
			points.append(Vector3(p.x, 0.0, p.y))
			points.append(Vector3(p.x, wall_height, p.y))
		hull.points = points
		_body(collisions, "Biseau", hull, Vector3.ZERO)
		theme.build_wall_wedge(blocks, triangle, wall_height)
	theme.build_perimeter(decor)
	StaticBatch.merge(decor)
	arena.add_child.call_deferred(root)
	return root


static func _body(parent: Node3D, name: String, shape: Shape3D, at: Vector3) -> void:
	var body := StaticBody3D.new()
	body.name = name
	var collider := CollisionShape3D.new()
	collider.shape = shape
	body.add_child(collider)
	parent.add_child(body)
	body.position = at
