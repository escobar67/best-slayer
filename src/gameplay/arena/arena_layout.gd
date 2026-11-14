extends RefCounted
## Plan d'une arène générée (GDD Arène procédurale) : grille de cases, obstacles, emplacements, univers de décor.
## Données pures : aucune scène, aucun nœud. Le repère est celui du jeu, centre de l'arène en (0, 0).

enum { FLOOR = 0, WALL = 1, OBSTACLE = 2 }

var cells := 30
var cell_size := 2.0
## cells × cells octets : FLOOR, WALL (contour plein) ou OBSTACLE.
var grid := PackedByteArray()
## Chaque obstacle : {kind, i, j, w, h, height, tall, round, inset} (i, j : case d'angle ; w, h : cases).
var obstacles: Array[Dictionary] = []
## {hero: Array[Vector2], spawn_ring: Array[Vector2], chests: Array[Vector2], poi: Array[Vector2]} en mètres (x, z).
var markers := {}
var biome := ""
var shape := ""
var template := ""
var arena_seed := 0
var attempt := 0
var fallback := false
var gen_version := 0


func setup(cell_count: int, size: float) -> void:
	cells = cell_count
	cell_size = size
	grid = PackedByteArray()
	grid.resize(cells * cells)


func half() -> float:
	return cells * cell_size * 0.5


func inside(i: int, j: int) -> bool:
	return i >= 0 and j >= 0 and i < cells and j < cells


func at(i: int, j: int) -> int:
	return grid[j * cells + i] if inside(i, j) else WALL


func put(i: int, j: int, value: int) -> void:
	grid[j * cells + i] = value


## Centre d'une case, en mètres (x, z).
func center(i: int, j: int) -> Vector2:
	return Vector2((i + 0.5) * cell_size - half(), (j + 0.5) * cell_size - half())


func cell_of(pos: Vector3) -> Vector2i:
	return Vector2i(floori((pos.x + half()) / cell_size), floori((pos.z + half()) / cell_size))


## Vrai si le point est sur du sol libre (ni contour, ni obstacle, ni hors de la grille).
func is_floor_at(pos: Vector3) -> bool:
	var c := cell_of(pos)
	return at(c.x, c.y) == FLOOR


func floor_cells() -> int:
	return grid.count(FLOOR)


func floor_area() -> float:
	return floor_cells() * cell_size * cell_size


## Centre d'un obstacle au sol, en mètres.
func obstacle_center(o: Dictionary) -> Vector3:
	var x := (int(o["i"]) + int(o["w"]) * 0.5) * cell_size - half()
	var z := (int(o["j"]) + int(o["h"]) * 0.5) * cell_size - half()
	return Vector3(x, 0.0, z)


## Volume réel d'un obstacle (largeur, hauteur, profondeur) : son emprise moins le retrait.
func obstacle_size(o: Dictionary) -> Vector3:
	var inset := float(o.get("inset", 0.0)) * 2.0
	return Vector3(int(o["w"]) * cell_size - inset, float(o["height"]), int(o["h"]) * cell_size - inset)


## Cases de contour en coin saillant, rendues en biseau (une demi-case) : un contour oblique devient un pan net
## au lieu d'un escalier. Chaque entrée : {i, j, sx, sz}, (sx, sz) = côté ouvert vers le sol.
## La case reste pleine pour le plan (navigation, apparitions) : le biseau ne fait que libérer de la place.
func wall_wedges() -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for j in cells:
		for i in cells:
			if at(i, j) != WALL:
				continue
			for d: Vector2i in [Vector2i(1, 1), Vector2i(1, -1), Vector2i(-1, 1), Vector2i(-1, -1)]:
				if at(i + d.x, j) != WALL and at(i, j + d.y) != WALL and at(i - d.x, j) == WALL and at(i, j - d.y) == WALL:
					out.append({"i": i, "j": j, "sx": d.x, "sz": d.y})
					break
	return out


## Triangle au sol (mètres, x et z) d'un biseau : l'angle droit est du côté du massif.
func wedge_triangle(wedge: Dictionary) -> PackedVector2Array:
	var c := center(int(wedge["i"]), int(wedge["j"]))
	var hx := cell_size * 0.5 * int(wedge["sx"])
	var hz := cell_size * 0.5 * int(wedge["sz"])
	return PackedVector2Array([Vector2(c.x - hx, c.y - hz), Vector2(c.x + hx, c.y - hz), Vector2(c.x - hx, c.y + hz)])


## Rectangles de contour plein, fusionnés par rangées : [Rect2i(i, j, w, h), …]. Les biseaux n'en font pas partie.
func wall_rects() -> Array[Rect2i]:
	var out: Array[Rect2i] = []
	var open := {}          # (i, w) -> indice du rectangle prolongeable
	var cut := {}
	for wedge in wall_wedges():
		cut[Vector2i(int(wedge["i"]), int(wedge["j"]))] = true
	for j in cells:
		var runs := {}
		var i := 0
		while i < cells:
			if at(i, j) != WALL or cut.has(Vector2i(i, j)):
				i += 1
				continue
			var start := i
			while i < cells and at(i, j) == WALL and not cut.has(Vector2i(i, j)):
				i += 1
			runs[Vector2i(start, i - start)] = true
		var next_open := {}
		for run: Vector2i in runs:
			if open.has(run):
				var index: int = open[run]
				out[index] = Rect2i(out[index].position, Vector2i(run.y, out[index].size.y + 1))
				next_open[run] = index
			else:
				out.append(Rect2i(run.x, j, run.y, 1))
				next_open[run] = out.size() - 1
		open = next_open
	return out


## Empreinte du plan : identique pour la même graine et le même générateur (CA-01).
func digest() -> String:
	var parts := [gen_version, cells, cell_size, biome, shape, template, fallback, grid.hex_encode()]
	for o in obstacles:
		parts.append("%s:%d:%d:%d:%d" % [o["kind"], o["i"], o["j"], o["w"], o["h"]])
	for key: String in ["hero", "chests", "poi"]:
		for p: Vector2 in markers.get(key, []):
			parts.append("%s:%.2f:%.2f" % [key, p.x, p.y])
	return "|".join(parts.map(func(v: Variant) -> String: return str(v))).sha256_text()
