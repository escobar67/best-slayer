extends Control
## Icône ronde de capacité (GDD HUD de combat R1, F2) : silhouette pleine sur fond rond, anneau de recharge
## circulaire, touche affichée dessous. Compétence en vol : icône pleine et barrée. Ultime prêt : liseré animé.
## Purement visuel : l'état est poussé par le HUD (`set_state`), l'icône ne lit rien elle-même.

const SIZE := 54.0
const UiTheme := preload("res://src/ui/ui_theme.gd")
const Orn := preload("res://src/ui/celeste_ornament.gd")

## "dash", "skill" ou "ult" : choisit la silhouette dessinée
@export var glyph := "dash"
@export var accent := Color.WHITE

var fill := 1.0
var barred := false
var is_ready := true
## Liseré animé (ultime prêt)
var glow := false
## Éclat de « recharge prête » (1 → 0), piloté par le HUD
var flash := 0.0

var _key_label: Label
var _count_label: Label
var _t := 0.0


func _ready() -> void:
	custom_minimum_size = Vector2(SIZE, SIZE + 22.0)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_key_label = Label.new()
	_key_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	# Touche en police de lecture (Inter), dans les deux styles : les petites capitales de Cinzel sont trop larges
	# pour « [Clic D] » sous une icône
	_key_label.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	_key_label.add_theme_color_override("font_color", Color(0.92, 0.92, 0.95))
	_key_label.add_theme_color_override("font_outline_color", Color.BLACK)
	_key_label.add_theme_constant_override("outline_size", 3)
	_key_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_key_label.position = Vector2(-16.0, SIZE)
	_key_label.size = Vector2(SIZE + 32.0, 22.0)
	add_child(_key_label)
	# Secondes restantes / pourcentage d'ultime au centre (audit du 2026-12-04, point 39) ; texte poussé par le HUD
	_count_label = Label.new()
	_count_label.name = "Count"
	_count_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_count_label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_count_label.add_theme_color_override("font_color", Color(0.97, 0.97, 1.0))
	_count_label.add_theme_color_override("font_outline_color", Color.BLACK)
	_count_label.add_theme_constant_override("outline_size", 5)
	_count_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_count_label.position = Vector2.ZERO
	_count_label.size = Vector2(SIZE, SIZE)
	add_child(_count_label)


## Met à jour l'état affiché.
func set_state(new_fill: float, new_barred: bool, new_ready: bool) -> void:
	if is_equal_approx(new_fill, fill) and new_barred == barred and new_ready == is_ready:
		return
	fill = new_fill
	barred = new_barred
	is_ready = new_ready
	queue_redraw()


func set_key(text: String) -> void:
	if _key_label:
		_key_label.text = "[%s]" % text


func key_text() -> String:
	return _key_label.text if _key_label else ""


## Texte au centre de l'icône (secondes restantes ou pourcentage d'ultime ; vide : rien), taille `px` (16 minimum).
func set_count(text: String, px: int) -> void:
	if _count_label == null:
		return
	_count_label.text = text
	_count_label.add_theme_font_size_override("font_size", maxi(px, 16))


## Halo net de l'ultime plein (point 39) : anneau plein et fixe sous le liseré qui pulse.
func has_full_halo() -> bool:
	return glow


func _process(delta: float) -> void:
	if glow or flash > 0.0:
		_t += delta
		queue_redraw()


func _draw() -> void:
	if UiTheme.is_celeste():
		_draw_ring_icon()
		return
	var c := Vector2(SIZE, SIZE) * 0.5
	var r := SIZE * 0.5
	# Plaque ronde semi-transparente
	draw_circle(c, r, Color(0.07, 0.07, 0.09, 0.78))
	# Secteur de recharge restant (assombri), dans le sens horaire depuis le haut
	var lit := accent if is_ready or barred else accent.lerp(Color(0.45, 0.45, 0.5), 0.55)
	_draw_glyph(c, r * 0.55, lit)
	var remaining := 1.0 - fill
	if remaining > 0.02 and not barred:
		if remaining > 0.98:
			draw_circle(c, r - 1.0, Color(0.0, 0.0, 0.0, 0.55))
		else:
			var start := -PI * 0.5 + TAU * fill
			var pts := PackedVector2Array([c])
			var steps := maxi(int(32.0 * remaining), 3)
			for i in steps + 1:
				var a := lerpf(start, -PI * 0.5 + TAU, float(i) / steps)
				pts.append(c + Vector2.from_angle(a) * (r - 1.0))
			draw_colored_polygon(pts, Color(0.0, 0.0, 0.0, 0.55))
	# Anneau de progression
	draw_arc(c, r - 2.0, 0.0, TAU, 40, Color(0.25, 0.25, 0.3, 0.9), 2.0, true)
	if fill > 0.0:
		draw_arc(c, r - 2.0, -PI * 0.5, -PI * 0.5 + TAU * fill, 40, accent, 3.0, true)
	if barred:
		draw_line(c + Vector2(-r, r) * 0.62, c + Vector2(r, -r) * 0.62, Color(0.05, 0.05, 0.05, 0.9), 6.0, true)
		draw_line(c + Vector2(-r, r) * 0.62, c + Vector2(r, -r) * 0.62, Color(1.0, 0.95, 0.9), 3.0, true)
	if glow:
		_draw_full_halo(c, r + 2.0)
		var w := 2.5 + 1.5 * (0.5 + 0.5 * sin(_t * 7.0))
		draw_arc(c, r + 2.0, 0.0, TAU, 48, Color(accent, 0.95), w, true)
	if flash > 0.0:
		draw_circle(c, r, Color(1.0, 1.0, 1.0, 0.45 * flash))


## Halo net de l'ultime plein (audit du 2026-12-04, point 39) : large couronne douce fixe, puis anneau ivoire plein et
## fin bordé de noir, lisible sur n'importe quel fond ; le liseré animé passe par-dessus.
func _draw_full_halo(c: Vector2, r: float) -> void:
	draw_arc(c, r + 3.0, 0.0, TAU, 56, Color(accent, 0.35), 8.0, true)
	draw_arc(c, r + 1.5, 0.0, TAU, 56, Color(0.0, 0.0, 0.0, 0.85), 4.5, true)
	draw_arc(c, r + 1.5, 0.0, TAU, 56, Color(1.0, 0.97, 0.9), 2.5, true)


## Céleste v2 (2026-11-25, planche ui_hud_celeste_v2) : anneau fin à fond sombre, glyphe ivoire, arc de recharge dans
## la couleur de la capacité, étoile au sommet quand elle est prête. Remplace le losange du brouillon du 23 novembre.
func _draw_ring_icon() -> void:
	var c := Vector2(SIZE, SIZE) * 0.5
	var r := SIZE * 0.5 - 2.0
	draw_circle(c, r + 3.0, Color(0.0, 0.0, 0.0, 0.25))
	draw_circle(c, r, Color(0.03, 0.04, 0.06, 0.9))
	draw_arc(c, r - 4.0, 0.0, TAU, 48, Color(1, 1, 1, 0.07), 1.0, true)
	var lit := accent if is_ready or barred else accent.lerp(Color(0.45, 0.45, 0.5), 0.55)
	_draw_glyph(c, r * 0.5, Color(0.93, 0.97, 1.0) if is_ready and not barred else lit)
	var remaining := 1.0 - fill
	if remaining > 0.98 and not barred:
		draw_circle(c, r - 1.0, Color(0.0, 0.0, 0.0, 0.6))
	elif remaining > 0.02 and not barred:
		var start := -PI * 0.5 + TAU * fill
		var pts := PackedVector2Array([c])
		var steps := maxi(int(36.0 * remaining), 3)
		for i in steps + 1:
			pts.append(c + Vector2.from_angle(lerpf(start, -PI * 0.5 + TAU, float(i) / steps)) * (r - 1.0))
		draw_colored_polygon(pts, Color(0.0, 0.0, 0.0, 0.6))
	# Liseré : ivoire au repos, couleur de la capacité quand elle est prête ; arc de progression pendant la recharge.
	draw_arc(c, r, 0.0, TAU, 56, Color(0.925, 0.9, 0.855, 0.55) if not is_ready else Color(accent, 0.95), 1.5, true)
	if fill > 0.0 and fill < 1.0:
		draw_arc(c, r, -PI * 0.5, -PI * 0.5 + TAU * fill, 56, Color(accent, 0.22), 6.0, true)
		draw_arc(c, r, -PI * 0.5, -PI * 0.5 + TAU * fill, 56, accent, 2.6, true)
	elif is_ready:
		draw_arc(c, r, 0.0, TAU, 56, Color(accent, 0.18), 5.0, true)
		Orn.star(self, c + Vector2(0.0, -r), 5.5, Color(0.925, 0.9, 0.855))
	if barred:
		draw_line(c + Vector2(-r, r) * 0.5, c + Vector2(r, -r) * 0.5, Color(0.05, 0.05, 0.05, 0.9), 6.0, true)
		draw_line(c + Vector2(-r, r) * 0.5, c + Vector2(r, -r) * 0.5, Color(1.0, 0.95, 0.9), 3.0, true)
	if glow:
		_draw_full_halo(c, r + 3.0)
		var w := 2.0 + 1.5 * (0.5 + 0.5 * sin(_t * 7.0))
		draw_arc(c, r + 3.0, 0.0, TAU, 56, Color(accent, 0.95), w, true)
	if flash > 0.0:
		draw_circle(c, r, Color(1.0, 1.0, 1.0, 0.45 * flash))


## Style d'interface nouveau (2026-11-23, planche ui_hud_faille_organique_v1) : losange d'obsidienne à liseré clair ;
## la recharge restante assombrit un secteur du losange et un trait de la couleur de la capacité en fait le tour.
func _draw_diamond() -> void:
	var c := Vector2(SIZE, SIZE) * 0.5
	var r := SIZE * 0.56
	var shape := PackedVector2Array([c + Vector2(0, -r), c + Vector2(r, 0), c + Vector2(0, r), c + Vector2(-r, 0)])
	draw_colored_polygon(shape, Color(0.035, 0.04, 0.055, 0.88))
	var inner := PackedVector2Array([c + Vector2(0, -r + 5), c + Vector2(r - 5, 0), c + Vector2(0, r - 5), c + Vector2(-r + 5, 0), c + Vector2(0, -r + 5)])
	draw_polyline(inner, Color(1, 1, 1, 0.08), 1.0, true)
	var lit := accent if is_ready or barred else accent.lerp(Color(0.45, 0.45, 0.5), 0.55)
	_draw_glyph(c, r * 0.46, Color(0.93, 0.97, 1.0) if is_ready and not barred else lit)
	var remaining := 1.0 - fill
	if remaining > 0.98 and not barred:
		draw_colored_polygon(shape, Color(0.0, 0.0, 0.0, 0.6))   # juste après usage : tout le losange (pas d'éventail fermé sur lui-même)
	elif remaining > 0.02 and not barred:
		var start := -PI * 0.5 + TAU * fill
		var pts := PackedVector2Array([c])
		var steps := maxi(int(40.0 * remaining), 3)
		for i in steps + 1:
			var dir := Vector2.from_angle(lerpf(start, -PI * 0.5 + TAU, float(i) / steps))
			pts.append(c + dir * (r - 1.0) / (absf(dir.x) + absf(dir.y)))
		draw_colored_polygon(pts, Color(0.0, 0.0, 0.0, 0.6))
	var outline := PackedVector2Array(shape)
	outline.append(shape[0])
	draw_polyline(outline, Color(0.86, 0.9, 0.95, 0.35), 1.2, true)
	if fill > 0.0 and fill < 1.0:
		draw_polyline(_diamond_path(c, r, fill), accent, 2.5, true)
	elif is_ready:
		draw_polyline(outline, Color(accent, 0.85), 1.6, true)
	if barred:
		draw_line(c + Vector2(-r, r) * 0.5, c + Vector2(r, -r) * 0.5, Color(0.05, 0.05, 0.05, 0.9), 6.0, true)
		draw_line(c + Vector2(-r, r) * 0.5, c + Vector2(r, -r) * 0.5, Color(1.0, 0.95, 0.9), 3.0, true)
	if glow:
		var w := 2.0 + 1.5 * (0.5 + 0.5 * sin(_t * 7.0))
		var halo := PackedVector2Array([c + Vector2(0, -r - 3), c + Vector2(r + 3, 0), c + Vector2(0, r + 3), c + Vector2(-r - 3, 0), c + Vector2(0, -r - 3)])
		draw_polyline(halo, Color(accent, 0.95), w, true)
	if flash > 0.0:
		draw_colored_polygon(shape, Color(1.0, 1.0, 1.0, 0.45 * flash))


## Tour du losange depuis la pointe du haut, dans le sens horaire, sur la fraction `part`.
static func _diamond_path(c: Vector2, r: float, part: float) -> PackedVector2Array:
	var corners := [c + Vector2(0, -r), c + Vector2(r, 0), c + Vector2(0, r), c + Vector2(-r, 0), c + Vector2(0, -r)]
	var pts := PackedVector2Array([corners[0]])
	var left := clampf(part, 0.0, 1.0) * 4.0
	for i in 4:
		if left <= 0.0:
			break
		var t := minf(left, 1.0)
		pts.append((corners[i] as Vector2).lerp(corners[i + 1], t))
		left -= 1.0
	return pts


func _draw_glyph(c: Vector2, s: float, col: Color) -> void:
	match glyph:
		"dash":  # double chevron »
			for dx in [-0.45, 0.25]:
				var o := c + Vector2(dx * s, 0.0)
				draw_colored_polygon(PackedVector2Array([o + Vector2(-0.35, -0.8) * s, o + Vector2(0.1, -0.8) * s,
					o + Vector2(0.6, 0.0) * s, o + Vector2(0.1, 0.8) * s, o + Vector2(-0.35, 0.8) * s,
					o + Vector2(0.15, 0.0) * s]), col)
		"skill":  # lame boomerang : chevron épais en V
			draw_colored_polygon(PackedVector2Array([c + Vector2(-0.95, -0.55) * s, c + Vector2(-0.55, -0.85) * s,
				c + Vector2(0.0, -0.05) * s, c + Vector2(0.55, -0.85) * s, c + Vector2(0.95, -0.55) * s,
				c + Vector2(0.0, 0.85) * s]), col)
		_:  # ultime : étoile à 5 branches
			var pts := PackedVector2Array()
			for i in 10:
				var a := -PI * 0.5 + i * PI / 5.0
				pts.append(c + Vector2.from_angle(a) * (s if i % 2 == 0 else s * 0.45))
			draw_colored_polygon(pts, col)
