extends Control
## Icône ronde de capacité (GDD HUD de combat R1, F2) : silhouette pleine sur fond rond, anneau de recharge
## circulaire, touche affichée dessous. Compétence en vol : icône pleine et barrée. Ultime prêt : liseré animé.
## Purement visuel : l'état est poussé par le HUD (`set_state`), l'icône ne lit rien elle-même.

const SIZE := 46.0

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
var _t := 0.0


func _ready() -> void:
	custom_minimum_size = Vector2(SIZE, SIZE + 18.0)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_key_label = Label.new()
	_key_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_key_label.theme_type_variation = &"TechLabel"   # touche : libellé court technique (Oxanium)
	_key_label.add_theme_font_size_override("font_size", 13)
	_key_label.add_theme_color_override("font_color", Color(0.92, 0.92, 0.95))
	_key_label.add_theme_color_override("font_outline_color", Color.BLACK)
	_key_label.add_theme_constant_override("outline_size", 3)
	_key_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_key_label.position = Vector2(-14.0, SIZE)
	_key_label.size = Vector2(SIZE + 28.0, 18.0)
	add_child(_key_label)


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


func _process(delta: float) -> void:
	if glow or flash > 0.0:
		_t += delta
		queue_redraw()


func _draw() -> void:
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
		var w := 2.5 + 1.5 * (0.5 + 0.5 * sin(_t * 7.0))
		draw_arc(c, r + 2.0, 0.0, TAU, 48, Color(accent, 0.95), w, true)
	if flash > 0.0:
		draw_circle(c, r, Color(1.0, 1.0, 1.0, 0.45 * flash))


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
