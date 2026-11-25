extends StyleBox
## Plaques ornées du HUD de combat, style Céleste v2 (planches `ui_hud_celeste_v2.png`, `ui_composants_celeste_v1.png`) :
## arche de la vague, compteur d'éliminations, ressources, bloc vie/XP, vies. Dessinées au trait avec `CelesteOrnament`,
## les ornements (queues, constellations) dépassent volontairement du rectangle de contenu. Purement visuel : rien ici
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

func _arch(ci, rect: Rect2) -> void:
	Orn.arch(ci, rect, Color(ink, 0.9), accent, twinkle_time)


## Compteur ou ressources dans un coin : fond sombre qui s'estompe vers l'intérieur de l'écran, filet qui s'éteint
## dessous, étoile en bout, courte constellation du côté du bord d'écran.
func _side(ci, rect: Rect2, mirrored: bool) -> void:
	var edge := rect.end.x if mirrored else rect.position.x
	var far := rect.position.x if mirrored else rect.end.x
	var solid := Color(0.035, 0.045, 0.07, fill_alpha)
	var clear := Color(solid, solid.a * 0.12)
	var c_edge := solid
	var c_far := clear
	ci.draw_polygon(PackedVector2Array([Vector2(edge, rect.position.y), Vector2(far, rect.position.y), Vector2(far, rect.end.y), Vector2(edge, rect.end.y)]),
		PackedColorArray([c_edge, c_far, c_far, c_edge]))
	var inward := 1.0 if not mirrored else -1.0
	var base_y := rect.end.y
	Orn.fading_line(ci, PackedVector2Array([Vector2(edge, base_y), Vector2(far, base_y)]), Color(ink, 0.85), 1.2, 0.95, 0.1)
	Orn.fading_line(ci, PackedVector2Array([Vector2(edge, base_y + 5.0), Vector2(edge + inward * rect.size.x * 0.5, base_y + 5.0)]),
		Color(accent, 0.6), 1.0, 0.85, 0.0)
	Orn.star(ci, Vector2(edge + inward * 8.0, base_y), 7.0, ink, 0.9 + 0.1 * sin(twinkle_time * 2.0))
	var o := Vector2(edge + inward * 10.0, rect.position.y)
	Orn.constellation(ci, PackedVector2Array([o + Vector2(0.0, 26.0), o + Vector2(inward * 16.0, 10.0), o + Vector2(inward * 40.0, 18.0)]),
		Color(accent, 0.8), 1.0, 1.7)


## Bloc vie / XP du bas : plaque en capsule, filet d'ivoire dessous, deux filets qui partent de chaque bout et
## remontent en s'éteignant, avec leurs constellations.
func _vitals(ci, rect: Rect2) -> void:
	var cap := Orn.capsule(rect)
	ci.draw_polygon(cap.slice(0, cap.size() - 1), PackedColorArray([Color(0.035, 0.045, 0.07, fill_alpha)]))
	ci.draw_polyline(cap, Color(ink, 0.6), 1.3, true)
	ci.draw_polyline(Orn.capsule(rect.grow(-4.0)), Color(ink, 0.13), 1.0, true)
	var cx := rect.get_center().x
	var mid_y := rect.get_center().y
	for side in [-1.0, 1.0]:
		var base := Vector2(cx + side * rect.size.x * 0.5, mid_y)
		var sweep := Orn.cubic(base + Vector2(side * 2.0, 0.0), base + Vector2(side * 70.0, 10.0),
			base + Vector2(side * 140.0, -6.0), base + Vector2(side * 230.0, -34.0))
		Orn.fading_line(ci, sweep, Color(ink, 0.8), 1.3, 0.9, 0.0)
		var sub := Orn.cubic(base + Vector2(side * 14.0, 9.0), base + Vector2(side * 70.0, 20.0),
			base + Vector2(side * 120.0, 8.0), base + Vector2(side * 170.0, -4.0))
		Orn.fading_line(ci, sub, Color(accent, 0.6), 1.0, 0.8, 0.0)
		var p0 := base + Vector2(side * 46.0, -14.0)
		Orn.constellation(ci, PackedVector2Array([p0, p0 + Vector2(side * 22.0, -26.0), p0 + Vector2(side * 56.0, -34.0),
			p0 + Vector2(side * 92.0, -20.0)]), Color(accent, 0.8), 1.0, 1.7)
		Orn.star(ci, p0 + Vector2(side * 56.0, -34.0), 6.0, ink, 0.9 + 0.1 * sin(twinkle_time * 1.7 + side))


## Vies : petit cadre à coins arrondis et arc en bout, au bas à droite.
func _lives(ci, rect: Rect2) -> void:
	var cap := Orn.capsule(rect)
	ci.draw_polygon(cap.slice(0, cap.size() - 1), PackedColorArray([Color(0.035, 0.045, 0.065, fill_alpha)]))
	ci.draw_polyline(cap, Color(ink, 0.55), 1.2, true)
	Orn.corner(ci, rect.position + Vector2(rect.size.x * 0.5, -3.0), 16.0, Color(ink, 0.8), false, false, accent)


func _card(ci, rect: Rect2) -> void:
	var cap := PackedVector2Array([rect.position + Vector2(8, 0), Vector2(rect.end.x - 8.0, rect.position.y), Vector2(rect.end.x, rect.position.y + 8.0),
		Vector2(rect.end.x, rect.end.y - 8.0), Vector2(rect.end.x - 8.0, rect.end.y), Vector2(rect.position.x + 8.0, rect.end.y),
		Vector2(rect.position.x, rect.end.y - 8.0), Vector2(rect.position.x, rect.position.y + 8.0)])
	ci.draw_polygon(cap, PackedColorArray([Color(0.035, 0.045, 0.065, fill_alpha)]))
	var closed := cap.duplicate()
	closed.append(cap[0])
	ci.draw_polyline(closed, Color(ink, 0.5), 1.2, true)
	Orn.corner(ci, rect.position + Vector2(1.0, 1.0), 14.0, Color(ink, 0.8), false, false, accent)
