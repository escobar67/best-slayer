extends RefCounted
## Disposition de l'arène « Le Radôme 12 » (planche design/art/PNG/arene_radome_12_jour.png, validée le 2026-11-23).
## Logique pure : les réglages (`assets/data/arena_radome.json`) entrent, une disposition sort ; aucune graine, l'arène
## est fixe. La construction (collisions, volumes gris du blocage) est dans `radome_test.gd`. Les vérifications de
## jouabilité (GDD Arène procédurale, règles 3, 4 et 7) sont ici pour être testées sans scène.
##
## Exemple :
##   var layout := RadomeLayout.build(GameData.get_domain("arena_radome"))
##   RadomeLayout.is_open(layout, Vector2(0, 0), 1.5)   # true : le centre est libre

## Angle de la planche (0 = est, 90 = sud) vers une direction du plan XZ, rangée en Vector2(x, z).
static func dir(angle_deg: float) -> Vector2:
	return Vector2(cos(deg_to_rad(angle_deg)), sin(deg_to_rad(angle_deg)))


## Disposition : {play_radius, wall, barriers: [{pos: Vector2, size: Vector3, rot: float}], hero_spawns: [Vector2],
## enemy_spawns: [Vector2], dome, annexes, gate}. `rot` tourne le bloc autour de Y (tangent au cercle).
static func build(cfg: Dictionary) -> Dictionary:
	var bcfg: Dictionary = cfg.get("barriers", {})
	var s: Array = bcfg.get("size", [2.6, 0.75, 1.0])
	var size := Vector3(float(s[0]), float(s[1]), float(s[2]))
	var barriers: Array = []
	for ring: Dictionary in bcfg.get("rings", []):
		for a: Variant in ring.get("angles", []):
			var d := dir(float(a))
			# Tangent au cercle : la longueur du bloc suit la tangente (rotation de -angle + 90° autour de Y)
			barriers.append({"pos": d * float(ring.get("radius", 15.0)), "size": size,
				"rot": -deg_to_rad(float(a)) + PI * 0.5})
	var heroes: Array = []
	for p: Array in cfg.get("hero_spawns", [[0.0, 9.0]]):
		heroes.append(Vector2(float(p[0]), float(p[1])))
	var layout := {"play_radius": float(cfg.get("play_radius", 30.0)), "wall": cfg.get("wall", {}),
		"barriers": barriers, "hero_spawns": heroes, "dome": cfg.get("dome", {}), "annexes": cfg.get("annexes", []),
		"gate": cfg.get("gate", {}), "porch": cfg.get("porch", {}), "drain": cfg.get("drain", {}), "center_clear": float(bcfg.get("center_clear", 0.0))}
	layout["enemy_spawns"] = _enemy_spawns(layout, cfg.get("enemy_spawns", {}))
	return layout


## Points d'apparition des ennemis : `count` angles réguliers sur l'anneau ; un point trop près d'un bloc
## (`clearance`) glisse le long de l'anneau jusqu'à trouver de la place, sinon il est retiré.
static func _enemy_spawns(layout: Dictionary, ecfg: Dictionary) -> Array:
	var out: Array = []
	var count := int(ecfg.get("count", 16))
	var radius := float(ecfg.get("radius", 25.0))
	var clearance := float(ecfg.get("clearance", 2.0))
	for i in count:
		var base := 360.0 * i / count
		for shift: float in [0.0, 4.0, -4.0, 8.0, -8.0]:
			var p := dir(base + shift) * radius
			if barrier_distance(layout, p) >= clearance:
				out.append(p)
				break
	return out


## Distance du point `p` (plan XZ) au bloc le plus proche (0 à l'intérieur d'un bloc ; INF sans bloc).
static func barrier_distance(layout: Dictionary, p: Vector2) -> float:
	var best := INF
	for b: Dictionary in layout["barriers"]:
		var local := (p - (b["pos"] as Vector2)).rotated(float(b["rot"]))
		var half := Vector2((b["size"] as Vector3).x, (b["size"] as Vector3).z) * 0.5
		var q := Vector2(maxf(absf(local.x) - half.x, 0.0), maxf(absf(local.y) - half.y, 0.0))
		best = minf(best, q.length())
	return best


## Un disque de rayon `radius` centré en `p` tient-il sur la piste sans toucher un bloc ni le muret ?
static func is_open(layout: Dictionary, p: Vector2, radius: float) -> bool:
	return p.length() + radius <= float(layout["play_radius"]) and barrier_distance(layout, p) >= radius


## Surface jouable (m²) : disque de la piste moins l'emprise des blocs (GDD F1).
static func play_area(layout: Dictionary) -> float:
	var r := float(layout["play_radius"])
	var area := PI * r * r
	for b: Dictionary in layout["barriers"]:
		area -= (b["size"] as Vector3).x * (b["size"] as Vector3).z
	return area


## Grille de `cell` m sur la piste : cases où un disque de rayon `radius` passe. Renvoie {Vector2i: true}.
static func open_cells(layout: Dictionary, cell: float, radius: float) -> Dictionary:
	var cells := {}
	var n := int(ceil(float(layout["play_radius"]) / cell))
	for ix in range(-n, n + 1):
		for iz in range(-n, n + 1):
			if is_open(layout, Vector2(ix, iz) * cell, radius):
				cells[Vector2i(ix, iz)] = true
	return cells


## Part des cases libres atteintes depuis `start` en 4-voisinage (GDD F2 : 1,0 = tout est relié).
static func reachable_ratio(cells: Dictionary, start: Vector2i) -> float:
	if not cells.has(start) or cells.is_empty():
		return 0.0
	var seen := {start: true}
	var todo: Array[Vector2i] = [start]
	while not todo.is_empty():
		var c: Vector2i = todo.pop_back()
		for d: Vector2i in [Vector2i(1, 0), Vector2i(-1, 0), Vector2i(0, 1), Vector2i(0, -1)]:
			var nb := c + d
			if cells.has(nb) and not seen.has(nb):
				seen[nb] = true
				todo.append(nb)
	return float(seen.size()) / float(cells.size())
