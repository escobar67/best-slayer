extends Control
## Touche dessinée des menus du Débordement : touche de clavier en relief (métal sombre, arête claire en haut, ombre
## dessous) ou bouton rond de manette, selon l'appareil utilisé en dernier (`set_pad`, posé par l'écran sur tout le
## groupe `GROUP`). Remplace les pastilles blanches plates (retour de Juan David du 2026-12-18 : « horribles »).
## Le libellé de chaque appareil vient de la traduction (ex. « ENTRÉE » / « A »).
##
## Exemple : `var cap := PvpKeycap.make("ENTRÉE", "A", 18); row.add_child(cap)`

const UiFonts := preload("res://src/core/ui_fonts.gd")

## Groupe de toutes les touches dessinées affichées.
const GROUP := &"pvp_keycap"

## Libellés clavier et manette.
var key_text := ""
var pad_text := ""
## Vrai : bouton de manette.
var pad := false
## Taille du texte (px à 1080p).
var px := 16
## Vrai : la touche est « enfoncée » (maintien en cours) ; elle descend d'un pixel et s'éclaire.
var held := false
## Couleur de l'éclat quand la touche est enfoncée.
var glow := Color8(188, 208, 230)

var _font: Font


## Nouvelle touche (clavier `key`, manette `pad_label`).
static func make(key: String, pad_label: String, size_px := 16) -> Control:
	var c: Control = (load("res://src/ui/pvp/pvp_keycap.gd") as Script).new()
	c.set("key_text", key)
	c.set("pad_text", pad_label)
	c.set("px", size_px)
	return c


func _ready() -> void:
	add_to_group(GROUP)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_font = UiFonts.celeste_button()
	size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_resize()


## Touche de manette (`p` vrai) ou de clavier.
func set_pad(p: bool) -> void:
	if pad != p:
		pad = p
		_resize()
		queue_redraw()


func set_held(h: bool) -> void:
	if held != h:
		held = h
		queue_redraw()


func _text() -> String:
	return pad_text if pad else key_text


func _resize() -> void:
	if _font == null:
		return
	var h := float(px) * 1.95
	var w := _font.get_string_size(_text(), HORIZONTAL_ALIGNMENT_LEFT, -1, px).x + float(px) * 1.2
	custom_minimum_size = Vector2(h, h) if pad and _text().length() <= 2 else Vector2(maxf(w, h), h)


func _draw() -> void:
	var r := Rect2(Vector2.ZERO, size)
	var down := 1.0 if held else 0.0
	if pad and _text().length() <= 2:
		var c := r.get_center() + Vector2(0, down)
		var rad := minf(r.size.x, r.size.y) * 0.5 - 1.0
		draw_circle(c + Vector2(0, 2), rad, Color(0, 0, 0, 0.6))
		draw_circle(c, rad, Color("#1a1c22"))
		draw_circle(c - Vector2(0, rad * 0.25), rad * 0.72, Color(1, 1, 1, 0.05))
		draw_arc(c, rad - 0.5, 0.0, TAU, 40, Color(glow, 0.9) if held else Color(0.93, 0.9, 0.85, 0.42), 1.5, true)
	else:
		var body := Rect2(r.position + Vector2(0, down), r.size - Vector2(0, 3))
		_round_rect(Rect2(body.position + Vector2(0, 3 - down), body.size), Color(0, 0, 0, 0.75))
		_round_rect(body, Color("#26282f") if not held else Color("#2f343d"))
		_round_rect(Rect2(body.position + Vector2(2, 2), body.size - Vector2(4, body.size.y * 0.5)), Color(1, 1, 1, 0.06))
		draw_line(body.position + Vector2(4, 1), body.position + Vector2(body.size.x - 4, 1), Color(1, 1, 1, 0.28), 1.0)
		if held:
			draw_rect(body.grow(-0.5), Color(glow, 0.8), false, 1.0)
	var t := _text()
	var ts := _font.get_string_size(t, HORIZONTAL_ALIGNMENT_LEFT, -1, px)
	var base := Vector2((r.size.x - ts.x) * 0.5, (r.size.y - 3.0 + _font.get_ascent(px) - _font.get_descent(px)) * 0.5 + down)
	draw_string(_font, base, t, HORIZONTAL_ALIGNMENT_LEFT, -1, px, Color8(236, 230, 218) if not held else Color.WHITE)


func _round_rect(rect: Rect2, color: Color) -> void:
	var sb := StyleBoxFlat.new()
	sb.bg_color = color
	sb.set_corner_radius_all(4)
	sb.anti_aliasing = true
	draw_style_box(sb, rect)
