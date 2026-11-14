extends Node3D
## Relief de l'arène (GDD Arène procédurale ; chantier « vraie arène » du 2026-11-14) : sol de dalles avec bassins
## peu profonds, estrades à degrés, socles drapés, fûts de colonnes brisées et terrasses latérales.
## La disposition vient de `ArenaLayout` (graine de la partie, flux dérivé « arena ») : même graine ⇒ même arène.
## Collisions : sol en maillage de collision (bassins compris), estrades et terrasses en troncs de pyramide dont la
## pente (≤ 30°) se gravit à pied par le héros et les ennemis (CharacterBody3D, pente max 45°) ; socles et fûts sont
## des obstacles bas (sautables, contournés par les ennemis). Les marches visibles suivent la rampe de collision.
## Le visuel est regroupé par StaticBatch (quelques appels de dessin pour tout le relief, ADR-0012).
##
## Le nœud doit suivre WaveManager dans la scène : la graine maître est fixée par `MatchServer.start()` avant.

const GameData := preload("res://src/core/game_data.gd")
const RngScript := preload("res://src/core/rng.gd")
const ArenaLayout := preload("res://src/levels/arena/arena_layout.gd")
const ArenaMesh := preload("res://src/levels/arena/arena_mesh.gd")
const ArenaMaterials := preload("res://src/levels/arena/arena_materials.gd")
const StaticBatch := preload("res://src/core/static_batch.gd")

## Graine du relief forcée (tests, captures) ; 0 = graine de la partie en cours.
@export var seed_override := 0

## Disposition construite (voir ArenaLayout.generate)
var layout: Dictionary = {}
var cfg: Dictionary = {}
var materials: ArenaMaterials

var _visual: Node3D


func _ready() -> void:
	cfg = GameData.get_domain("arena_layout")
	if materials == null:
		materials = ArenaMaterials.new()
	var master := seed_override
	if master == 0:
		master = RngScript.master_seed() if RngScript.get_state() == RngScript.State.SEEDED else 0
	build(ArenaLayout.arena_seed(master) if seed_override == 0 else seed_override)


## Construit (ou reconstruit) le relief pour une graine de relief donnée.
func build(arena_seed_value: int) -> void:
	for c in get_children():
		remove_child(c)
		c.free()
	layout = ArenaLayout.generate(arena_seed_value, cfg)
	_visual = Node3D.new()
	_visual.name = "Visuel"
	add_child(_visual)
	var blocks := {}
	for kind in ["sol", "estrades", "obstacles", "terrasses"]:
		var b := Node3D.new()
		b.name = kind.capitalize()
		_visual.add_child(b)
		blocks[kind] = b
	_build_floor(blocks["sol"])
	var counts := {}
	for f: Dictionary in layout["features"]:
		var kind := str(f["kind"])
		counts[kind] = int(counts.get(kind, 0)) + 1
		var label := "%s%d" % [kind.capitalize(), counts[kind]]
		match kind:
			"dais":
				_build_dais(f, label, blocks["estrades"])
			"plinth":
				_build_plinth(f, label, blocks["obstacles"])
			"stump":
				_build_stump(f, label, blocks["obstacles"])
			"terrace":
				_build_terrace(f, label, blocks["terrasses"])
	StaticBatch.merge(_visual)


## Sommets des estrades (centre du plateau, à sa hauteur) : captures et tests.
func dais_tops() -> Array:
	var out: Array = []
	for f: Dictionary in layout.get("features", []):
		if f["kind"] == "dais":
			var p: Vector2 = f["pos"]
			out.append(Vector3(p.x, float(f["height"]), p.y))
	return out


## Éléments d'un type donné (« dais », « pit », « plinth », « stump », « terrace »).
func features_of(kind: String) -> Array:
	return (layout.get("features", []) as Array).filter(func(f: Dictionary) -> bool: return f["kind"] == kind)


# --- Sol ---------------------------------------------------------------------------------------

## Sol : grille régulière (pas `grid_step`) qui épouse les bassins, en collision (maillage concave) et en visuel ;
## le visuel déborde sous les galeries jusqu'à `half_size + 12` m. Remplace la boîte du nœud Floor de la scène.
func _build_floor(block: Node3D) -> void:
	var half := float(cfg.get("half_size", 30.0)) + 1.0
	var step := float(cfg.get("grid_step", 0.5))
	var n := int(ceil(half * 2.0 / step))
	var heights := PackedFloat32Array()
	heights.resize((n + 1) * (n + 1))
	for j in n + 1:
		for i in n + 1:
			heights[j * (n + 1) + i] = ArenaLayout.ground_height(layout, Vector2(-half + i * step, -half + j * step))
	var faces := PackedVector3Array()
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for j in n:
		var run_start := -1   # début d'une suite de cases plates (collision : un seul quadrilatère par suite)
		for i in n + 1:
			var flat := i < n and heights[j * (n + 1) + i] == 0.0 and heights[j * (n + 1) + i + 1] == 0.0 \
				and heights[(j + 1) * (n + 1) + i] == 0.0 and heights[(j + 1) * (n + 1) + i + 1] == 0.0
			if flat and run_start < 0:
				run_start = i
			if not flat and run_start >= 0:
				var z0r := -half + j * step
				var xa := -half + run_start * step
				var xb := -half + i * step
				for v in [Vector3(xa, 0, z0r), Vector3(xb, 0, z0r), Vector3(xb, 0, z0r + step),
						Vector3(xa, 0, z0r), Vector3(xb, 0, z0r + step), Vector3(xa, 0, z0r + step)]:
					faces.append(v)
				run_start = -1
			if i == n:
				break
			var x0 := -half + i * step
			var z0 := -half + j * step
			var a := Vector3(x0, heights[j * (n + 1) + i], z0)
			var b := Vector3(x0 + step, heights[j * (n + 1) + i + 1], z0)
			var c := Vector3(x0 + step, heights[(j + 1) * (n + 1) + i + 1], z0 + step)
			var d := Vector3(x0, heights[(j + 1) * (n + 1) + i], z0 + step)
			# deux triangles, face vers le haut (Godot : sens horaire vu du dessus = a, b, c avec z vers le bas)
			for v in [a, b, c, a, c, d]:
				if not flat:
					faces.append(v)
				st.set_uv(Vector2.ZERO)
				st.add_vertex(v)
	# couronne plate sous les galeries (visuel seulement)
	var outer := half + 12.0
	for q: Array in [[Vector2(-outer, -outer), Vector2(outer, -half)], [Vector2(-outer, half), Vector2(outer, outer)],
			[Vector2(-outer, -half), Vector2(-half, half)], [Vector2(half, -half), Vector2(outer, half)]]:
		var p0: Vector2 = q[0]
		var p1: Vector2 = q[1]
		var a := Vector3(p0.x, 0, p0.y)
		var b := Vector3(p1.x, 0, p0.y)
		var c := Vector3(p1.x, 0, p1.y)
		var d := Vector3(p0.x, 0, p1.y)
		for v in [a, b, c, a, c, d]:
			st.set_uv(Vector2.ZERO)
			st.add_vertex(v)
	st.generate_normals()
	st.generate_tangents()
	var floor_body := get_parent().get_node_or_null("Floor") as StaticBody3D
	var shape := ConcavePolygonShape3D.new()
	shape.set_faces(faces)
	if floor_body != null:
		floor_body.transform = Transform3D.IDENTITY
		var cs := floor_body.get_node_or_null("Shape") as CollisionShape3D
		if cs != null:
			cs.transform = Transform3D.IDENTITY
			cs.shape = shape
		var old := floor_body.get_node_or_null("Mesh") as MeshInstance3D
		if old != null:
			old.visible = false
	else:
		var body := StaticBody3D.new()
		body.name = "Sol"
		add_child(body)
		var cs := CollisionShape3D.new()
		cs.shape = shape
		body.add_child(cs)
	var mi := MeshInstance3D.new()
	mi.name = "Dalles"
	mi.mesh = st.commit()
	mi.material_override = materials.floor_mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	block.add_child(mi)


# --- Estrades ------------------------------------------------------------------------------------

## Estrade à degrés : collision en tronc de pyramide (contour bas = plateau + rampe), marches visibles centrées
## sur la rampe (écart ≤ demi-contremarche entre le pied et la pierre).
func _build_dais(f: Dictionary, label: String, block: Node3D) -> void:
	var h := float(f["height"])
	var run := float(f["run"])
	var steps := int(f["steps"])
	_frustum_body(label, ArenaLayout.dais_outline(f, run), ArenaLayout.dais_outline(f, 0.0), h)
	var tread := run / steps
	for k in steps:
		var outline := ArenaLayout.dais_outline(f, run - k * tread - tread * 0.5)
		var top := h * (k + 0.5) / steps
		_mesh(block, ArenaMesh.prism(outline, -0.05, top), materials.stone_mid)
	# plateau, légèrement en retrait, avec une dalle centrale en pierre plus sombre
	_mesh(block, ArenaMesh.prism(ArenaLayout.dais_outline(f, tread * 0.5), -0.05, h), materials.stone_mid)
	_mesh(block, ArenaMesh.prism(ArenaLayout.dais_outline(f, -float(f["top_half"]) * 0.45), h - 0.02, h + 0.015), materials.floor_mat)


## Corps statique en tronc de pyramide (contour bas au sol, contour haut à `h`), enfant de ce nœud.
func _frustum_body(label: String, low: PackedVector2Array, high: PackedVector2Array, h: float) -> StaticBody3D:
	var pts := PackedVector3Array()
	for p in low:
		pts.append(Vector3(p.x, -0.05, p.y))   # pied de rampe légèrement enterré : le héros n'accroche pas l'arête
	for p in high:
		pts.append(Vector3(p.x, h, p.y))
	var body := StaticBody3D.new()
	body.name = label
	add_child(body)
	var cs := CollisionShape3D.new()
	var shape := ConvexPolygonShape3D.new()
	shape.points = pts
	cs.shape = shape
	body.add_child(cs)
	return body


# --- Obstacles bas -------------------------------------------------------------------------------

## Socle drapé (référence : deux socles bas en pierre sculptée, drap rouge sombre jeté dessus).
func _build_plinth(f: Dictionary, label: String, block: Node3D) -> void:
	var size: Vector3 = f["size"]
	var p: Vector2 = f["pos"]
	var rot := float(f["rot"])
	var body := StaticBody3D.new()
	body.name = label
	add_child(body)
	body.position = Vector3(p.x, 0, p.y)
	body.rotation.y = rot
	var cs := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = size
	cs.shape = box
	cs.position.y = size.y * 0.5
	body.add_child(cs)
	var holder := Node3D.new()
	block.add_child(holder)
	holder.transform = body.transform
	var m := materials.stone_mid
	_box(holder, Vector3(size.x + 0.2, 0.18, size.z + 0.2), Vector3(0, 0.09, 0), m)            # plinthe
	_box(holder, Vector3(size.x - 0.1, size.y - 0.33, size.z - 0.1), Vector3(0, (size.y - 0.33) * 0.5 + 0.18, 0), m)
	_box(holder, Vector3(size.x + 0.12, 0.15, size.z + 0.12), Vector3(0, size.y - 0.075, 0), m)  # tablette
	# arcatures aveugles sur les grandes faces
	var n_arc := 4
	for side: float in [-1.0, 1.0]:
		for k in n_arc:
			var x := (k + 0.5) / n_arc * (size.x - 0.4) - (size.x - 0.4) * 0.5
			var arc := _mesh(holder, ArenaMesh.arch(0.17, 0.24, 0.06, 6, 0.25), m)
			arc.position = Vector3(x, 0.45, side * (size.z * 0.5 - 0.02))
			_box(holder, Vector3(0.07, 0.3, 0.06), Vector3(x - 0.205, 0.3, side * (size.z * 0.5 - 0.02)), m)
	_box(holder, Vector3(0.07, 0.3, 0.06), Vector3((size.x - 0.4) * 0.5 + 0.0, 0.3, size.z * 0.5 - 0.02), m)
	# drap rouge sombre jeté en travers (bible : rouge éteint toléré, ici sur un obstacle hors du centre)
	_mesh(holder, ArenaMesh.cloth(_drape_point.bind(size), 6, 10), materials.cloth)


## Point du drap d'un socle (u le long de la largeur du socle, v le long du drap) : il couvre le dessus et retombe
## sur les deux grandes faces.
func _drape_point(u: float, v: float, size: Vector3) -> Vector3:
	var z := (u - 0.5) * (size.z + 2.2)
	var over := maxf(absf(z) - size.z * 0.5, 0.0)
	var y := size.y + 0.02 + 0.012 * sin(v * 9.0) - over * (0.85 + 0.15 * sin(v * 7.0 + u * 3.0))
	z = clampf(z, -size.z * 0.5 - 0.05 - over * 0.08, size.z * 0.5 + 0.05 + over * 0.08)
	return Vector3((v - 0.5) * 1.3 + 0.35, y, z + 0.04 * sin(v * 13.0))


## Fût de colonne brisée sur sa base carrée (obstacle bas).
func _build_stump(f: Dictionary, label: String, block: Node3D) -> void:
	var p: Vector2 = f["pos"]
	var r := float(f["radius"])
	var h := float(f["height"])
	var body := StaticBody3D.new()
	body.name = label
	add_child(body)
	body.position = Vector3(p.x, 0, p.y)
	var cs := CollisionShape3D.new()
	var cyl := CylinderShape3D.new()
	cyl.radius = r
	cyl.height = h
	cs.shape = cyl
	cs.position.y = h * 0.5
	body.add_child(cs)
	var holder := Node3D.new()
	block.add_child(holder)
	holder.position = body.position
	holder.rotation.y = float(f["rot"])
	var m := materials.stone_mid
	_box(holder, Vector3(r * 2.3, 0.25, r * 2.3), Vector3(0, 0.125, 0), m)
	var profile := [Vector2(r * 1.02, 0.0), Vector2(r * 1.02, 0.32), Vector2(r * 0.86, 0.38), Vector2(r * 0.8, h * 0.8),
		Vector2(r * 0.55, h), Vector2(r * 0.2, h * 0.93)]
	_mesh(holder, ArenaMesh.lathe(profile, 12), m)
	# éclat tombé au pied
	var chunk := _box(holder, Vector3(0.35, 0.22, 0.28), Vector3(r * 1.6, 0.11, r * 0.5), m)
	chunk.rotation = Vector3(0.2, 0.7, 0.1)


# --- Terrasses latérales ---------------------------------------------------------------------------

## Terrasse au pied d'une galerie (est ou ouest) : plateau à `height`, marches sur l'avant et aux deux bouts.
func _build_terrace(f: Dictionary, label: String, block: Node3D) -> void:
	var side := float(f["side"])
	var inner := float(f["inner_edge"])
	var h := float(f["height"])
	var run := float(f["run"])
	var steps := int(f["steps"])
	var hl := float(f["half_length"])
	var wall := float(cfg.get("half_size", 30.0)) + 1.0
	_frustum_body(label, _terrace_outline(side, inner, wall, hl + run), _terrace_outline(side, inner + run, wall, hl), h)
	var tread := run / steps
	for k in steps:
		var o := run - k * tread - tread * 0.5
		_mesh(block, ArenaMesh.prism(_terrace_outline(side, inner + run - o, wall + 1.0, hl + o), -0.05, h * (k + 0.5) / steps),
			materials.stone_mid)
	_mesh(block, ArenaMesh.prism(_terrace_outline(side, inner + run - tread * 0.5, wall + 1.0, hl + tread * 0.5), -0.05, h),
		materials.stone_mid)
	_mesh(block, ArenaMesh.prism(_terrace_outline(side, inner + run + 0.4, wall + 1.0, hl - 0.4), h - 0.02, h + 0.012),
		materials.floor_mat)


## Rectangle d'une terrasse (côté ±X) : de |x| = x_in à |x| = x_out, |z| ≤ hz ; angles croissants.
func _terrace_outline(side: float, x_in: float, x_out: float, hz: float) -> PackedVector2Array:
	var a := minf(side * x_in, side * x_out)
	var b := maxf(side * x_in, side * x_out)
	return PackedVector2Array([Vector2(a, -hz), Vector2(b, -hz), Vector2(b, hz), Vector2(a, hz)])


# --- primitives ----------------------------------------------------------------------------------

func _mesh(parent: Node3D, mesh: Mesh, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat
	parent.add_child(mi)
	return mi


func _box(parent: Node3D, size: Vector3, pos: Vector3, mat: Material) -> MeshInstance3D:
	var b := BoxMesh.new()
	b.size = size
	var mi := _mesh(parent, b, mat)
	mi.position = pos
	return mi
