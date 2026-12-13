extends RefCounted
## Pièces graphiques de l'écran de fin refait (2026-12-10, maquette `ecran-victoire/maquette-victoire-v1.png`) :
## libellés, titres de section espacés soulignés d'un filet, tuiles du bilan, losange d'objectif, touches des boutons,
## filet du titre. Construction seule (aucune logique de jeu). Couleurs : or des récompenses (bible), encre et textes
## du thème. Exemple : `var h := Parts.section(parent, tr("end.section_summary"))`

const UiTheme := preload("res://src/ui/ui_theme.gd")

## Or atténué des intitulés (laiton), or vif des récompenses, fond des tuiles.
const BRASS := Color8(201, 178, 122)
const GOLD_LIGHT := Color8(255, 224, 138)
const TILE_TOP := Color(0.08, 0.10, 0.13, 0.86)
const TILE_BORDER := Color(0.86, 0.89, 0.92, 0.14)


## Police de titre espacée (lettres écartées de `spacing` px), pour les accroches et les titres de section.
static func spaced_font(spacing: int, base: Font = null) -> Font:
	var f := FontVariation.new()
	f.base_font = base if base != null else UiTheme.title_font()
	f.spacing_glyph = spacing
	return f


## Libellé sans contour épais (le fond est sombre), ombre portée douce.
static func label(parent: Node, size: int, color: Color, font: Font = null) -> Label:
	var l := Label.new()
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85))
	l.add_theme_constant_override("outline_size", 3)
	l.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.55))
	l.add_theme_constant_override("shadow_offset_y", 2)
	if font != null:
		l.add_theme_font_override("font", font)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(l)
	return l


## Titre de section : « B I L A N » en laiton, suivi d'un filet qui s'efface vers la droite.
static func section(parent: Node, text: String) -> HBoxContainer:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 16)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(row)
	var l := label(row, 22, BRASS, spaced_font(7))
	l.text = text.to_upper()
	var line := FadeLine.new()
	line.color = Color(BRASS, 0.6)
	line.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	line.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	line.custom_minimum_size = Vector2(0, 2)
	row.add_child(line)
	return row


## Fond d'une tuile : encre translucide, trait d'accent (or) à gauche.
static func tile_box(accent: Color = UiTheme.GOLD, pad := 18) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = TILE_TOP
	sb.border_color = Color(accent, 0.8)
	sb.border_width_left = 3
	sb.set_corner_radius_all(4)
	sb.content_margin_left = pad
	sb.content_margin_right = pad
	sb.content_margin_top = 12
	sb.content_margin_bottom = 12
	return sb


## Touche d'un bouton : rond « A » (manette) ou cartouche « ENTRÉE » (clavier), clair sur fond sombre.
static func keycap(text: String, round: bool) -> PanelContainer:
	var p := PanelContainer.new()
	p.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var sb := StyleBoxFlat.new()
	sb.bg_color = UiTheme.TEXT
	sb.set_corner_radius_all(17 if round else 6)
	sb.content_margin_left = 10 if round else 8
	sb.content_margin_right = 10 if round else 8
	sb.content_margin_top = 3
	sb.content_margin_bottom = 3
	p.add_theme_stylebox_override("panel", sb)
	var l := Label.new()
	l.text = text
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.add_theme_font_size_override("font_size", 18 if round else 15)
	l.add_theme_color_override("font_color", Color(0.04, 0.05, 0.07))
	l.add_theme_constant_override("outline_size", 0)
	l.add_theme_constant_override("shadow_offset_y", 0)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	p.add_child(l)
	if round:
		p.custom_minimum_size = Vector2(34, 34)
	return p


## Filet qui s'efface : plein à gauche (ou à droite si `reverse`), transparent à l'autre bout.
class FadeLine extends Control:
	var color := Color.WHITE
	var reverse := false

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var steps := 24
		var w := size.x / float(steps)
		for i in steps:
			var a := 1.0 - float(i) / float(steps)
			if reverse:
				a = float(i + 1) / float(steps)
			draw_rect(Rect2(i * w, 0, w + 0.5, size.y), Color(color, color.a * a))


## Filet du titre : deux traits d'or qui s'effacent vers l'extérieur et un losange au centre.
class TitleRule extends Control:
	var color := UiTheme.GOLD

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE
		custom_minimum_size = Vector2(660, 18)

	func _draw() -> void:
		var c := size / 2.0
		var half := 300.0
		var steps := 30
		for i in steps:
			var a := float(i + 1) / float(steps)
			var w := half / float(steps)
			var x := c.x - 22.0 - half + i * w
			draw_rect(Rect2(x, c.y - 1, w + 0.5, 2), Color(color, a))
			draw_rect(Rect2(c.x + 22.0 + half - (i + 1) * w, c.y - 1, w + 0.5, 2), Color(color, a))
		var r := 7.0
		var pts := PackedVector2Array([c + Vector2(0, -r), c + Vector2(r, 0), c + Vector2(0, r), c + Vector2(-r, 0),
			c + Vector2(0, -r)])
		draw_polyline(pts, color, 2.0, true)


## Losange d'objectif accompli (contour d'or, point central), 22 px.
class Diamond extends Control:
	var color := UiTheme.GOLD

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE
		custom_minimum_size = Vector2(24, 24)

	func _draw() -> void:
		var c := size / 2.0
		var r := 10.0
		var pts := PackedVector2Array([c + Vector2(0, -r), c + Vector2(r, 0), c + Vector2(0, r), c + Vector2(-r, 0),
			c + Vector2(0, -r)])
		draw_polyline(pts, color, 2.0, true)
		draw_circle(c, 3.5, color)


## Barre de rang : part acquise avant la partie (or sombre), gain de la partie (or clair lumineux), reste vide.
class RankBar extends Control:
	var before := 0.0
	var after := 0.0
	## Avancement de l'animation du gain (0 → 1).
	var progress := 1.0

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE
		custom_minimum_size = Vector2(0, 16)

	func _draw() -> void:
		var r := Rect2(Vector2.ZERO, size)
		draw_rect(r, Color(1, 1, 1, 0.07))
		var w := size.x
		draw_rect(Rect2(0, 0, w * before, size.y), Color8(176, 128, 36))
		var gain := maxf(after - before, 0.0) * clampf(progress, 0.0, 1.0)
		if gain > 0.0:
			draw_rect(Rect2(w * before, -2, w * gain, size.y + 4), Color(1.0, 0.85, 0.35, 0.35))
			draw_rect(Rect2(w * before, 0, w * gain, size.y), Color8(255, 243, 192))
		draw_rect(r, Color(1, 1, 1, 0.16), false, 1.0)
