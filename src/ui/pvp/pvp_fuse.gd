extends Control
## Mèche du salon du Débordement (« Lancer », `design/ux/salon-pvp.md`) : un filet tendu entre mon Fanal (écusson,
## couleur alliée) et le Fanal adverse (losange, couleur adverse, mêmes formes que le HUD : `pvp_forge_draw.gd`). Pendant
## le maintien de la touche, la lumière froide court vers l'ennemi, avec une étincelle en tête ; relâchée, elle recule.
## Dessin seulement : `progress` (0..1) est posé par l'écran.
##
## Exemple : `fuse.progress = 0.4; fuse.queue_redraw()`

## Avancée de la mèche, 0..1.
var progress := 0.0
## Vrai : le bouton « Lancer » a le focus (filet plus net).
var active := true
var ally := Color8(188, 208, 230)
var enemy := Color("#E8A25A")
## Marge des lampes de chaque côté (px).
var lamp_w := 26.0

var _t := 0.0


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	custom_minimum_size = Vector2(0, 40)


func _process(delta: float) -> void:
	_t += delta
	if is_visible_in_tree():
		queue_redraw()


func _draw() -> void:
	var cy := size.y * 0.5
	var x0 := lamp_w + 14.0
	var x1 := size.x - lamp_w - 14.0
	var line_a := 0.5 if active else 0.25
	# Filet au repos : deux traits fins, l'un sur l'autre décalés d'un pixel (corde tressée, pas un trait plat)
	draw_line(Vector2(x0, cy), Vector2(x1, cy), Color(0.93, 0.9, 0.85, line_a * 0.55), 2.0, true)
	draw_line(Vector2(x0, cy - 1.0), Vector2(x1, cy - 1.0), Color(0.0, 0.0, 0.0, 0.5), 1.0, true)
	# Lumière qui court
	var head := lerpf(x0, x1, clampf(progress, 0.0, 1.0))
	if progress > 0.001:
		# Halo large sous toute la part allumée, plus vif vers la tête (la mèche se lit de loin)
		draw_line(Vector2(x0, cy), Vector2(head, cy), Color(ally, 0.12), 16.0, true)
		draw_line(Vector2(maxf(x0, head - 160.0), cy), Vector2(head, cy), Color(ally, 0.2), 10.0, true)
		draw_line(Vector2(maxf(x0, head - 50.0), cy), Vector2(head, cy), Color(ally.lerp(Color.WHITE, 0.4), 0.28), 22.0, true)
		var steps := 24
		for i in steps:
			var a := float(i) / float(steps)
			var b := float(i + 1) / float(steps)
			var xa := lerpf(x0, head, a)
			var xb := lerpf(x0, head, b)
			var c := Color(ally.lerp(Color.WHITE, b * 0.7), 0.35 + 0.65 * b)
			draw_line(Vector2(xa, cy), Vector2(xb, cy), c, 2.0 + 2.5 * b, true)
		# Étincelle qui vacille en tête, et braises qui en jaillissent
		var flick := 0.75 + 0.25 * sin(_t * 41.0) * sin(_t * 17.0)
		draw_circle(Vector2(head, cy), 16.0 * flick, Color(ally, 0.16))
		draw_circle(Vector2(head, cy), 9.0 * flick, Color(ally.lerp(Color.WHITE, 0.5), 0.45))
		draw_circle(Vector2(head, cy), 4.0, Color(1, 1, 1, 0.98))
		for k in 7:
			var life := fposmod(_t * 2.6 + float(k) * 0.29, 1.0)
			var ang := -PI * 0.5 + sin(float(k) * 2.3) * 1.3
			var r := 4.0 + 26.0 * life
			var at := Vector2(head - 10.0 * life, cy) + Vector2(cos(ang), sin(ang)) * r
			draw_circle(at, 1.6 * (1.0 - life) + 0.4, Color(1, 0.97, 0.9, 0.85 * (1.0 - life)))
	_lamp(Vector2(lamp_w * 0.5 + 4.0, cy), true, 1.0 if active else 0.7)
	_lamp(Vector2(size.x - lamp_w * 0.5 - 4.0, cy), false, 0.55 + 0.45 * progress)


## Lampe d'un Fanal : écusson (mon équipe) ou losange (l'adverse), plein de sa couleur, liseré sombre.
func _lamp(c: Vector2, mine: bool, energy: float) -> void:
	var h := lamp_w * 0.62
	var pts := PackedVector2Array()
	if mine:
		pts = PackedVector2Array([c + Vector2(-h * 0.7, -h), c + Vector2(h * 0.7, -h), c + Vector2(h * 0.7, h * 0.15),
			c + Vector2(0, h), c + Vector2(-h * 0.7, h * 0.15)])
	else:
		pts = PackedVector2Array([c + Vector2(0, -h), c + Vector2(h * 0.8, 0), c + Vector2(0, h), c + Vector2(-h * 0.8, 0)])
	var col := ally if mine else enemy
	draw_colored_polygon(pts, Color(col, 0.16 * energy))
	var outline := pts.duplicate()
	outline.append(pts[0])
	draw_polyline(outline, Color(col, 0.95 * energy), 1.6, true)
	var inner := PackedVector2Array()
	for p in pts:
		inner.append(c + (p - c) * 0.45)
	draw_colored_polygon(inner, Color(col.lerp(Color.WHITE, 0.3), 0.85 * energy))
