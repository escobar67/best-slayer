extends StyleBox
## Cadre vectoriel du style d'interface « Céleste + Faille » (choix de Juan David du 2026-11-23, guide
## `design/ux/style-interface.md`). Dessiné au trait, sans texture : net à toutes les échelles d'interface.
##   PILL   : bouton à liseré fin (menus) ; `chamfer` > 0 = coins coupés en biais plutôt qu'arrondis.
##   PANEL  : panneau sombre translucide, liseré fin, coins arrondis ou coupés (`chamfer`).
##   Ornements (`ornament_style`) : RIFT = fine fêlure cyan au coin (motif du jeu, par défaut) ; STAR = arc et étoile
##   de la planche Céleste (gardé pour les rares éléments « astraux »). Juan David, 2026-11-23 : la planche Céleste est
##   une inspiration, « le thème vraiment trop céleste ne correspond pas forcément au jeu » : pas d'étoiles partout.
##   SHARD  : éclat d'obsidienne aux bords irréguliers parcouru de fêlures cyan (HUD de combat, style Faille).
##   BAR    : fond de jauge (pilule sombre à liseré).
## Purement visuel. Le hasard des bords et des fêlures est un hachage de `seed` (même éclat à chaque image, aucun
## flux de hasard du jeu). Exemple :
##   var box := CelesteBox.pill(UiStyle.LINE)      # ou CelesteBox.new() puis réglages
##   button.add_theme_stylebox_override("normal", box)

enum Kind { PILL, PANEL, SHARD, BAR, STRIP }
enum Ornament { RIFT, STAR }

@export var kind := Kind.PILL
@export var fill_top := Color(0.05, 0.06, 0.08, 0.82)
@export var fill_bottom := Color(0.03, 0.035, 0.05, 0.82)
@export var border := Color(0.9, 0.86, 0.78, 0.85)
@export var border_width := 1.5
## Halo autour du liseré (survol, éléments actifs) ; alpha 0 = aucun
@export var glow := Color(0, 0, 0, 0)
@export var glow_size := 6.0
## Rayon des coins ; négatif = pilule (moitié de la hauteur)
@export var radius := -1.0
@export var ornament := false
@export var ornament_style := Ornament.RIFT
@export var ornament_color := Color(1.0, 0.97, 0.9, 0.95)
## Coins coupés en biais (px) ; 0 = coins arrondis selon `radius`
@export var chamfer := 0.0
## Éclat (SHARD) : profondeur des dents des bords, nombre de fêlures, couleur des fêlures
@export var jag := 5.0
@export var cracks := 3
@export var crack_color := Color(0.37, 0.89, 0.95, 0.9)
@export var seed := 1
## Bandeau (STRIP) ancré à gauche : plein dès le bord gauche, fondu seulement vers la droite ; un seul losange à gauche
## (entrées alignées à gauche de l'accueil, refonte AAA du 2026-12-10). `left_bar` > 0 : filet vertical à gauche (px).
@export var strip_left := false
@export var left_bar := 0.0
## Cadre sobre (refonte du 2026-12-14, « plus de kitsch ») : barre d'accent pleine posée sur un bord du cadre
## (0 aucun, 1 gauche, 2 haut, 3 bas), épaisseur `bar_width`, couleur `bar_color` ; reflet fin à l'intérieur du bord
## haut (`inner_light`, alpha du blanc) qui donne l'épaisseur du verre sans halo.
@export var bar_side := 0
@export var bar_width := 2.0
@export var bar_color := Color(0.92, 0.9, 0.85, 0.9)
@export var inner_light := 0.0

const CORNER_STEPS := 10


func _draw(to_canvas_item: RID, rect: Rect2) -> void:
	if rect.size.x < 2.0 or rect.size.y < 2.0:
		return
	match kind:
		Kind.SHARD:
			_draw_shard(to_canvas_item, rect)
		Kind.STRIP:
			_draw_strip(to_canvas_item, rect)
		_:
			_draw_rounded(to_canvas_item, rect)


# --- Pilule, panneau, jauge ---------------------------------------------------------------

func _draw_rounded(item: RID, rect: Rect2) -> void:
	var r := rect.size.y * 0.5 if radius < 0.0 else minf(radius, minf(rect.size.x, rect.size.y) * 0.5)
	var outline := chamfered_outline(rect, chamfer) if chamfer > 0.0 else rounded_outline(rect, r)
	if glow.a > 0.0 and glow_size > 0.0:
		for k in 4:
			var w := border_width + glow_size * (1.0 - k / 4.0) * 2.0
			RenderingServer.canvas_item_add_polyline(item, outline, [Color(glow, glow.a * (0.10 + 0.08 * k))], w, true)
	if fill_top.a > 0.0 or fill_bottom.a > 0.0:
		RenderingServer.canvas_item_add_polygon(item, outline.slice(0, outline.size() - 1),
			_gradient(outline.slice(0, outline.size() - 1), rect))
	if inner_light > 0.0 and rect.size.x > 2.0 * r + 4.0:
		var y := rect.position.y + maxf(border_width, 1.0) + 0.5
		RenderingServer.canvas_item_add_line(item, Vector2(rect.position.x + r + 1.0, y), Vector2(rect.end.x - r - 1.0, y),
			Color(1, 1, 1, inner_light), 1.0)
	if border.a > 0.0 and border_width > 0.0:
		RenderingServer.canvas_item_add_polyline(item, outline, [border], border_width, true)
	if bar_side > 0 and bar_color.a > 0.0:
		RenderingServer.canvas_item_add_rect(item, accent_bar_rect(rect, bar_side, bar_width), bar_color)
	if ornament:
		if ornament_style == Ornament.RIFT:
			_rift_ornament(item, rect)
		elif kind == Kind.PANEL:
			_panel_ornament(item, rect, r)
		else:
			_pill_ornament(item, rect, r)


## Rectangle de la barre d'accent sur le bord `side` (1 gauche, 2 haut, 3 bas) : collée au bord, sur toute sa longueur.
static func accent_bar_rect(rect: Rect2, side: int, width: float) -> Rect2:
	match side:
		1:
			return Rect2(rect.position, Vector2(width, rect.size.y))
		2:
			return Rect2(rect.position, Vector2(rect.size.x, width))
		3:
			return Rect2(Vector2(rect.position.x, rect.end.y - width), Vector2(rect.size.x, width))
	return Rect2()


## Contour fermé d'un rectangle aux coins arrondis (dernier point = premier). Statique pour les tests.
static func rounded_outline(rect: Rect2, r: float) -> PackedVector2Array:
	var pts := PackedVector2Array()
	r = maxf(r, 0.0)
	var corners := [
		[rect.position + Vector2(rect.size.x - r, r), -PI * 0.5],
		[rect.position + Vector2(rect.size.x - r, rect.size.y - r), 0.0],
		[rect.position + Vector2(r, rect.size.y - r), PI * 0.5],
		[rect.position + Vector2(r, r), PI],
	]
	for c: Array in corners:
		for i in CORNER_STEPS + 1:
			var a := float(c[1]) + PI * 0.5 * float(i) / CORNER_STEPS
			pts.append((c[0] as Vector2) + Vector2.from_angle(a) * r)
	pts.append(pts[0])
	return pts


## Contour fermé aux quatre coins coupés en biais (coin haut gauche et bas droit un peu plus coupés : silhouette
## d'éclat taillé plutôt que de bouton d'application). Statique pour les tests.
static func chamfered_outline(rect: Rect2, cut: float) -> PackedVector2Array:
	cut = minf(cut, minf(rect.size.x, rect.size.y) * 0.45)
	var big := minf(cut * 1.6, minf(rect.size.x, rect.size.y) * 0.45)
	var p := rect.position
	var e := rect.end
	return PackedVector2Array([p + Vector2(big, 0), Vector2(e.x - cut, p.y), Vector2(e.x, p.y + cut), Vector2(e.x, e.y - big),
		Vector2(e.x - big, e.y), Vector2(p.x + cut, e.y), Vector2(p.x, e.y - cut), p + Vector2(0, big), p + Vector2(big, 0)])


## Fine fêlure cyan qui part du coin haut gauche le long du bord, avec une courte branche (motif de la Faille).
func _rift_ornament(item: RID, rect: Rect2) -> void:
	# Lumière qui accroche le liseré du haut juste après le coin coupé (rappel discret de la Faille, retour du
	# 2026-11-23 « pas trop céleste ») : un trait droit, plus vif au départ, qui s'éteint.
	var c := Color(glow if glow.a > 0.0 else ornament_color)
	var o := rect.position
	var x0 := chamfer * 1.6 + 2.0
	var len := clampf(rect.size.x * 0.22, 18.0, 90.0)
	var line := PackedVector2Array([o + Vector2(x0, 0.8), o + Vector2(x0 + len, 0.8)])
	var fade := PackedColorArray([Color(c, c.a * 0.25), Color(c, 0.0)])
	RenderingServer.canvas_item_add_polyline(item, line, fade, 4.0, true)
	RenderingServer.canvas_item_add_polyline(item, line, PackedColorArray([Color(c, c.a * 0.95), Color(c, 0.0)]), 1.4, true)


func _gradient(points: PackedVector2Array, rect: Rect2) -> PackedColorArray:
	var colors := PackedColorArray()
	for p in points:
		colors.append(fill_top.lerp(fill_bottom, clampf((p.y - rect.position.y) / rect.size.y, 0.0, 1.0)))
	return colors


## Arc fin qui part du bout gauche et rejoint le liseré du haut, avec une étoile et un point (planche Céleste).
func _pill_ornament(item: RID, rect: Rect2, r: float) -> void:
	var a := rect.position + Vector2(r * 0.42, rect.size.y * 0.66)
	var ctrl := rect.position + Vector2(r * 0.5, rect.size.y * 0.05)
	var b := rect.position + Vector2(r * 2.6, 0.0)
	var curve := _bezier(a, ctrl, b, 16)
	RenderingServer.canvas_item_add_polyline(item, curve, [Color(ornament_color, ornament_color.a * 0.75)], 1.2, true)
	_star(item, rect.position + Vector2(r * 1.35, 0.0), maxf(rect.size.y * 0.17, 5.0), ornament_color)
	RenderingServer.canvas_item_add_circle(item, curve[5], 1.6, ornament_color)


## Deux arcs concentriques dans le coin haut gauche, une étoile sur le liseré du haut et deux points.
func _panel_ornament(item: RID, rect: Rect2, r: float) -> void:
	var o := rect.position
	var span := clampf(minf(rect.size.x, rect.size.y) * 0.16, 18.0, 46.0)
	var outer := _bezier(o + Vector2(2.0, span * 1.25), o + Vector2(2.0, 2.0), o + Vector2(span * 1.6, 1.0), 18)
	var inner := _bezier(o + Vector2(span * 0.22, span), o + Vector2(span * 0.25, span * 0.2), o + Vector2(span * 1.25, span * 0.12), 18)
	RenderingServer.canvas_item_add_polyline(item, outer, [Color(ornament_color, ornament_color.a * 0.55)], 1.2, true)
	RenderingServer.canvas_item_add_polyline(item, inner, [Color(glow if glow.a > 0.0 else ornament_color, 0.6)], 1.0, true)
	_star(item, o + Vector2(span * 0.62, 1.0), clampf(span * 0.2, 6.0, 13.0), ornament_color)
	RenderingServer.canvas_item_add_circle(item, inner[11], 1.8, Color(0.55, 0.95, 1.0, 0.9))
	RenderingServer.canvas_item_add_circle(item, outer[4], 1.4, ornament_color)


## Étoile à quatre branches avec un petit halo (scintillement de constellation).
static func _star(item: RID, at: Vector2, size: float, color: Color) -> void:
	RenderingServer.canvas_item_add_circle(item, at, size * 0.55, Color(color, color.a * 0.12))
	RenderingServer.canvas_item_add_circle(item, at, size * 0.28, Color(color, color.a * 0.25))
	var pts := PackedVector2Array()
	for i in 8:
		var ang := -PI * 0.5 + i * PI * 0.25
		pts.append(at + Vector2.from_angle(ang) * (size if i % 2 == 0 else size * 0.16))
	RenderingServer.canvas_item_add_polygon(item, pts, [color])


static func _bezier(a: Vector2, c: Vector2, b: Vector2, steps: int) -> PackedVector2Array:
	var pts := PackedVector2Array()
	for i in steps + 1:
		var t := float(i) / steps
		pts.append(a.lerp(c, t).lerp(c.lerp(b, t), t))
	return pts


# --- Bandeau d'entrée de menu ----------------------------------------------------------------

## Profil d'opacité le long du bandeau : 0 aux bouts, plein entre 22 % et 78 % de la largeur.
static func strip_alpha(t: float) -> float:
	return clampf(minf(t, 1.0 - t) / 0.22, 0.0, 1.0)


## Profil d'un bandeau ancré à gauche : plein jusqu'à 45 % de la largeur, puis fondu jusqu'à 0 au bord droit.
static func strip_alpha_left(t: float) -> float:
	return clampf((1.0 - t) / 0.55, 0.0, 1.0)


func _strip_a(t: float) -> float:
	return strip_alpha_left(t) if strip_left else strip_alpha(t)


func _draw_strip(item: RID, rect: Rect2) -> void:
	if fill_top.a <= 0.0 and border.a <= 0.0:
		return
	var steps := 12
	var top := PackedVector2Array()
	var bottom := PackedVector2Array()
	var line_colors := PackedColorArray()
	for i in steps + 1:
		var t := float(i) / steps
		var x := rect.position.x + rect.size.x * t
		top.append(Vector2(x, rect.position.y))
		bottom.append(Vector2(x, rect.end.y))
		line_colors.append(Color(border, border.a * _strip_a(t)))
	for i in steps:
		var a0 := _strip_a(float(i) / steps)
		var a1 := _strip_a(float(i + 1) / steps)
		var quad := PackedVector2Array([top[i], top[i + 1], bottom[i + 1], bottom[i]])
		var dark := Color(fill_top.r * 0.4, fill_top.g * 0.4, fill_top.b * 0.4, fill_top.a)
		RenderingServer.canvas_item_add_polygon(item, quad, PackedColorArray([Color(fill_top, fill_top.a * a0),
			Color(fill_top, fill_top.a * a1), Color(dark, dark.a * a1), Color(dark, dark.a * a0)]))
	RenderingServer.canvas_item_add_polyline(item, top, line_colors, 1.0, true)
	RenderingServer.canvas_item_add_polyline(item, bottom, line_colors, 1.0, true)
	if left_bar > 0.0:
		RenderingServer.canvas_item_add_rect(item, Rect2(rect.position, Vector2(left_bar, rect.size.y)), border)
	if ornament:
		var cy := rect.get_center().y
		var xs: Array = [rect.position.x + 16.0] if strip_left else \
			[rect.position.x + rect.size.x * 0.16, rect.end.x - rect.size.x * 0.16]
		for x in xs:
			var r := 4.5
			RenderingServer.canvas_item_add_polygon(item, PackedVector2Array([Vector2(x, cy - r), Vector2(x + r, cy),
				Vector2(x, cy + r), Vector2(x - r, cy)]), PackedColorArray([ornament_color]))


# --- Éclat d'obsidienne (HUD de combat) ---------------------------------------------------

func _draw_shard(item: RID, rect: Rect2) -> void:
	var outline := shard_outline(rect, jag, seed)
	var poly := outline.slice(0, outline.size() - 1)
	if glow.a > 0.0:
		for k in 3:
			RenderingServer.canvas_item_add_polyline(item, outline, [Color(glow, glow.a * (0.1 + 0.08 * k))],
				border_width + (3 - k) * 3.0, true)
	RenderingServer.canvas_item_add_polygon(item, poly, _gradient(poly, rect))
	# Biseau : même découpe un peu en retrait, plus claire en haut (épaisseur du verre d'obsidienne)
	var inner := shard_outline(rect.grow(-3.0), jag * 0.6, seed)
	var bevel := PackedColorArray()
	for p in inner:
		bevel.append(Color(1, 1, 1, lerpf(0.13, 0.02, clampf((p.y - rect.position.y) / rect.size.y, 0.0, 1.0))))
	RenderingServer.canvas_item_add_polyline(item, inner, bevel, 1.0, true)
	RenderingServer.canvas_item_add_polyline(item, outline, [border], border_width, true)
	# Fêlures cyan : courtes, partent du bord vers l'intérieur sans traverser la plaque
	var reach := minf(rect.size.x, rect.size.y) * 0.32
	for k in cracks:
		var start := poly[int(_hash(seed * 31 + k * 7) * poly.size()) % poly.size()]
		var dir := (rect.get_center() - start).normalized().rotated((_hash(seed + k * 13) - 0.5) * 0.8)
		var line := PackedVector2Array([start])
		var p := start
		for step in 3:
			dir = dir.rotated((_hash(seed * 5 + k * 11 + step) - 0.5) * 1.2)
			p += dir * reach / 3.0 * (1.0 - step * 0.2)
			line.append(p)
		_glow_line(item, line, crack_color, 1.1)
		# petite branche
		var fork := line[1] + dir.rotated(0.9 * (1.0 if _hash(seed + k) > 0.5 else -1.0)) * reach * 0.3
		_glow_line(item, PackedVector2Array([line[1], fork]), Color(crack_color, crack_color.a * 0.7), 0.9)
	# Filet cyan discret posé à l'intérieur du bas de la plaque (rappel de la Faille, sans dépasser du contour)
	if crack_color.a > 0.0:
		var y := rect.end.y - 3.0
		var x0 := rect.position.x + rect.size.x * lerpf(0.08, 0.5, _hash(seed + 3))
		var lit := PackedVector2Array([Vector2(x0, y), Vector2(x0 + minf(rect.size.x * 0.28, 120.0), y)])
		_glow_line(item, lit, Color(crack_color, crack_color.a * 0.55), 1.0)


func _glow_line(item: RID, line: PackedVector2Array, color: Color, width: float) -> void:
	RenderingServer.canvas_item_add_polyline(item, line, [Color(color, color.a * 0.18)], width + 4.0, true)
	RenderingServer.canvas_item_add_polyline(item, line, [Color(color, color.a * 0.35)], width + 1.5, true)
	RenderingServer.canvas_item_add_polyline(item, line, [color], width, true)


## Contour fermé d'un éclat : rectangle aux coins coupés irrégulièrement, bords ébréchés, une ou deux pointes qui
## dépassent comme des éclats de verre. Déterministe pour un même `seed` et une même taille. Statique pour les tests.
static func shard_outline(rect: Rect2, depth: float, seed_value: int) -> PackedVector2Array:
	var cut := clampf(minf(rect.size.x, rect.size.y) * 0.3, 4.0, 22.0)
	var corners := [
		rect.position + Vector2(cut * (0.5 + 0.8 * _hash(seed_value + 1)), 0.0),
		rect.position + Vector2(rect.size.x - cut * (0.5 + 0.8 * _hash(seed_value + 2)), 0.0),
		rect.position + Vector2(rect.size.x, cut * (0.5 + 0.8 * _hash(seed_value + 3))),
		rect.position + Vector2(rect.size.x, rect.size.y - cut * (0.5 + 0.8 * _hash(seed_value + 4))),
		rect.position + Vector2(rect.size.x - cut * (0.5 + 0.8 * _hash(seed_value + 5)), rect.size.y),
		rect.position + Vector2(cut * (0.5 + 0.8 * _hash(seed_value + 6)), rect.size.y),
		rect.position + Vector2(0.0, rect.size.y - cut * (0.5 + 0.8 * _hash(seed_value + 7))),
		rect.position + Vector2(0.0, cut * (0.5 + 0.8 * _hash(seed_value + 8))),
	]
	var spikes := [int(_hash(seed_value * 7) * 8.0), int(_hash(seed_value * 13 + 5) * 8.0)]
	var pts := PackedVector2Array()
	var center := rect.get_center()
	for i in corners.size():
		var a: Vector2 = corners[i]
		var b: Vector2 = corners[(i + 1) % corners.size()]
		var steps := maxi(int(a.distance_to(b) / 14.0), 1)
		var normal := (b - a).orthogonal().normalized()   # vers l'extérieur (contour dans le sens horaire)
		if normal.dot(a - center) < 0.0:
			normal = -normal
		# Points du pan triés le long de l'arête : pas ébréchés, puis la pointe d'éclat insérée à sa place (sinon le
		# contour revenait en arrière et se recoupait, plaque « Éliminations » en 196×78, graine 37)
		var edge: Array = []
		var spike_from := 2.0
		var spike_to := -1.0
		var length := a.distance_to(b)
		if i in spikes and depth > 0.0 and length > 30.0:
			var mid_t := 0.35 + 0.3 * _hash(seed_value + i * 3)
			var w := clampf(length * 0.12, 5.0, 14.0)
			var along := (b - a) / length
			var mid := a.lerp(b, mid_t)
			spike_from = mid_t - w / length
			spike_to = mid_t + w / length
			edge.append([spike_from, mid - along * w])
			edge.append([mid_t + 0.3 * w / length, mid + normal * (depth * 0.9 + 2.5) + along * w * 0.3])
			edge.append([spike_to, mid + along * w])
		for st in steps:
			var t := float(st) / steps
			if t >= spike_from - 0.02 and t <= spike_to + 0.02:
				continue
			var p := a.lerp(b, t)
			if st > 0 and depth > 0.0:
				p -= normal * depth * (_hash(seed_value * 101 + i * 37 + st) - 0.25)
			edge.append([t, p])
		edge.sort_custom(func(x: Array, y: Array) -> bool: return float(x[0]) < float(y[0]))
		for e: Array in edge:
			pts.append(e[1])
	pts.append(pts[0])
	return pts


## Pseudo-hasard stable dans [0, 1[ (décor seulement).
static func _hash(n: int) -> float:
	return fposmod(sin(float(n) * 12.9898 + 4.1414) * 43758.5453, 1.0)
