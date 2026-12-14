extends StyleBox
## Plaques du HUD de combat : vague, compteur d'éliminations, ressources, bloc vie/XP, vies. Sobres depuis le
## 2026-12-14 (verre sombre mat, filet fin, un trait d'accent) ; dessinées avec les aides de `CelesteOrnament`. Purement visuel : rien ici
## ne lit l'état de la partie ; `phase` est un temps décoratif poussé par l'appelant (scintillement des étoiles).
##
## Exemple : panel.add_theme_stylebox_override("panel", CelestePlate.make(CelestePlate.Variant.ARCH))

const Orn := preload("res://src/ui/celeste_ornament.gd")

enum Variant { ARCH, LEFT, RIGHT, VITALS, LIVES, CARD }

@export var variant := Variant.CARD
@export var accent := Color(0.373, 0.89, 0.949)
@export var ink := Color(0.925, 0.902, 0.855)
## Opacité du fond (la lisibilité du texte sur le décor le plus clair exige 0,85 au moins : style-interface § 5).
@export var fill_alpha := 0.86
@export var twinkle_time := 0.0


static func make(v: Variant, pad_x := 18, pad_y := 8) -> StyleBox:
	var p := (load("res://src/ui/celeste_plate.gd") as GDScript).new() as StyleBox
	p.set("variant", v)
	p.content_margin_left = pad_x
	p.content_margin_right = pad_x
	p.content_margin_top = pad_y
	p.content_margin_bottom = pad_y
	return p


func _draw(to_canvas_item: RID, rect: Rect2) -> void:
	if rect.size.x < 4.0 or rect.size.y < 4.0:
		return
	# Les helpers de `CelesteOrnament` tracent sur un CanvasItem ; un StyleBox n'a qu'un RID : adaptateur `Orn.Rid`.
	var ci := Orn.Rid.new(to_canvas_item)
	match variant:
		Variant.ARCH:
			_arch(ci, rect)
		Variant.LEFT:
			_side(ci, rect, false)
		Variant.RIGHT:
			_side(ci, rect, true)
		Variant.VITALS:
			_vitals(ci, rect)
		Variant.LIVES:
			_lives(ci, rect)
		_:
			_card(ci, rect)


# --- Variantes --------------------------------------------------------------------------------
# Refonte du 2026-12-14 (« le HUD est ultra kitsch ») : plus d'arche en lentille, de constellations, d'étoiles ni de
# queues qui dépassent. Plaques droites en verre sombre mat, filet fin ; les plaques de coin s'estompent vers le
# centre de l'écran ; un seul trait de la couleur `accent` (froid de l'arène) marque chaque plaque.

## Vague (haut, centre) : bande sombre qui s'estompe aux deux bouts, filet fin dessous, court trait d'accent centré.
func _arch(ci, rect: Rect2) -> void:
	var solid := Color(0.03, 0.035, 0.045, fill_alpha)
	var clear := Color(solid, 0.0)
	var x0 := rect.position.x
	var x1 := rect.end.x
	var xa := lerpf(x0, x1, 0.22)
	var xb := lerpf(x0, x1, 0.78)
	for seg: Array in [[x0, xa, clear, solid], [xa, xb, solid, solid], [xb, x1, solid, clear]]:
		var c0: Color = seg[2]
		var c1: Color = seg[3]
		ci.draw_polygon(PackedVector2Array([Vector2(seg[0], rect.position.y), Vector2(seg[1], rect.position.y),
			Vector2(seg[1], rect.end.y), Vector2(seg[0], rect.end.y)]), PackedColorArray([c0, c1, c1, c0]))
	ci.draw_polyline_colors(PackedVector2Array([Vector2(x0, rect.end.y), Vector2(rect.get_center().x, rect.end.y),
		Vector2(x1, rect.end.y)]), PackedColorArray([Color(ink, 0.0), Color(ink, 0.35), Color(ink, 0.0)]), 1.0, true)
	var cx := rect.get_center().x
	ci.draw_polygon(PackedVector2Array([Vector2(cx - 28.0, rect.end.y - 1.0), Vector2(cx + 28.0, rect.end.y - 1.0),
		Vector2(cx + 28.0, rect.end.y + 1.0), Vector2(cx - 28.0, rect.end.y + 1.0)]), PackedColorArray([Color(accent, 0.9)]))


## Compteur ou ressources dans un coin : fond sombre qui s'estompe vers l'intérieur de l'écran, filet fin dessous qui
## s'éteint, trait d'accent court du côté du bord.
func _side(ci, rect: Rect2, mirrored: bool) -> void:
	var edge := rect.end.x if mirrored else rect.position.x
	var far := rect.position.x if mirrored else rect.end.x
	var solid := Color(0.03, 0.035, 0.045, fill_alpha)
	var clear := Color(solid, 0.0)
	ci.draw_polygon(PackedVector2Array([Vector2(edge, rect.position.y), Vector2(far, rect.position.y), Vector2(far, rect.end.y), Vector2(edge, rect.end.y)]),
		PackedColorArray([solid, clear, clear, solid]))
	var base_y := rect.end.y
	Orn.fading_line(ci, PackedVector2Array([Vector2(edge, base_y), Vector2(far, base_y)]), Color(ink, 0.3), 1.0, 1.0, 0.0)
	var inward := 1.0 if not mirrored else -1.0
	var a := Vector2(edge, base_y - 1.0)
	var b := Vector2(edge + inward * 36.0, base_y + 1.0)
	ci.draw_polygon(PackedVector2Array([a, Vector2(b.x, a.y), b, Vector2(a.x, b.y)]), PackedColorArray([Color(accent, 0.9)]))


## Bloc vie / XP du bas : plaque droite, filet fin, reflet du bord haut.
func _vitals(ci, rect: Rect2) -> void:
	_flat(ci, rect, 0.3)


## Vies : petite plaque droite.
func _lives(ci, rect: Rect2) -> void:
	_flat(ci, rect, 0.25)


func _card(ci, rect: Rect2) -> void:
	_flat(ci, rect, 0.22)
	ci.draw_polygon(PackedVector2Array([rect.position, Vector2(rect.position.x + 2.0, rect.position.y),
		Vector2(rect.position.x + 2.0, rect.end.y), Vector2(rect.position.x, rect.end.y)]), PackedColorArray([Color(accent, 0.85)]))


func _flat(ci, rect: Rect2, line_alpha: float) -> void:
	var poly := PackedVector2Array([rect.position, Vector2(rect.end.x, rect.position.y), rect.end, Vector2(rect.position.x, rect.end.y)])
	ci.draw_polygon(poly, PackedColorArray([Color(0.04, 0.045, 0.055, fill_alpha), Color(0.04, 0.045, 0.055, fill_alpha),
		Color(0.02, 0.024, 0.03, fill_alpha), Color(0.02, 0.024, 0.03, fill_alpha)]))
	var closed := poly.duplicate()
	closed.append(poly[0])
	ci.draw_polyline(closed, Color(ink, line_alpha), 1.0, false)
	ci.draw_polyline(PackedVector2Array([rect.position + Vector2(1.0, 1.5), Vector2(rect.end.x - 1.0, rect.position.y + 1.5)]),
		Color(1, 1, 1, 0.05), 1.0, false)
