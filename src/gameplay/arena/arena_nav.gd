extends RefCounted
## Navigation des ennemis sur une arène générée (GDD Arène procédurale, règle 6) : champ de distances vers la case
## de la cible, calculé sur la grille du plan. Un ennemi qui fonce droit sur un obstacle le contourne au lieu de
## buter dessus. Logique pure et déterministe : mêmes positions ⇒ même direction.
## Exemple : `desired = nav.steer(global_position, desired, hero.global_position)`.

const ArenaLayout := preload("res://src/gameplay/arena/arena_layout.gd")

const UNREACHED := 1 << 20
const CACHE_MAX := 6
## Distance sondée devant l'ennemi (m) : au-delà, la ligne droite reste la meilleure route.
const PROBE := 2.2
const NEIGHBOURS: Array[Vector2i] = [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1),
	Vector2i(1, 1), Vector2i(1, -1), Vector2i(-1, 1), Vector2i(-1, -1)]

var layout: ArenaLayout
var _fields := {}          # case cible -> PackedInt32Array de distances (×10 ; diagonale = 14)
var _order: Array[Vector2i] = []


func _init(arena_layout: ArenaLayout) -> void:
	layout = arena_layout


func blocked(i: int, j: int) -> bool:
	return layout.at(i, j) != ArenaLayout.FLOOR


## Vitesse voulue corrigée : inchangée si la voie est libre, sinon dirigée le long du plus court chemin vers la cible.
func steer(from: Vector3, desired: Vector3, target: Vector3) -> Vector3:
	var speed := Vector2(desired.x, desired.z).length()
	if speed < 0.01:
		return desired
	var dir := Vector3(desired.x, 0.0, desired.z) / speed
	var to_target := Vector3(target.x - from.x, 0.0, target.z - from.z)
	if to_target.length() < 0.5 or dir.dot(to_target.normalized()) < 0.2:
		return desired          # il ne poursuit pas (recul, esquive) : la physique suffit
	var probe_cell := layout.cell_of(from + dir * minf(PROBE, to_target.length()))
	if not blocked(probe_cell.x, probe_cell.y):
		return desired
	var next := next_cell(layout.cell_of(from), layout.cell_of(target))
	if next == Vector2i(-1, -1):
		return desired
	var c := layout.center(next.x, next.y)
	var way := Vector3(c.x - from.x, 0.0, c.y - from.z)
	if way.length() < 0.05:
		return desired
	way = way.normalized() * speed
	return Vector3(way.x, desired.y, way.z)


## Case voisine la plus proche de la cible, ou (-1, -1) si aucune route.
func next_cell(from: Vector2i, target: Vector2i) -> Vector2i:
	var field := field_to(target)
	var n := layout.cells
	var best := Vector2i(-1, -1)
	var best_d := UNREACHED
	if layout.inside(from.x, from.y):
		best_d = field[from.y * n + from.x]
	for d: Vector2i in NEIGHBOURS:
		var q := from + d
		if not layout.inside(q.x, q.y) or blocked(q.x, q.y):
			continue
		if d.x != 0 and d.y != 0 and (blocked(from.x + d.x, from.y) or blocked(from.x, from.y + d.y)):
			continue            # pas de diagonale qui rase un coin
		var dist := field[q.y * n + q.x]
		if dist < best_d:
			best_d = dist
			best = q
	return best


## Champ de distances vers `target` (gardé en mémoire pour les dernières cibles).
func field_to(target: Vector2i) -> PackedInt32Array:
	if _fields.has(target):
		return _fields[target]
	var n := layout.cells
	var field := PackedInt32Array()
	field.resize(n * n)
	field.fill(UNREACHED)
	var start := _nearest_floor(target)
	if start != Vector2i(-1, -1):
		# parcours par niveaux de coût (10 ou 14) : files par distance, sans tas
		var buckets := {0: [start]}
		field[start.y * n + start.x] = 0
		var cost := 0
		var pending := 1
		while pending > 0:
			var bucket: Array = buckets.get(cost, [])
			buckets.erase(cost)
			for c: Vector2i in bucket:
				pending -= 1
				if field[c.y * n + c.x] != cost:
					continue
				for d: Vector2i in NEIGHBOURS:
					var q := c + d
					if not layout.inside(q.x, q.y) or blocked(q.x, q.y):
						continue
					if d.x != 0 and d.y != 0 and (blocked(c.x + d.x, c.y) or blocked(c.x, c.y + d.y)):
						continue
					var step := 14 if d.x != 0 and d.y != 0 else 10
					if cost + step < field[q.y * n + q.x]:
						field[q.y * n + q.x] = cost + step
						if not buckets.has(cost + step):
							buckets[cost + step] = []
						(buckets[cost + step] as Array).append(q)
						pending += 1
			cost += 1
	_fields[target] = field
	_order.append(target)
	if _order.size() > CACHE_MAX:
		_fields.erase(_order.pop_front())
	return field


## La cible peut être sur un socle (case pleine) : on vise la case de sol la plus proche.
func _nearest_floor(cell: Vector2i) -> Vector2i:
	var c := Vector2i(clampi(cell.x, 0, layout.cells - 1), clampi(cell.y, 0, layout.cells - 1))
	if not blocked(c.x, c.y):
		return c
	for radius in range(1, 6):
		var best := Vector2i(-1, -1)
		var best_d := 1.0e9
		for dj in range(-radius, radius + 1):
			for di in range(-radius, radius + 1):
				var q := c + Vector2i(di, dj)
				if layout.inside(q.x, q.y) and not blocked(q.x, q.y) and Vector2(di, dj).length() < best_d:
					best_d = Vector2(di, dj).length()
					best = q
		if best != Vector2i(-1, -1):
			return best
	return Vector2i(-1, -1)
