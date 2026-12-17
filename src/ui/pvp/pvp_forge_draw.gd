extends RefCounted
## Trousse de dessin du HUD PvP (Débordement, HUD PvP v2 du 2026-12-17) : le style du HUD de combat v3 affiché sur le
## même écran, sans ornement propre au PvP (ni laiton, ni ogive, ni rivet). Plaques sobres à pans coupés (même coupe que
## les cadres `assets/ui/v3/`), biseau et cabochons des capacités, formes d'équipe (écusson = allié, losange =
## adversaire, GDD D6) et glyphes des envois, dessinés en vecteurs : nets à toute taille de HUD.
## Fonctions statiques qui dessinent dans le `_draw()` d'un `CanvasItem`. Aucune valeur de jeu.
##
##   func _draw() -> void:
##       Kit.plate(self, Rect2(0, 0, 300, 60), 10.0, pal)
##       Kit.glyph(self, "pack", Rect2(10, 10, 40, 40), pal["ink"])

const UiFonts := preload("res://src/core/ui_fonts.gd")
const SHADOW := Color(0, 0, 0, 0.85)
## Biseau des capacités du HUD de combat v3 : les cases du HUD PvP prennent le même.
const BEZEL := "res://assets/ui/v3/bezel.png"

## Filet des cabochons du HUD de combat v3.
const CAP_LINE := Color8(120, 98, 60)

static var _bezel_tex: Texture2D


## Palette lue dans `hud.json > pvp_hud` : {ink, iron, iron_light, iron_dark} en `Color`.
static func palette(cfg: Dictionary) -> Dictionary:
	return {
		"ink": Color(str(cfg.get("ink", "#ede6d6"))),
		"iron": Color(str(cfg.get("iron", "#2B2723"))),
		"iron_light": Color(str(cfg.get("iron_light", "#7A7064"))),
		"iron_dark": Color(str(cfg.get("iron_dark", "#0B0A09"))),
	}


## Texte avec ombre portée. `pos` = coin haut gauche de la ligne ; `width` > 0 : aligné dans cette largeur.
static func text(ci: CanvasItem, font: Font, pos: Vector2, s: String, px: int, color: Color,
		align := HORIZONTAL_ALIGNMENT_LEFT, width := -1.0) -> void:
	var base := pos + Vector2(0.0, font.get_ascent(px))
	ci.draw_string(font, base + Vector2(0.0, 2.0), s, align, width, px, Color(SHADOW, SHADOW.a * color.a))
	ci.draw_string(font, base, s, align, width, px, color)


static func text_width(font: Font, s: String, px: int) -> float:
	return font.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1.0, px).x


## Points d'un rectangle à pans coupés de `c` px.
static func chamfer(r: Rect2, c: float) -> PackedVector2Array:
	var a := r.position
	var b := r.end
	return PackedVector2Array([Vector2(a.x + c, a.y), Vector2(b.x - c, a.y), Vector2(b.x, a.y + c), Vector2(b.x, b.y - c),
		Vector2(b.x - c, b.y), Vector2(a.x + c, b.y), Vector2(a.x, b.y - c), Vector2(a.x, a.y + c)])


static func _closed(points: PackedVector2Array) -> PackedVector2Array:
	var out := points.duplicate()
	out.append(points[0])
	return out


## Plaque sobre à pans coupés (même coupe que les cadres v3 du HUD de combat) : fond sombre dégradé (plus clair en
## haut, jamais un aplat), filet fin. `line` : couleur du filet (froid de l'arène pour ce qui est choisi ou possible),
## sinon un filet d'encre très discret. Ni laiton, ni rivet.
static func plate(ci: CanvasItem, r: Rect2, c: float, pal: Dictionary, alpha := 1.0, line: Variant = null) -> void:
	var dark: Color = pal["iron_dark"]
	var pts := chamfer(r, c)
	var cols := PackedColorArray()
	for p: Vector2 in pts:
		var k := clampf((p.y - r.position.y) / maxf(r.size.y, 1.0), 0.0, 1.0)
		cols.append(Color((pal["iron"] as Color).lerp(dark, k), (0.78 + 0.12 * k) * alpha))
	ci.draw_polygon(pts, cols)
	if line is Color:
		ci.draw_polyline(_closed(pts), Color(line as Color, (line as Color).a * alpha), 2.0, true)
	else:
		ci.draw_polyline(_closed(pts), Color(pal["ink"] as Color, 0.16 * alpha), 1.0, true)


## Biseau de fer des capacités du HUD de combat (`assets/ui/v3/bezel.png`, même dessin que `hud_ability_icon.gd`) :
## fond sombre au milieu, biseau par-dessus. Renvoie le carré intérieur, où poser un glyphe.
static func bezel(ci: CanvasItem, r: Rect2, alpha := 1.0) -> Rect2:
	var inner := Rect2(r.position + r.size * 0.15, r.size * 0.7)
	ci.draw_rect(inner, Color(0.03, 0.035, 0.045, 0.92 * alpha))
	if _bezel_tex == null:
		_bezel_tex = load(BEZEL) as Texture2D
	if _bezel_tex != null:
		ci.draw_texture_rect(_bezel_tex, r, false, Color(1, 1, 1, alpha))
	return inner


## Secteur d'attente sur un carré (comme une recharge) : la part `ratio` (1 = tout le tour) reste voilée, depuis midi
## dans le sens des aiguilles ; le voile se vide quand l'attente finit.
static func sector(ci: CanvasItem, r: Rect2, ratio: float, color: Color) -> void:
	var k := clampf(ratio, 0.0, 1.0)
	if k <= 0.0:
		return
	var c := r.get_center()
	var radius := r.size.length() * 0.5
	var steps := maxi(int(48.0 * k), 2)
	var pts := PackedVector2Array([c])
	for i in steps + 1:
		var a := -PI * 0.5 + TAU * (1.0 - k) + TAU * k * float(i) / float(steps)
		var p := c + Vector2(cos(a), sin(a)) * radius
		pts.append(Vector2(clampf(p.x, r.position.x, r.end.x), clampf(p.y, r.position.y, r.end.y)))
	ci.draw_colored_polygon(pts, color)


## Écusson (allié) inscrit dans `r`.
static func shield_points(r: Rect2) -> PackedVector2Array:
	var p := r.position
	var s := r.size
	return PackedVector2Array([p + Vector2(0.08, 0.06) * s, p + Vector2(0.92, 0.06) * s, p + Vector2(0.92, 0.5) * s,
		p + Vector2(0.78, 0.78) * s, p + Vector2(0.5, 0.98) * s, p + Vector2(0.22, 0.78) * s, p + Vector2(0.08, 0.5) * s])


## Losange (adversaire) inscrit dans `r`.
static func lozenge_points(r: Rect2) -> PackedVector2Array:
	var c := r.get_center()
	return PackedVector2Array([Vector2(c.x, r.position.y), Vector2(r.end.x, c.y), Vector2(c.x, r.end.y),
		Vector2(r.position.x, c.y)])


## Forme d'équipe pleine, cernée de noir : `ally` vrai = écusson, faux = losange. La forme porte l'équipe, la couleur
## la renforce (lisible en daltonisme). `hollow` : forme évidée (contour seul), pour un héros à terre.
static func team_shape(ci: CanvasItem, ally: bool, r: Rect2, color: Color, hollow := false) -> void:
	var pts := shield_points(r) if ally else lozenge_points(r)
	if hollow:
		ci.draw_polyline(_closed(pts), Color(0, 0, 0, 0.9 * color.a), 4.0, true)
		ci.draw_polyline(_closed(pts), color, 2.0, true)
		return
	ci.draw_colored_polygon(pts, color)
	ci.draw_polyline(_closed(pts), Color(0, 0, 0, 0.9 * color.a), 2.0, true)
	if ally:
		# pal de l'écusson : une barre verticale sombre, pour qu'il ne se lise jamais comme un losange tronqué
		var c := r.get_center()
		ci.draw_line(Vector2(c.x, r.position.y + r.size.y * 0.14), Vector2(c.x, r.end.y - r.size.y * 0.12),
			Color(0, 0, 0, 0.55 * color.a), maxf(r.size.x * 0.12, 1.5))
	else:
		var inner := lozenge_points(r.grow(-r.size.x * 0.28))
		ci.draw_colored_polygon(inner, Color(0, 0, 0, 0.55 * color.a))


static func _poly(ci: CanvasItem, r: Rect2, pts: Array, color: Color) -> void:
	var out := PackedVector2Array()
	for p: Vector2 in pts:
		out.append(r.position + p * r.size)
	ci.draw_colored_polygon(out, color)


static func _line(ci: CanvasItem, r: Rect2, a: Vector2, b: Vector2, color: Color, w := 0.06) -> void:
	ci.draw_line(r.position + a * r.size, r.position + b * r.size, color, maxf(w * r.size.x, 1.5), true)


static func _ring(ci: CanvasItem, r: Rect2, c: Vector2, radius: float, color: Color, w := 0.06, from := 0.0, to := TAU) -> void:
	ci.draw_arc(r.position + c * r.size, radius * r.size.x, from, to, 24, color, maxf(w * r.size.x, 1.5), true)


static func _disc(ci: CanvasItem, r: Rect2, c: Vector2, radius: float, color: Color) -> void:
	ci.draw_circle(r.position + c * r.size, radius * r.size.x, color)


## Glyphe de fer `id` dans le carré `r` : envois (pack, barrage, petards, wall, champion, gift, curse_fog, curse_heavy,
## miniboss), Rancune (caltrop : la chausse-trape qu'on jette sous les pas de l'adversaire), Brèche (herse, herse_open),
## affixes (rapide, blinde, incendiaire, instable), lock (cadenas). Glyphe inconnu : un losange.
static func glyph(ci: CanvasItem, id: String, r: Rect2, color: Color) -> void:
	var dark := Color(0, 0, 0, 0.6 * color.a)
	match id:
		"pack":   # Meute : trois coups de griffe
			for i in 3:
				var x := 0.2 + 0.24 * float(i)
				_poly(ci, r, [Vector2(x + 0.1, 0.1), Vector2(x + 0.2, 0.16), Vector2(x - 0.02, 0.92), Vector2(x - 0.08, 0.86)], color)
		"barrage":   # Tir de barrage : trois carreaux en vol
			for i in 3:
				var o := Vector2(0.0, 0.26 * float(i))
				_line(ci, r, Vector2(0.12, 0.34) + o, Vector2(0.74, 0.16) + o, color, 0.07)
				_poly(ci, r, [Vector2(0.92, 0.11) + o, Vector2(0.68, 0.06) + o, Vector2(0.74, 0.28) + o], color)
		"petards":   # Pétard : bombe ronde et sa mèche
			_disc(ci, r, Vector2(0.44, 0.6), 0.32, color)
			_disc(ci, r, Vector2(0.34, 0.5), 0.08, dark)
			_poly(ci, r, [Vector2(0.52, 0.24), Vector2(0.7, 0.3), Vector2(0.64, 0.42), Vector2(0.48, 0.36)], color)
			_ring(ci, r, Vector2(0.84, 0.32), 0.2, color, 0.06, PI, PI * 1.5)
			_poly(ci, r, [Vector2(0.84, 0.02), Vector2(0.9, 0.1), Vector2(0.98, 0.12), Vector2(0.9, 0.16), Vector2(0.84, 0.24),
				Vector2(0.8, 0.16), Vector2(0.72, 0.12), Vector2(0.8, 0.1)], color)
		"wall":   # Mur : pan de rempart crénelé
			_poly(ci, r, [Vector2(0.08, 0.92), Vector2(0.08, 0.2), Vector2(0.26, 0.2), Vector2(0.26, 0.36), Vector2(0.41, 0.36),
				Vector2(0.41, 0.2), Vector2(0.59, 0.2), Vector2(0.59, 0.36), Vector2(0.74, 0.36), Vector2(0.74, 0.2),
				Vector2(0.92, 0.2), Vector2(0.92, 0.92)], color)
			_line(ci, r, Vector2(0.08, 0.56), Vector2(0.92, 0.56), dark, 0.035)
			_line(ci, r, Vector2(0.08, 0.74), Vector2(0.92, 0.74), dark, 0.035)
			_line(ci, r, Vector2(0.5, 0.56), Vector2(0.5, 0.74), dark, 0.035)
			_line(ci, r, Vector2(0.3, 0.74), Vector2(0.3, 0.92), dark, 0.035)
			_line(ci, r, Vector2(0.7, 0.74), Vector2(0.7, 0.92), dark, 0.035)
		"miniboss":   # Mini-boss (lot 8) : crâne cornu fendu, jamais la couronne du Champion (deux envois, deux formes)
			_poly(ci, r, [Vector2(0.22, 0.36), Vector2(0.02, 0.06), Vector2(0.3, 0.2)], color)
			_poly(ci, r, [Vector2(0.78, 0.36), Vector2(0.98, 0.06), Vector2(0.7, 0.2)], color)
			_disc(ci, r, Vector2(0.5, 0.44), 0.32, color)
			_poly(ci, r, [Vector2(0.28, 0.6), Vector2(0.72, 0.6), Vector2(0.66, 0.94), Vector2(0.34, 0.94)], color)
			_poly(ci, r, [Vector2(0.26, 0.42), Vector2(0.46, 0.46), Vector2(0.42, 0.6), Vector2(0.3, 0.56)], dark)
			_poly(ci, r, [Vector2(0.74, 0.42), Vector2(0.54, 0.46), Vector2(0.58, 0.6), Vector2(0.7, 0.56)], dark)
			_line(ci, r, Vector2(0.42, 0.8), Vector2(0.42, 0.94), dark, 0.04)
			_line(ci, r, Vector2(0.58, 0.8), Vector2(0.58, 0.94), dark, 0.04)
			_line(ci, r, Vector2(0.5, 0.12), Vector2(0.56, 0.24), dark, 0.035)   # la fissure du Fissureur
			_line(ci, r, Vector2(0.56, 0.24), Vector2(0.48, 0.34), dark, 0.035)
		"champion":   # Champion : couronne de fer
			_poly(ci, r, [Vector2(0.1, 0.78), Vector2(0.06, 0.28), Vector2(0.3, 0.52), Vector2(0.5, 0.14), Vector2(0.7, 0.52),
				Vector2(0.94, 0.28), Vector2(0.9, 0.78)], color)
			_poly(ci, r, [Vector2(0.1, 0.84), Vector2(0.9, 0.84), Vector2(0.9, 0.94), Vector2(0.1, 0.94)], color)
			_poly(ci, r, [Vector2(0.5, 0.52), Vector2(0.58, 0.64), Vector2(0.5, 0.76), Vector2(0.42, 0.64)], dark)
		"gift":   # Cadeau empoisonné : caisse, ruban, nœud
			_poly(ci, r, [Vector2(0.12, 0.44), Vector2(0.88, 0.44), Vector2(0.88, 0.94), Vector2(0.12, 0.94)], color)
			_poly(ci, r, [Vector2(0.06, 0.28), Vector2(0.94, 0.28), Vector2(0.94, 0.42), Vector2(0.06, 0.42)], color)
			_line(ci, r, Vector2(0.5, 0.28), Vector2(0.5, 0.94), dark, 0.1)
			_poly(ci, r, [Vector2(0.5, 0.28), Vector2(0.22, 0.04), Vector2(0.2, 0.26)], color)
			_poly(ci, r, [Vector2(0.5, 0.28), Vector2(0.78, 0.04), Vector2(0.8, 0.26)], color)
			_disc(ci, r, Vector2(0.36, 0.66), 0.045, dark)
			_disc(ci, r, Vector2(0.64, 0.66), 0.045, dark)
		"curse_fog":   # Brouillard : croissant de lune voilé
			_disc(ci, r, Vector2(0.5, 0.36), 0.3, color)
			_disc(ci, r, Vector2(0.62, 0.28), 0.25, Color(0.04, 0.04, 0.04, color.a))
			for i in 3:
				var y := 0.66 + 0.13 * float(i)
				_line(ci, r, Vector2(0.1 + 0.08 * float(i), y), Vector2(0.9 - 0.1 * float(2 - i), y), color, 0.06)
		"curse_heavy":   # Chair lourde : poids de fonte à anse ouverte, flèche vers le bas (jamais un « 8 »)
			_ring(ci, r, Vector2(0.5, 0.3), 0.17, color, 0.08, PI, TAU)
			_poly(ci, r, [Vector2(0.24, 0.3), Vector2(0.76, 0.3), Vector2(0.94, 0.94), Vector2(0.06, 0.94)], color)
			_poly(ci, r, [Vector2(0.44, 0.44), Vector2(0.56, 0.44), Vector2(0.56, 0.64), Vector2(0.68, 0.64), Vector2(0.5, 0.84),
				Vector2(0.32, 0.64), Vector2(0.44, 0.64)], dark)
		"caltrop":   # Rancune : chausse-trape à quatre pointes
			for i in 3:
				var a := -PI / 2.0 + TAU * float(i) / 3.0
				var tip := Vector2(0.5, 0.56) + Vector2(cos(a), sin(a)) * 0.46
				var n := Vector2(-sin(a), cos(a)) * 0.1
				_poly(ci, r, [tip, Vector2(0.5, 0.56) + n, Vector2(0.5, 0.56) - n], color)
			_disc(ci, r, Vector2(0.5, 0.56), 0.13, color)
			_disc(ci, r, Vector2(0.5, 0.56), 0.05, dark)
		"herse", "herse_open":   # Brèche : herse baissée, ou levée (passage ouvert)
			var open := id == "herse_open"
			_ring(ci, r, Vector2(0.5, 0.46), 0.4, color, 0.08, PI, TAU)
			_line(ci, r, Vector2(0.1, 0.46), Vector2(0.1, 0.96), color, 0.08)
			_line(ci, r, Vector2(0.9, 0.46), Vector2(0.9, 0.96), color, 0.08)
			var bottom := 0.44 if open else 0.9
			for i in 3:
				var x := 0.3 + 0.2 * float(i)
				_line(ci, r, Vector2(x, 0.14 if i == 1 else 0.2), Vector2(x, bottom), color, 0.06)
				_poly(ci, r, [Vector2(x - 0.06, bottom), Vector2(x + 0.06, bottom), Vector2(x, bottom + 0.1)], color)
			if not open:
				_line(ci, r, Vector2(0.14, 0.5), Vector2(0.86, 0.5), color, 0.05)
				_line(ci, r, Vector2(0.14, 0.72), Vector2(0.86, 0.72), color, 0.05)
		"rapide":   # double chevron
			for i in 2:
				var x := 0.14 + 0.34 * float(i)
				_poly(ci, r, [Vector2(x, 0.14), Vector2(x + 0.18, 0.14), Vector2(x + 0.46, 0.5), Vector2(x + 0.18, 0.86),
					Vector2(x, 0.86), Vector2(x + 0.28, 0.5)], color)
		"blinde":   # plaque rivetée
			_poly(ci, r, [Vector2(0.14, 0.14), Vector2(0.86, 0.14), Vector2(0.86, 0.86), Vector2(0.14, 0.86)], color)
			for p: Vector2 in [Vector2(0.28, 0.28), Vector2(0.72, 0.28), Vector2(0.28, 0.72), Vector2(0.72, 0.72)]:
				_disc(ci, r, p, 0.06, dark)
		"incendiaire":   # goutte de flamme
			_poly(ci, r, [Vector2(0.5, 0.04), Vector2(0.78, 0.46), Vector2(0.8, 0.68), Vector2(0.66, 0.9), Vector2(0.5, 0.96),
				Vector2(0.34, 0.9), Vector2(0.2, 0.68), Vector2(0.26, 0.46), Vector2(0.38, 0.5)], color)
			_poly(ci, r, [Vector2(0.5, 0.56), Vector2(0.6, 0.74), Vector2(0.5, 0.88), Vector2(0.4, 0.74)], dark)
		"instable":   # éclat brisé
			_poly(ci, r, [Vector2(0.58, 0.04), Vector2(0.22, 0.54), Vector2(0.46, 0.54), Vector2(0.36, 0.96), Vector2(0.8, 0.4),
				Vector2(0.54, 0.4)], color)
		"lock":   # cadenas
			_ring(ci, r, Vector2(0.5, 0.4), 0.2, color, 0.09, PI, TAU)
			_poly(ci, r, [Vector2(0.2, 0.42), Vector2(0.8, 0.42), Vector2(0.8, 0.92), Vector2(0.2, 0.92)], color)
			_disc(ci, r, Vector2(0.5, 0.64), 0.07, dark)
		_:
			ci.draw_colored_polygon(lozenge_points(r.grow(-r.size.x * 0.2)), color)


## Filet horizontal fondu aux deux bouts (comme le filet sous la vague du HUD de combat), sans ornement.
static func rule(ci: CanvasItem, center: Vector2, half: float, color: Color, width := 1.0) -> void:
	var steps := 8
	for i in steps:
		var t0 := float(i) / float(steps)
		var t1 := float(i + 1) / float(steps)
		var a := color.a * (1.0 - absf((t0 + t1) - 1.0))
		ci.draw_line(Vector2(center.x - half + 2.0 * half * t0, center.y), Vector2(center.x - half + 2.0 * half * t1, center.y),
			Color(color, a), width)


## Cabochon de touche, le même que sous les capacités du HUD de combat v3 (`hud_ability_icon.gd > _ready_forged`) :
## fond sombre, filet bronze fin, coins arrondis, police technique. `pos` = coin haut gauche ; renvoie la largeur.
## `line` : filet plus épais à cette couleur (froid de l'arène quand l'action est possible : la forme change aussi).
static func keycap(ci: CanvasItem, pos: Vector2, label: String, px: int, pal: Dictionary, alpha := 1.0, line: Variant = null) -> float:
	var font := UiFonts.celeste_tech()
	var w := keycap_width(label, px)
	var h := keycap_height(px)
	var box := StyleBoxFlat.new()
	box.bg_color = Color(0.05, 0.045, 0.04, 0.92 * alpha)
	box.border_color = Color(line as Color, alpha) if line is Color else Color(CAP_LINE, alpha)
	box.set_border_width_all(2 if line is Color else 1)
	box.set_corner_radius_all(3)
	ci.draw_style_box(box, Rect2(pos, Vector2(w, h)))
	text(ci, font, pos + Vector2(0.0, (h - float(px) * 1.26) * 0.5), label, px, Color(pal["ink"] as Color, alpha),
		HORIZONTAL_ALIGNMENT_CENTER, w)
	return w


## Largeur d'un cabochon pour `label` à `px`.
static func keycap_width(label: String, px: int) -> float:
	return maxf(text_width(UiFonts.celeste_tech(), label, px) + 16.0, float(px) * 1.6)


## Hauteur d'un cabochon à `px` (26 px pour 18 px : celle du HUD de combat).
static func keycap_height(px: int) -> float:
	return float(px) * 1.45


## Texte réparti AU MOT sur plusieurs lignes d'au plus `width` px (un mot plus long que la ligne reste entier).
## Exemple : wrap_words(font, "Défendez votre Foreuse", 26, 200.0) → ["Défendez votre", "Foreuse"].
static func wrap_words(font: Font, s: String, px: int, width: float) -> PackedStringArray:
	var out := PackedStringArray()
	var line := ""
	for w: String in s.split(" ", false):
		var next := w if line == "" else line + " " + w
		if line != "" and text_width(font, next, px) > width:
			out.append(line)
			line = w
		else:
			line = next
	if line != "":
		out.append(line)
	return out


## Texte coupé AU MOT pour tenir dans `width` px, suivi de « … » s'il a été coupé.
static func fit_words(font: Font, s: String, px: int, width: float) -> String:
	if text_width(font, s, px) <= width:
		return s
	var dots := String.chr(0x2026)
	var words := s.split(" ")
	var out := ""
	for w: String in words:
		var next := w if out == "" else out + " " + w
		if text_width(font, next + " " + dots, px) > width:
			break
		out = next
	return (out.rstrip(" :,.") + " " + dots) if out != "" else dots
