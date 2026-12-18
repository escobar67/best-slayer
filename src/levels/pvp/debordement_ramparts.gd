extends RefCounted
## Remparts du Débordement habillés (juge extérieur du 2026-12-18 : « boîtes de maquette ») : un contrefort de pierre à
## deux ressauts et larmiers devant chaque pilier de la Fonderie, une rangée de corbeaux sous la corniche, et une
## bannière d'équipe pendue à chaque contrefort de la moitié de l'équipe (`banner_slots`). Pierre : la matière scannée
## du décor (`decor.stone`). Rien ne dépasse dans la cour (tout reste derrière la face du muret, z ≥ 0 du côté).
## Réglages : `arena_debordement.json > layout > ramparts`.
##
## Exemple : `var slots := DebordementRamparts.build(layout_node, 30.0, 6, decor.stone, cfg)` → [{pos, yaw}, …]

const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")


## Pose contreforts et corbeaux sous `parent` (cour de demi-côté `half`, `bays` travées par côté, comme le décor).
## Renvoie les points d'accroche des bannières : {"pos": Vector3 (monde, haut de la hampe), "yaw": float}.
static func build(parent: Node3D, half: float, bays: int, stone: Material, cfg: Dictionary) -> Array[Dictionary]:
	var slots: Array[Dictionary] = []
	if cfg.is_empty() or stone == null:
		return slots
	var root := Node3D.new()
	root.name = "Remparts"
	parent.add_child(root)
	var face := FonderieDecor.PIER_Z - FonderieDecor.PIER_DEPTH * 0.5   # face des piliers, depuis le muret
	var low: Array = cfg.get("tier_low", [2.0, 4.2, 0.02])    # largeur, hauteur, avancée (z de la face)
	var high: Array = cfg.get("tier_high", [1.7, 8.6, 0.32])
	var slope := float(cfg.get("weathering_m", 0.7))
	var bay := half * 2.0 / float(bays)
	var corbel: Array = cfg.get("corbel", [0.34, 0.5, 0.4])   # largeur, hauteur, avancée
	var corbel_every := float(cfg.get("corbel_every_m", 1.1))
	var corbel_y := FonderieDecor.WALL_TOP - 0.35 - float(corbel[1]) * 0.5
	for side in 4:
		var yaw := side * PI * 0.5
		var h := Node3D.new()
		h.name = "Cote%d" % side
		root.add_child(h)
		h.rotation.y = yaw
		h.position = Vector3(0, 0, half).rotated(Vector3.UP, yaw)
		var st := SurfaceTool.new()
		st.begin(Mesh.PRIMITIVE_TRIANGLES)
		for i in range(1, bays):
			var x := -half + bay * i
			var z0 := float(low[2])
			var z1 := float(high[2])
			var y0 := float(low[1])
			var y1 := float(high[1])
			# ressaut bas : face à z0, larmier jusqu'au ressaut haut ; ressaut haut : face à z1, larmier jusqu'au pilier
			_prism(st, x, float(low[0]), [Vector2(z0, 0.0), Vector2(z0, y0), Vector2(z1, y0 + slope), Vector2(face, y0 + slope),
				Vector2(face, 0.0)])
			_prism(st, x, float(high[0]), [Vector2(z1, y0 + slope), Vector2(z1, y1), Vector2(face, y1 + slope * 1.4),
				Vector2(face, y0 + slope)])
			var world := h.position + Vector3(x, 0, z1 - float(cfg.get("banner_gap_m", 0.05))).rotated(Vector3.UP, yaw)
			world.y = y1 - float(cfg.get("banner_drop_m", 0.25))
			# pas de bannière au mur central (il coupe le pilier du milieu des longs côtés)
			if absf(world.x) > 1.5:
				slots.append({"pos": world, "yaw": yaw})
		# corbeaux sous la corniche, le long de tout le côté
		var n := int(half * 2.0 / corbel_every)
		for k in n + 1:
			var cx := -half + k * (half * 2.0 / float(n))
			_box(st, Vector3(float(corbel[0]), float(corbel[1]), float(corbel[2])),
				Vector3(cx, corbel_y, face - float(corbel[2]) * 0.5))
		st.generate_normals()
		var mi := MeshInstance3D.new()
		mi.name = "Contreforts"
		mi.mesh = st.commit()
		mi.material_override = stone
		h.add_child(mi)
	return slots


## Prisme : le profil `prof` (z, y), parcouru dans un sens, extrudé sur `width` m le long de X autour de `x`.
static func _prism(st: SurfaceTool, x: float, width: float, prof: Array) -> void:
	var a := x - width * 0.5
	var b := x + width * 0.5
	var pts := PackedVector2Array()
	for p: Vector2 in prof:
		pts.append(p)
	if Geometry2D.is_polygon_clockwise(pts):
		pts.reverse()
	var tris := Geometry2D.triangulate_polygon(pts)
	st.set_smooth_group(-1)
	for i in range(0, tris.size(), 3):
		for k: int in [0, 1, 2]:
			var p := pts[tris[i + k]]
			st.add_vertex(Vector3(b, p.y, p.x))
		for k: int in [0, 2, 1]:
			var p := pts[tris[i + k]]
			st.add_vertex(Vector3(a, p.y, p.x))
	for i in pts.size():
		var p := pts[i]
		var q := pts[(i + 1) % pts.size()]
		_quad(st, Vector3(a, p.y, p.x), Vector3(b, p.y, p.x), Vector3(b, q.y, q.x), Vector3(a, q.y, q.x))


static func _box(st: SurfaceTool, size: Vector3, c: Vector3) -> void:
	var hs := size * 0.5
	var v := func(sx: float, sy: float, sz: float) -> Vector3: return c + Vector3(sx * hs.x, sy * hs.y, sz * hs.z)
	st.set_smooth_group(-1)
	_quad(st, v.call(-1, -1, -1), v.call(-1, 1, -1), v.call(1, 1, -1), v.call(1, -1, -1))
	_quad(st, v.call(1, -1, 1), v.call(1, 1, 1), v.call(-1, 1, 1), v.call(-1, -1, 1))
	_quad(st, v.call(-1, -1, 1), v.call(-1, 1, 1), v.call(-1, 1, -1), v.call(-1, -1, -1))
	_quad(st, v.call(1, -1, -1), v.call(1, 1, -1), v.call(1, 1, 1), v.call(1, -1, 1))
	_quad(st, v.call(-1, 1, -1), v.call(-1, 1, 1), v.call(1, 1, 1), v.call(1, 1, -1))
	_quad(st, v.call(-1, -1, 1), v.call(-1, -1, -1), v.call(1, -1, -1), v.call(1, -1, 1))


## Quadrilatère a-b-c-d (deux triangles). Le shader de pierre est double face : l'ordre n'importe que pour les normales.
static func _quad(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, d: Vector3) -> void:
	for p: Vector3 in [a, b, c, a, c, d]:
		st.add_vertex(p)
