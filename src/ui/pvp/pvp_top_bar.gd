extends Control
## Bandeau haut du HUD PvP (Débordement, lot 5), style v3 fer forgé. Au centre : l'horloge du match (petite) et le
## temps des Brèches (grand quand elles sont ouvertes : c'est lui qui compte). De chaque côté une Foreuse en DEUX
## lectures séparées : ses PV (barre dans le cadre de fer `assets/ui/v3/hp_frame_1x.png`) et la PRESSION de sa moitié
## (crémaillère : un cran par monstre, butée au seuil de débordement en vigueur ; en mort subite la butée recule et
## les crans condamnés sont barrés). La crémaillère prévient : rouge d'alerte dès `warn_ratio` du seuil, battement à
## `beat_ratio`. Pendant le boss commun : mode compact (Foreuses de part et d'autre de la barre du boss, part des
## dégâts collée dessous, une seule ligne Brèche + horloge). Affichage seul : lit `state`, posé par
## `debordement_hud.gd` à chaque image. Réglages : `hud.json > pvp_hud`.
##
## `state` = {clock, sudden, breach_open, breach_warn, breach_left, boss_next, boss_on, boss_share, boss_touched,
##   mine: {ratio, notches}, theirs: {ratio, notches}, ally: Color, enemy: Color, compact (0 à 1)}

const Kit := preload("res://src/ui/pvp/pvp_forge_draw.gd")
const Model := preload("res://src/ui/pvp/pvp_hud_model.gd")
const HudModel := preload("res://src/ui/combat_hud_model.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const FRAME := "res://assets/ui/v3/hp_frame_1x.png"
## Rouge d'alerte : celui de la barre de vie basse du HUD de combat.
const ALERT := HudModel.HP_LOW_COLOR

var cfg: Dictionary = {}
var state: Dictionary = {}
var _pal: Dictionary
var _frame: Texture2D
var _box: StyleBoxTexture
var _time := 0.0
var _last_ratio := {"mine": 1.0, "theirs": 1.0}
var _flash := {"mine": 0.0, "theirs": 0.0}


func _ready() -> void:
	name = "PvpTopBar"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_pal = Kit.palette(cfg)
	_frame = load(FRAME) as Texture2D


func _process(delta: float) -> void:
	_time += delta
	var g: Dictionary = cfg.get("gauge", {})
	for side: String in ["mine", "theirs"]:
		var r := float((state.get(side, {}) as Dictionary).get("ratio", 1.0))
		if r < float(_last_ratio[side]) - 0.0005:
			_flash[side] = float(g.get("hit_flash_s", 0.3))
		_last_ratio[side] = r
		_flash[side] = maxf(float(_flash[side]) - delta, 0.0)
	queue_redraw()


func _compact() -> bool:
	return float(state.get("compact", 0.0)) > 0.5


## Rectangle (px) de la jauge d'un côté. En mode compact (boss commun) : à côté de la barre du boss.
func gauge_rect(side: String) -> Rect2:
	var g: Dictionary = cfg.get("gauge", {})
	var cx := size.x * 0.5
	var top := float(cfg.get("top_px", 16.0))
	if _compact():
		var c: Dictionary = cfg.get("compact", {})
		var half := float(c.get("boss_half_px", 380.0))
		var w := clampf(cx - half - float(c.get("side_px", 270.0)), float(c.get("gauge_min_px", 140.0)), float(c.get("gauge_max_px", 300.0)))
		var x := cx - half - w if side == "mine" else cx + half
		return Rect2(x, float(c.get("gauge_top_px", 34.0)), w, 84.0)
	var w := float(g.get("width_px", 360.0))
	var gap := float(g.get("gap_px", 170.0))
	return Rect2(cx - gap - w if side == "mine" else cx + gap, top, w, 130.0)


## Rectangle de l'horloge et de la ligne des Brèches.
func clock_rect() -> Rect2:
	var gap := float((cfg.get("gauge", {}) as Dictionary).get("gap_px", 170.0))
	if _compact():
		var c: Dictionary = cfg.get("compact", {})
		return Rect2(size.x * 0.5 - gap, float(c.get("line_top_px", 158.0)), gap * 2.0, 40.0)
	return Rect2(size.x * 0.5 - gap + 8.0, float(cfg.get("top_px", 16.0)) - 8.0, gap * 2.0 - 16.0, 130.0)


## Bas de tout le bandeau (px) : ≤ `compact.max_bottom_px` pendant le boss commun.
func stack_bottom() -> float:
	return maxf(clock_rect().end.y, gauge_rect("mine").end.y)


func _draw() -> void:
	if state.is_empty():
		return
	_draw_veil()
	if _compact():
		_draw_boss_share()
		_draw_compact_line()
	else:
		_draw_clock()
	_draw_gauge("mine")
	_draw_gauge("theirs")


## Voile sombre derrière le bandeau : le texte reste lisible sur un ciel clair.
func _draw_veil() -> void:
	var h := stack_bottom() + 26.0
	var a := float(cfg.get("veil_alpha", 0.35))
	var steps := 12
	for i in steps:
		var t := float(i) / float(steps)
		draw_rect(Rect2(0.0, h * t, size.x, h / float(steps) + 1.0), Color(0, 0, 0, a * (1.0 - t)))


func _breach_text() -> Array:
	var left := float(state.get("breach_left", 0.0))
	if bool(state.get("breach_open", false)):
		return [tr("pvp.hud.breach_open_label"), tr("pvp.hud.seconds").format({"s": ceili(left)})]
	if int(state.get("boss_next", -1)) >= 0:
		return [tr("pvp.hud.breach_boss_label"), Model.clock_text(left)]
	return [tr("pvp.hud.breach_in_label"), Model.clock_text(left)]


func _herse_alpha() -> float:
	if not (bool(state.get("breach_open", false)) or bool(state.get("breach_warn", false))):
		return 1.0
	# seule l'icône bat (0,8 à 1) : le compte à rebours reste à pleine opacité
	return 0.9 + 0.1 * sin(_time * TAU * float((cfg.get("clock", {}) as Dictionary).get("warn_pulse_hz", 2.0)))


func _draw_clock() -> void:
	var c: Dictionary = cfg.get("clock", {})
	var r := clock_rect()
	var ink: Color = _pal["ink"]
	var sudden := bool(state.get("sudden", false))
	var open := bool(state.get("breach_open", false))
	var title := UiFonts.celeste_title()
	var tech := UiFonts.celeste_tech()
	var cx := r.get_center().x
	var clock_txt := Model.clock_text(float(state.get("clock", 0.0)))
	var clock_col := ALERT.lerp(ink, 0.25) if sudden else ink
	var parts := _breach_text()
	var icon := float(c.get("icon_px", 30.0))
	var label_px := int(c.get("label_px", 22))
	var y := r.position.y
	if open:
		# Brèche ouverte : son compte à rebours est le grand chiffre, l'horloge passe dessous
		var big := int(c.get("breach_open_px", 56))
		var tw := Kit.text_width(title, str(parts[1]), big)
		var x := cx - (icon + 12.0 + tw) * 0.5
		Kit.glyph(self, "herse_open", Rect2(x, y + float(big) * 0.34, icon, icon), Color(ink, _herse_alpha()))
		Kit.text(self, title, Vector2(x + icon + 12.0, y), str(parts[1]), big, ink)
		y += float(big) * 1.2
		Kit.rule(self, Vector2(cx, y), 96.0, ALERT if sudden else (_pal["brass"] as Color))
		y += 8.0
		var small := int(c.get("clock_small_px", 24))
		var line := str(parts[0]) + "   " + clock_txt
		Kit.text(self, tech, Vector2(r.position.x, y), line, small, Color(clock_col, 0.95), HORIZONTAL_ALIGNMENT_CENTER, r.size.x)
		y += float(small) * 1.3
	else:
		var px := int(c.get("size_px", 44))
		Kit.text(self, title, Vector2(r.position.x, y), clock_txt, px, clock_col, HORIZONTAL_ALIGNMENT_CENTER, r.size.x)
		y += float(px) * 1.3
		Kit.rule(self, Vector2(cx, y), 96.0, ALERT if sudden else (_pal["brass"] as Color))
		y += 8.0
		var bpx := int(c.get("breach_px", 30))
		var lw := Kit.text_width(tech, str(parts[0]), label_px)
		var nw := Kit.text_width(title, str(parts[1]), bpx)
		var x := cx - (icon + 10.0 + lw + 10.0 + nw) * 0.5
		Kit.glyph(self, "herse", Rect2(x, y + 3.0, icon, icon), Color(ink, _herse_alpha()))
		Kit.text(self, tech, Vector2(x + icon + 10.0, y + (float(bpx) - float(label_px)) * 0.9), str(parts[0]), label_px, ink)
		Kit.text(self, title, Vector2(x + icon + 20.0 + lw, y - 2.0), str(parts[1]), bpx, ink)
		y += float(bpx) * 1.25
	if sudden:
		Kit.text(self, tech, Vector2(r.position.x - 60.0, y + 2.0), tr("pvp.hud.sudden_tag"), int(c.get("sudden_px", 28)), ALERT.lerp(ink, 0.25),
			HORIZONTAL_ALIGNMENT_CENTER, r.size.x + 120.0)


## Mode compact : une seule ligne sous la part des dégâts — herse, temps des Brèches, horloge.
func _draw_compact_line() -> void:
	var c: Dictionary = cfg.get("clock", {})
	var r := clock_rect()
	var ink: Color = _pal["ink"]
	var title := UiFonts.celeste_title()
	var px := int((cfg.get("compact", {}) as Dictionary).get("line_px", 30))
	var parts := _breach_text()
	var clock_txt := Model.clock_text(float(state.get("clock", 0.0)))
	var icon := float(c.get("icon_px", 30.0)) - 4.0
	var bw := Kit.text_width(title, str(parts[1]), px)
	var cw := Kit.text_width(title, clock_txt, px)
	var x := r.get_center().x - (icon + 10.0 + bw + 44.0 + cw) * 0.5
	Kit.glyph(self, "herse_open" if bool(state.get("breach_open", false)) else "herse", Rect2(x, r.position.y + 5.0, icon, icon),
		Color(ink, _herse_alpha()))
	Kit.text(self, title, Vector2(x + icon + 10.0, r.position.y), str(parts[1]), px, ink)
	Kit.rivet(self, Vector2(x + icon + 10.0 + bw + 22.0, r.position.y + float(px) * 0.66), 4.0, _pal["brass"])
	Kit.text(self, title, Vector2(x + icon + 10.0 + bw + 44.0, r.position.y), clock_txt, px,
		ALERT.lerp(ink, 0.25) if bool(state.get("sudden", false)) else Color(ink, 0.85))


func _draw_gauge(side: String) -> void:
	var g: Dictionary = cfg.get("gauge", {})
	var st: Dictionary = state.get(side, {})
	var mine := side == "mine"
	var compact := _compact()
	var team: Color = state.get("ally" if mine else "enemy", Color.WHITE)
	var ink: Color = _pal["ink"]
	var r := gauge_rect(side)
	var title_px := int(g.get("title_px", 22))
	var value_px := int(g.get("value_px", 34)) - (6 if compact else 0)
	var ratio := clampf(float(st.get("ratio", 1.0)), 0.0, 1.0)
	# ligne de titre : forme d'équipe + nom (masqué en mode compact), PV en % à l'autre bout (côté horloge)
	var shape := Rect2(r.position.x if mine else r.end.x - 26.0, r.position.y + 4.0, 26.0, 28.0)
	Kit.team_shape(self, mine, shape, team)
	if not compact:
		var name_txt := tr("pvp.hud.my_drill") if mine else tr("pvp.hud.their_drill")
		var tech := UiFonts.celeste_tech()
		if mine:
			Kit.text(self, tech, Vector2(r.position.x + 36.0, r.position.y + 5.0), name_txt, title_px, team)
		else:
			Kit.text(self, tech, Vector2(r.position.x, r.position.y + 5.0), name_txt, title_px, team,
				HORIZONTAL_ALIGNMENT_RIGHT, r.size.x - 36.0)
	var pct := tr("pvp.hud.percent").format({"n": ceili(ratio * 100.0)})
	Kit.text(self, UiFonts.celeste_title(), Vector2(r.position.x, r.position.y - (6.0 if not compact else 2.0)), pct, value_px, ink,
		HORIZONTAL_ALIGNMENT_RIGHT if mine else HORIZONTAL_ALIGNMENT_LEFT, r.size.x)
	# barre de PV dans le cadre de fer v3
	var bar_h := float(g.get("bar_h_px", 28.0)) - (6.0 if compact else 0.0)
	var bar := Rect2(r.position.x, r.position.y + (36.0 if compact else 42.0), r.size.x, bar_h)
	var inner := bar.grow_individual(-7.0, -6.0, -7.0, -6.0)
	draw_rect(inner, Color(0.03, 0.025, 0.02, 0.92))
	var fill := inner
	fill.size.x = inner.size.x * ratio
	if not mine:
		fill.position.x = inner.end.x - fill.size.x   # la barre adverse se vide vers l'extérieur, en miroir
	var flash := float(_flash[side]) / maxf(float(g.get("hit_flash_s", 0.3)), 0.01)
	draw_rect(fill, team.lerp(Color.WHITE, 0.6 * flash))
	draw_rect(Rect2(fill.position, Vector2(fill.size.x, fill.size.y * 0.42)), Color(1, 1, 1, 0.2))
	draw_rect(Rect2(fill.position + Vector2(0.0, fill.size.y * 0.6), Vector2(fill.size.x, fill.size.y * 0.4)), Color(0, 0, 0, 0.3))
	if _frame != null:
		draw_style_box(_frame_box(), bar)
	_draw_rack(side, Rect2(r.position.x, bar.end.y + 9.0, r.size.x, float(g.get("notch_h_px", 18.0)) - (4.0 if compact else 0.0)), team)


func _frame_box() -> StyleBoxTexture:
	if _box == null:
		_box = StyleBoxTexture.new()
		_box.texture = _frame
		_box.texture_margin_left = 12.0
		_box.texture_margin_right = 12.0
		_box.texture_margin_top = 6.0
		_box.texture_margin_bottom = 6.0
	return _box


## Niveau d'alerte de la pression : 0 calme, 1 dès `warn_ratio` du seuil (rouge), 2 dès `beat_ratio` (battement),
## 3 = déborde. `notches` = `Rules.pressure_notches`.
static func pressure_level(notches: Dictionary, gauge_cfg: Dictionary) -> int:
	var limit := maxi(int(notches.get("limit", 1)), 1)
	var share := float(int(notches.get("count", 0))) / float(limit)
	if bool(notches.get("overflowing", false)) or int(notches.get("over", 0)) > 0:
		return 3
	if share >= float(gauge_cfg.get("beat_ratio", 0.9)):
		return 2
	if share >= float(gauge_cfg.get("warn_ratio", 0.75)):
		return 1
	return 0


## Crémaillère de pression : `total` dents ; pleines = monstres vivants, butée après la dent `limit`.
func _draw_rack(side: String, r: Rect2, team: Color) -> void:
	var g: Dictionary = cfg.get("gauge", {})
	var n: Dictionary = (state.get(side, {}) as Dictionary).get("notches", {})
	var total := maxi(int(n.get("total", 22)), 1)
	var limit := int(n.get("limit", total))
	var filled := int(n.get("filled", 0))
	var over := int(n.get("over", 0))
	var mine := side == "mine"
	var ink: Color = _pal["ink"]
	var label_px := int(g.get("label_px", 22))
	var pitch := r.size.x / float(total)
	var tooth_w := maxf(pitch - (4.0 if pitch > 10.0 else 2.0), 2.0)
	var slant := 5.0 if pitch > 10.0 else 2.0
	var level := pressure_level(n, g)
	var hz := float(g.get("over_pulse_hz", 2.0)) if level == 3 else float(g.get("beat_hz", 1.0))
	var pulse := 0.5 + 0.5 * sin(_time * TAU * hz) if level >= 2 else 0.0
	# pleine = mal : dès l'alerte, les crans quittent la couleur d'équipe (celle de la barre de PV) pour le rouge
	var full_col := team if level == 0 else ALERT
	draw_line(Vector2(r.position.x, r.end.y + 1.0), Vector2(r.end.x, r.end.y + 1.0), _pal["iron_light"], 2.0)
	for i in total:
		# la crémaillère se remplit depuis l'extérieur vers l'horloge, des deux côtés
		var k := i if mine else total - 1 - i
		var x := r.position.x + pitch * float(k) + 1.0
		var dir := slant if mine else -slant
		var pts: PackedVector2Array
		if dir < 0.0:
			pts = PackedVector2Array([Vector2(x, r.position.y), Vector2(x + tooth_w, r.position.y),
				Vector2(x + tooth_w + slant, r.end.y), Vector2(x + slant, r.end.y)])
		else:
			pts = PackedVector2Array([Vector2(x + slant, r.position.y), Vector2(x + tooth_w + slant, r.position.y),
				Vector2(x + tooth_w, r.end.y), Vector2(x, r.end.y)])
		if i >= limit:
			# cran condamné (mort subite) : vide, barré
			draw_colored_polygon(pts, Color(_pal["iron_dark"] as Color, 0.55))
			draw_line(pts[0], pts[2], Color(_pal["iron_light"] as Color, 0.8), 1.5, true)
		elif i < filled:
			draw_colored_polygon(pts, full_col.lerp(Color.WHITE, 0.5 * pulse))
			draw_line(pts[0], pts[1], Color(1, 1, 1, 0.35), 1.0)
		else:
			draw_colored_polygon(pts, Color(_pal["iron_dark"] as Color, 0.85))
			if pitch > 10.0:
				draw_polyline(PackedVector2Array([pts[0], pts[1], pts[2], pts[3], pts[0]]), Color(_pal["iron_light"] as Color, 0.75), 1.0, true)
	# butée du seuil en vigueur : un fer après la dernière dent permise, coiffé d'un rivet
	var stop_x := r.position.x + pitch * float(limit) if mine else r.end.x - pitch * float(limit)
	stop_x = clampf(stop_x, r.position.x + 2.0, r.end.x - 2.0)
	draw_line(Vector2(stop_x, r.position.y - 6.0), Vector2(stop_x, r.end.y + 6.0), ink, 3.0)
	Kit.rivet(self, Vector2(stop_x, r.position.y - 8.0), 4.5, ink)
	if _compact():
		return
	# légende : « PRESSION 15 / SEUIL 22 », et « DÉBORDE +3 » quand la moitié déborde
	# quand la moitié déborde, la légende se réduit aux chiffres : « DÉBORDE +n » prend la place
	var label := tr("pvp.hud.pressure_short" if over > 0 else "pvp.hud.pressure").format({"n": int(n.get("count", filled + over)), "max": limit})
	var font := UiFonts.celeste_number()
	var y := r.end.y + 8.0
	var align := HORIZONTAL_ALIGNMENT_LEFT if mine else HORIZONTAL_ALIGNMENT_RIGHT
	var label_col := Color(ink, 0.9) if level == 0 else ALERT.lerp(ink, 0.35)
	Kit.text(self, font, Vector2(r.position.x, y), label, label_px, label_col, align, r.size.x)
	if over > 0:
		var txt := tr("pvp.hud.overflowing").format({"n": over})
		Kit.text(self, UiFonts.celeste_tech(), Vector2(r.position.x, y - 2.0), txt, int(g.get("over_px", 26)), ALERT.lerp(Color.WHITE, 0.6 * pulse),
			HORIZONTAL_ALIGNMENT_RIGHT if mine else HORIZONTAL_ALIGNMENT_LEFT, r.size.x)


## Part des dégâts au boss commun : une seule barre collée sous la barre du boss, nous à gauche (froid, écusson), eux
## à droite (cuivre, losange) ; le trait du milieu dit qui l'emporte.
func _draw_boss_share() -> void:
	var b: Dictionary = cfg.get("boss_share", {})
	var c: Dictionary = cfg.get("compact", {})
	var w := float(b.get("width_px", 560.0))
	var h := float(b.get("height_px", 14.0))
	var px := int(b.get("text_px", 20))
	var share := clampf(float(state.get("boss_share", 0.5)), 0.0, 1.0)
	var ally: Color = state.get("ally", Color.WHITE)
	var enemy: Color = state.get("enemy", Color.WHITE)
	var ink: Color = _pal["ink"]
	var y := float(c.get("share_top_px", 136.0))
	var r := Rect2(size.x * 0.5 - w * 0.5, y, w, h)
	draw_rect(r.grow(3.0), Color(_pal["iron"] as Color, 1.0))
	draw_rect(r, Color(_pal["iron_dark"] as Color, 0.95))
	var a := 1.0 if bool(state.get("boss_touched", false)) else 0.35
	draw_rect(Rect2(r.position, Vector2(w * share - 1.5, h)), Color(ally, a))
	draw_rect(Rect2(r.position + Vector2(w * share + 1.5, 0.0), Vector2(w * (1.0 - share) - 1.5, h)), Color(enemy, a))
	draw_rect(Rect2(r.position, Vector2(w, h * 0.4)), Color(1, 1, 1, 0.14))
	draw_line(Vector2(r.get_center().x, r.position.y - 6.0), Vector2(r.get_center().x, r.end.y + 6.0), ink, 2.0)
	Kit.team_shape(self, true, Rect2(r.position.x - 34.0, y - 5.0, 22.0, 24.0), ally)
	Kit.team_shape(self, false, Rect2(r.end.x + 12.0, y - 5.0, 22.0, 24.0), enemy)
	var num := UiFonts.celeste_number()
	var mine_pct := roundi(share * 100.0)
	Kit.text(self, num, Vector2(r.position.x - 140.0, y - 7.0), tr("pvp.hud.percent").format({"n": mine_pct}), px, ally,
		HORIZONTAL_ALIGNMENT_RIGHT, 98.0)
	Kit.text(self, num, Vector2(r.end.x + 42.0, y - 7.0), tr("pvp.hud.percent").format({"n": 100 - mine_pct}), px, enemy)
