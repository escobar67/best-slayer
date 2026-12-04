extends Control
## Barre de vie du boss, version épique (GDD Boss scriptés, UI Requirements ; demande de Juan David du 2026-12-03 :
## « la barre de vie qui se remplit […] en retravaillant la barre de vie parce qu'elle est super simple »).
## Dessinée en code : cadre en pointe, vie en dégradé, traîne claire des dégâts récents, marques de phase en losange
## qui éclatent quand on les franchit, « PHASE II » à gauche et le pourcentage à droite. Pendant l'entrée du boss,
## la barre se remplit de 0 à 100 %. Affichage seul : lit la vie que le HUD lui donne (hôte comme invité).
## Réglages : `hud.json > boss_bar`. Logique pure : `boss_bar_model.gd`.
##
## Exemple :
##   bar.start(boss.phase_thresholds(), 1.8, Color("#E0331F"))
##   boss.boss_health_changed.connect(bar.set_health)

const BossBarModel := preload("res://src/ui/boss_bar_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")

## Hauteur de la ligne de texte au-dessus de la barre (phase, pourcentage).
const TEXT_STRIP := 22.0

var cfg := {}
## Vie réelle (0..1) et vie affichée (remplissage d'entrée, puis vie).
var health_ratio := 1.0
var shown := 0.0
var trail := 0.0
var fill_time := 0.0
var thresholds: Array = []
var accent := Color(0.88, 0.2, 0.12)
## Phase affichée (lue sur la vie : marche aussi chez l'invité).
var phase := 1
var _fill_elapsed := 0.0
var _hold := 0.0
var _hit_flash := 0.0
var _bursts := {}
var _t := 0.0
var _anchors: Array[float] = []


func _ready() -> void:
	cfg = GameData.get_domain("hud").get("boss_bar", {})
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	custom_minimum_size = Vector2(_w(), _h() + TEXT_STRIP)


## Remet la barre à zéro pour un nouveau boss : elle reste vide `delay` s (le boss sort de terre), puis se remplit
## en `fill_seconds`.
func start(phase_thresholds: Array, fill_seconds: float, accent_color: Color, delay := 0.0) -> void:
	thresholds = phase_thresholds
	_anchors = BossBarModel.phase_marker_anchors(thresholds)
	fill_time = maxf(fill_seconds, 0.0)
	accent = accent_color
	health_ratio = 1.0
	shown = 0.0 if fill_time > 0.0 or delay > 0.0 else 1.0
	trail = shown
	phase = 1
	_fill_elapsed = -maxf(delay, 0.0)
	_hold = 0.0
	_hit_flash = 0.0
	_bursts.clear()
	queue_redraw()


## Nouvelle vie du boss (signal `boss_health_changed`).
func set_health(current: float, maximum: float) -> void:
	var r := clampf(current / maxf(maximum, 1.0), 0.0, 1.0)
	if r < health_ratio - 0.0001:
		_hit_flash = float(cfg.get("hit_flash_s", 0.12))
		_hold = float(cfg.get("trail_hold", 0.45))
	health_ratio = r


## Vrai tant que la barre se remplit (entrée du boss).
func is_filling() -> bool:
	return _fill_elapsed < fill_time


func _process(delta: float) -> void:
	if not is_visible_in_tree():
		return
	_t += delta
	if is_filling():
		_fill_elapsed += delta
		shown = 0.0 if _fill_elapsed < 0.0 else minf(BossBarModel.fill_ratio(_fill_elapsed, fill_time), health_ratio)
		trail = shown
	else:
		shown = health_ratio
		var s := BossBarModel.trail_step(trail, health_ratio, _hold, delta, float(cfg.get("trail_speed", 0.55)))
		trail = float(s["trail"])
		_hold = float(s["hold"])
	_hit_flash = maxf(_hit_flash - delta, 0.0)
	var passed := BossBarModel.markers_passed(health_ratio, thresholds) if not is_filling() else 0
	if passed + 1 > phase:
		for i in range(phase - 1, passed):
			_bursts[i] = float(cfg.get("marker_burst_s", 0.7))
		phase = passed + 1
	for k in _bursts.keys():
		_bursts[k] = float(_bursts[k]) - delta
		if float(_bursts[k]) <= 0.0:
			_bursts.erase(k)
	queue_redraw()


func _w() -> float:
	return float(cfg.get("width_px", 720.0))


func _h() -> float:
	return float(cfg.get("height_px", 26.0))


func _col(key: String, fallback: String) -> Color:
	return Color(str(cfg.get(key, fallback)))


## Contour en pointe (losange étiré aux deux bouts) de la barre, décalé de `inset` px vers l'intérieur.
func _shape(x0: float, y0: float, w: float, h: float, inset: float) -> PackedVector2Array:
	var cap := h * 0.5
	var t := y0 + inset
	var b := y0 + h - inset
	var m := y0 + h * 0.5
	return PackedVector2Array([Vector2(x0 + inset, m), Vector2(x0 + cap + inset * 0.4, t),
		Vector2(x0 + w - cap - inset * 0.4, t), Vector2(x0 + w - inset, m),
		Vector2(x0 + w - cap - inset * 0.4, b), Vector2(x0 + cap + inset * 0.4, b)])


## Partie gauche de la forme intérieure jusqu'à `ratio` (même pointe à gauche, bord droit vertical).
func _fill_shape(x0: float, y0: float, w: float, h: float, inset: float, ratio: float) -> PackedVector2Array:
	var cap := h * 0.5
	var left := x0 + inset
	var right := x0 + w - inset
	var x := lerpf(left, right, clampf(ratio, 0.0, 1.0))
	var t := y0 + inset
	var b := y0 + h - inset
	var m := y0 + h * 0.5
	var pts := PackedVector2Array([Vector2(left, m)])
	var tip_l := left + cap - inset * 0.6
	if x <= tip_l:
		var k := (x - left) / maxf(tip_l - left, 0.001)
		pts.append(Vector2(x, lerpf(m, t, k)))
		pts.append(Vector2(x, lerpf(m, b, k)))
		return pts
	pts.append(Vector2(tip_l, t))
	var tip_r := right - cap + inset * 0.6
	if x <= tip_r:
		pts.append_array([Vector2(x, t), Vector2(x, b)])
	else:
		var k := (x - tip_r) / maxf(right - tip_r, 0.001)
		pts.append_array([Vector2(tip_r, t), Vector2(x, lerpf(t, m, k)), Vector2(x, lerpf(b, m, k)),
			Vector2(tip_r, b)])
	pts.append(Vector2(tip_l, b))
	return pts


func _draw() -> void:
	var w := _w()
	var h := _h()
	var x0 := (size.x - w) * 0.5
	var y0 := TEXT_STRIP
	var inset := 3.0
	var inner_w := w - inset * 2.0
	# Ligne de texte : phase à gauche, pourcentage à droite
	var font := UiTheme.number_font()
	var title := UiTheme.title_font()
	var ivory := _col("color_marker", "#F4E6C8")
	if _anchors.size() > 0:
		var phase_text := tr("PHASE %s") % BossBarModel.roman(phase)
		draw_string_outline(title, Vector2(x0 + h * 0.5, y0 - 5.0), phase_text,
			HORIZONTAL_ALIGNMENT_LEFT, -1, 17, 4, Color(0, 0, 0, 0.85))
		draw_string(title, Vector2(x0 + h * 0.5, y0 - 5.0), phase_text, HORIZONTAL_ALIGNMENT_LEFT, -1, 17, ivory)
	var pct := str(ceili(shown * 100.0 - 0.0001)) + " %"
	draw_string_outline(font, Vector2(x0, y0 - 5.0), pct, HORIZONTAL_ALIGNMENT_RIGHT, w - h * 0.5, 16, 4,
		Color(0, 0, 0, 0.85))
	draw_string(font, Vector2(x0, y0 - 5.0), pct, HORIZONTAL_ALIGNMENT_RIGHT, w - h * 0.5, 16, ivory)
	# Ombre, fond et cadre
	var shadow := _shape(x0 - 3.0, y0 - 3.0, w + 6.0, h + 6.0, 0.0)
	draw_colored_polygon(shadow, Color(0, 0, 0, 0.55))
	draw_colored_polygon(_shape(x0, y0, w, h, 0.0), _col("color_back", "#120C0E"))
	# Traîne des dégâts récents (claire), puis vie
	if trail > shown + 0.0005:
		draw_colored_polygon(_fill_shape(x0, y0, w, h, inset, trail), _col("color_trail", "#F4E6C8") * Color(1, 1, 1, 0.9))
	if shown > 0.0005:
		var fill := _col("color_fill", "#C4201A")
		var top := _col("color_fill_top", "#FF5A3C")
		if health_ratio <= float(cfg.get("low_ratio", 0.25)) and not is_filling():
			var p := 0.5 + 0.5 * sin(_t * TAU * float(cfg.get("low_pulse_hz", 2.2)))
			fill = fill.lerp(top, 0.35 * p)
		draw_colored_polygon(_fill_shape(x0, y0, w, h, inset, shown), fill)
		# Reflet : moitié haute plus claire, liseré du haut, ombre du bas
		var hi := _fill_shape(x0, y0, w, h * 0.55, inset, shown)
		draw_colored_polygon(hi, Color(top, 0.45))
		var fx := x0 + inset + inner_w * shown
		draw_line(Vector2(x0 + h * 0.5, y0 + inset + 1.0), Vector2(maxf(fx - 2.0, x0 + h * 0.5), y0 + inset + 1.0),
			Color(1, 0.85, 0.75, 0.55), 1.5)
		# Reflet qui glisse le long de la vie
		var sweep := fposmod(_t * 0.35, 1.6) - 0.3
		var sx := x0 + inset + inner_w * sweep
		if sweep > 0.0 and sx < fx - 6.0:
			draw_colored_polygon(PackedVector2Array([Vector2(sx, y0 + inset), Vector2(sx + 14.0, y0 + inset),
				Vector2(sx + 6.0, y0 + h - inset), Vector2(sx - 8.0, y0 + h - inset)]), Color(1, 1, 1, 0.12))
		# Flash du coup reçu
		if _hit_flash > 0.0:
			var k := _hit_flash / maxf(float(cfg.get("hit_flash_s", 0.12)), 0.001)
			draw_colored_polygon(_fill_shape(x0, y0, w, h, inset, shown), Color(1, 1, 1, 0.35 * k))
		# Bord d'attaque lumineux pendant le remplissage
		if is_filling():
			draw_line(Vector2(fx, y0 + 1.0), Vector2(fx, y0 + h - 1.0), Color(1, 0.95, 0.85, 0.95), 3.0)
			draw_circle(Vector2(fx, y0 + h * 0.5), h * 0.45, Color(accent, 0.35))
	# Graduations discrètes tous les 10 %
	for i in range(1, 10):
		var gx := x0 + inset + inner_w * (i / 10.0)
		draw_line(Vector2(gx, y0 + h - inset - 4.0), Vector2(gx, y0 + h - inset), Color(0, 0, 0, 0.45), 1.0)
	# Cadre
	var frame := _shape(x0, y0, w, h, 0.0)
	frame.append(frame[0])
	draw_polyline(frame, _col("color_frame", "#B9A88A"), 1.5, true)
	# Marques de phase : trait + losange ; éteintes une fois franchies ; éclat au franchissement
	for i in _anchors.size():
		var a: float = _anchors[i]
		var mx := x0 + inset + inner_w * a
		var crossed := i < phase - 1
		var col := Color(0.35, 0.32, 0.3, 0.9) if crossed else ivory
		draw_line(Vector2(mx, y0 + 1.0), Vector2(mx, y0 + h - 1.0), Color(0, 0, 0, 0.7), 4.0)
		draw_line(Vector2(mx, y0 + 1.0), Vector2(mx, y0 + h - 1.0), col, 2.0)
		for yy in [y0, y0 + h]:
			var d := 6.0
			var diamond := PackedVector2Array([Vector2(mx, yy - d), Vector2(mx + d, yy), Vector2(mx, yy + d),
				Vector2(mx - d, yy)])
			draw_colored_polygon(diamond, Color(0, 0, 0, 0.8))
			var dd := 4.5
			draw_colored_polygon(PackedVector2Array([Vector2(mx, yy - dd), Vector2(mx + dd, yy), Vector2(mx, yy + dd),
				Vector2(mx - dd, yy)]), accent.lerp(ivory, 0.6) if not crossed else col)
		if _bursts.has(i):
			var life := float(cfg.get("marker_burst_s", 0.7))
			var k := 1.0 - float(_bursts[i]) / maxf(life, 0.001)
			var r := lerpf(6.0, 40.0, k)
			var c := Color(accent.lerp(Color.WHITE, 0.4), 1.0 - k)
			var ring := PackedVector2Array([Vector2(mx, y0 + h * 0.5 - r), Vector2(mx + r, y0 + h * 0.5),
				Vector2(mx, y0 + h * 0.5 + r), Vector2(mx - r, y0 + h * 0.5), Vector2(mx, y0 + h * 0.5 - r)])
			draw_polyline(ring, c, 2.5, true)
