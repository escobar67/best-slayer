extends RefCounted
## Ornements vectoriels du style Céleste v2 (planches `design/art/concepts/ui_*_celeste_*`) : étoiles à quatre
## branches, constellations, filets effilés, anneaux, arche de titre. Tout se dessine au trait dans le `_draw` d'un
## CanvasItem passé en paramètre : net à toutes les échelles d'interface, aucune texture. Purement visuel, aucun hasard
## de partie (le scintillement vient du temps `t` passé par l'appelant, jamais d'un flux du jeu).
##
## Exemple, dans un `_draw()` : CelesteOrnament.arch(self, Rect2(0, 0, 420, 70), CelesteOrnament.IVORY, CelesteOrnament.CYAN)

const IVORY := Color(0.925, 0.902, 0.855)
const CYAN := Color(0.62, 0.776, 0.808)   # acier bleuté pâle depuis le 2026-12-14 (même teinte que UiTheme.ACCENT)
const GOLD := Color(1.0, 0.788, 0.235)
const INK := Color(0.035, 0.045, 0.065)

const CURVE_STEPS := 28


## Étoile à quatre branches (branches fines, petit halo). `size` = rayon des branches longues.
static func star(ci, at: Vector2, size: float, color: Color, twinkle := 1.0) -> void:
	var s := size * clampf(twinkle, 0.5, 1.3)
	ci.draw_circle(at, s * 0.9, Color(color, color.a * 0.10))
	ci.draw_circle(at, s * 0.5, Color(color, color.a * 0.18))
	var pts := PackedVector2Array()
	for i in 8:
		var ang := -PI * 0.5 + i * PI * 0.25
		pts.append(at + Vector2.from_angle(ang) * (s if i % 2 == 0 else s * 0.14))
	ci.draw_colored_polygon(pts, color)


## Point lumineux (nœud de constellation).
static func dot(ci, at: Vector2, radius: float, color: Color) -> void:
	ci.draw_circle(at, radius * 2.6, Color(color, color.a * 0.10))
	ci.draw_circle(at, radius * 1.6, Color(color, color.a * 0.22))
	ci.draw_circle(at, radius, color)


## Trait à halo : trois passes de plus en plus fines.
static func glow_line(ci, pts: PackedVector2Array, color: Color, width: float, halo := 0.2) -> void:
	if pts.size() < 2:
		return
	ci.draw_polyline(pts, Color(color, color.a * halo * 0.6), width + 5.0, true)
	ci.draw_polyline(pts, Color(color, color.a * halo * 1.4), width + 2.0, true)
	ci.draw_polyline(pts, color, width, true)


## Trait qui s'éteint vers un bout : `fade_start` / `fade_end` = opacité relative aux deux extrémités (0 à 1).
static func fading_line(ci, pts: PackedVector2Array, color: Color, width: float, fade_start := 1.0, fade_end := 0.0) -> void:
	if pts.size() < 2:
		return
	var cols := PackedColorArray()
	for i in pts.size():
		var t := float(i) / float(pts.size() - 1)
		cols.append(Color(color, color.a * lerpf(fade_start, fade_end, t)))
	ci.draw_polyline_colors(pts, cols, width, true)


## Courbe de Bézier quadratique.
static func bezier(a: Vector2, c: Vector2, b: Vector2, steps := CURVE_STEPS) -> PackedVector2Array:
	var pts := PackedVector2Array()
	for i in steps + 1:
		var t := float(i) / steps
		pts.append(a.lerp(c, t).lerp(c.lerp(b, t), t))
	return pts


## Courbe de Bézier cubique.
static func cubic(a: Vector2, c1: Vector2, c2: Vector2, b: Vector2, steps := CURVE_STEPS) -> PackedVector2Array:
	var pts := PackedVector2Array()
	for i in steps + 1:
		var t := float(i) / steps
		var q0 := a.lerp(c1, t)
		var q1 := c1.lerp(c2, t)
		var q2 := c2.lerp(b, t)
		pts.append(q0.lerp(q1, t).lerp(q1.lerp(q2, t), t))
	return pts


## Constellation : segments fins entre les points, un nœud à chaque point (le premier et le dernier plus marqués).
static func constellation(ci, points: PackedVector2Array, color: Color, width := 1.0, node_radius := 2.0) -> void:
	if points.size() < 2:
		return
	ci.draw_polyline(points, Color(color, color.a * 0.55), width, true)
	for i in points.size():
		var r := node_radius * (1.35 if i == 0 or i == points.size() - 1 else 1.0)
		dot(ci, points[i], r, color)


## Contour d'une lentille (ellipse aplatie à pointes douces) centrée dans `rect` : cadre de la vague au haut de l'écran.
static func lens_outline(rect: Rect2, bulge := 0.55, steps := 40) -> PackedVector2Array:
	var pts := PackedVector2Array()
	var c := rect.get_center()
	var hw := rect.size.x * 0.5
	var hh := rect.size.y * 0.5
	for i in steps + 1:
		var a := TAU * float(i) / steps
		var cs := cos(a)
		var sn := sin(a)
		# Superellipse : plus plate en haut et en bas, pointes douces aux extrémités.
		var x := signf(cs) * pow(absf(cs), 0.8)
		var y := signf(sn) * pow(absf(sn), 1.0 + bulge)
		pts.append(c + Vector2(x * hw, y * hh))
	return pts


## Arche de titre (haut central) : lentille à filet ivoire, étoile au sommet et au pied, courtes queues qui partent des
## pointes avec leurs nœuds de constellation. `accent` colore les queues et l'étoile.
static func arch(ci, rect: Rect2, line: Color, accent: Color, t := 0.0) -> void:
	var body := lens_outline(rect)
	# Fond : lentille sombre translucide, un peu plus claire vers le haut.
	ci.draw_colored_polygon(body, Color(0.03, 0.04, 0.06, 0.78))
	ci.draw_polyline(body, Color(line, line.a * 0.9), 1.4, true)
	var inner := lens_outline(rect.grow_individual(-5, -4, -5, -4))
	ci.draw_polyline(inner, Color(line, line.a * 0.28), 1.0, true)
	var c := rect.get_center()
	var tw := 0.9 + 0.1 * sin(t * 2.2)
	star(ci, Vector2(c.x, rect.position.y), minf(rect.size.y * 0.16, 9.0), Color(line, 1.0), tw)
	star(ci, Vector2(c.x, rect.end.y), minf(rect.size.y * 0.1, 6.0), Color(line, 0.7), 1.0)
	# Queues : de chaque pointe, une courbe qui remonte puis s'éteint, et une constellation de trois nœuds.
	for side in [-1.0, 1.0]:
		var tip := Vector2(c.x + side * rect.size.x * 0.5, c.y)
		var far := tip + Vector2(side * rect.size.x * 0.34, -rect.size.y * 0.1)
		var tail := bezier(tip, tip + Vector2(side * rect.size.x * 0.12, rect.size.y * 0.32), far)
		fading_line(ci, tail, accent, 1.2, 0.9, 0.0)
		var p1 := tip + Vector2(side * rect.size.x * 0.14, -rect.size.y * 0.42)
		var p2 := tip + Vector2(side * rect.size.x * 0.27, -rect.size.y * 0.62)
		var p3 := tip + Vector2(side * rect.size.x * 0.36, -rect.size.y * 0.3)
		constellation(ci, PackedVector2Array([tip, p1, p2, p3]), Color(accent, 0.8), 1.0, 1.6)


## Filet horizontal orné : une ligne qui s'éteint aux deux bouts, un petit losange et une étoile au centre.
static func divider(ci, from: Vector2, to: Vector2, color: Color, with_star := true) -> void:
	var mid := from.lerp(to, 0.5)
	var half := (to - from) * 0.5
	var left := PackedVector2Array([from, mid - half * 0.12])
	var right := PackedVector2Array([mid + half * 0.12, to])
	fading_line(ci, left, color, 1.0, 0.0, 0.9)
	fading_line(ci, right, color, 1.0, 0.9, 0.0)
	if with_star:
		star(ci, mid, 5.0, color)


## Cadre de coin : deux arcs concentriques et un point, posés dans un coin haut gauche (`flip_x` / `flip_y` pour les autres).
static func corner(ci, at: Vector2, span: float, color: Color, flip_x := false, flip_y := false, accent := CYAN) -> void:
	var sx := -1.0 if flip_x else 1.0
	var sy := -1.0 if flip_y else 1.0
	var outer := bezier(at + Vector2(0, span * 1.2 * sy), at, at + Vector2(span * 1.6 * sx, 0))
	var inner := bezier(at + Vector2(span * 0.22 * sx, span * 0.95 * sy), at + Vector2(span * 0.22 * sx, span * 0.2 * sy),
		at + Vector2(span * 1.25 * sx, span * 0.2 * sy))
	ci.draw_polyline(outer, Color(color, color.a * 0.6), 1.2, true)
	ci.draw_polyline(inner, Color(accent, accent.a * 0.7), 1.0, true)
	dot(ci, outer[4], 1.4, color)
	star(ci, at + Vector2(span * 0.68 * sx, 0), clampf(span * 0.22, 5.0, 11.0), color)


## Anneau (capacité, portrait) : fond sombre, liseré, et en option un arc de progression de 0 à 1 depuis le haut.
static func ring(ci, center: Vector2, radius: float, color: Color, width := 1.6, fill := Color(0.03, 0.04, 0.06, 0.85), progress := -1.0, arc_color := CYAN) -> void:
	if fill.a > 0.0:
		ci.draw_circle(center, radius, fill)
	ci.draw_arc(center, radius, 0.0, TAU, 56, Color(color, color.a * 0.9), width, true)
	if progress >= 0.0:
		var a0 := -PI * 0.5
		ci.draw_arc(center, radius, a0, a0 + TAU * clampf(progress, 0.0, 1.0), 56, Color(arc_color, 0.95), width + 1.2, true)
		ci.draw_arc(center, radius, a0, a0 + TAU * clampf(progress, 0.0, 1.0), 56, Color(arc_color, 0.22), width + 5.0, true)


## Capsule aux bouts arrondis (barre de vie, bouton) : contour fermé.
static func capsule(rect: Rect2, steps := 12) -> PackedVector2Array:
	var r := rect.size.y * 0.5
	var pts := PackedVector2Array()
	for i in steps + 1:
		var a := -PI * 0.5 + PI * float(i) / steps
		pts.append(Vector2(rect.end.x - r, rect.position.y + r) + Vector2.from_angle(a) * r)
	for i in steps + 1:
		var a := PI * 0.5 + PI * float(i) / steps
		pts.append(Vector2(rect.position.x + r, rect.position.y + r) + Vector2.from_angle(a) * r)
	pts.append(pts[0])
	return pts


## Adaptateur de tracé sur un RID de canvas (StyleBox, qui n'a pas de `draw_*`) : mêmes noms de méthodes qu'un
## CanvasItem pour que les helpers ci-dessus servent aux deux. Seules les opérations utilisées ici sont couvertes.
class Rid extends RefCounted:
	var rid: RID

	func _init(r: RID) -> void:
		rid = r

	func draw_circle(pos: Vector2, radius: float, color: Color, _filled := true, _width := -1.0, _antialiased := false) -> void:
		RenderingServer.canvas_item_add_circle(rid, pos, radius, color)

	func draw_polyline(points: PackedVector2Array, color: Color, width := -1.0, antialiased := false) -> void:
		RenderingServer.canvas_item_add_polyline(rid, points, [color], width, antialiased)

	func draw_polyline_colors(points: PackedVector2Array, colors: PackedColorArray, width := -1.0, antialiased := false) -> void:
		RenderingServer.canvas_item_add_polyline(rid, points, colors, width, antialiased)

	func draw_colored_polygon(points: PackedVector2Array, color: Color) -> void:
		RenderingServer.canvas_item_add_polygon(rid, points, [color])

	func draw_polygon(points: PackedVector2Array, colors: PackedColorArray) -> void:
		RenderingServer.canvas_item_add_polygon(rid, points, colors)

	func draw_arc(center: Vector2, radius: float, start_angle: float, end_angle: float, point_count: int, color: Color, width := -1.0, antialiased := false) -> void:
		var pts := PackedVector2Array()
		for i in point_count + 1:
			pts.append(center + Vector2.from_angle(lerpf(start_angle, end_angle, float(i) / point_count)) * radius)
		RenderingServer.canvas_item_add_polyline(rid, pts, [color], width, antialiased)
