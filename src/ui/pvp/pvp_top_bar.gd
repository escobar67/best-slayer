extends Control
## Bandeau haut du HUD PvP (Débordement ; HUD PvP v2 du 2026-12-17, liste finale du juge extérieur), au style du HUD de
## combat v3 du même écran (cadre de vie `assets/ui/v3/hp_frame_1x.png`), sans ornement propre au PvP.
## - Centre : UN seul chrono. Hors Brèche, l'horloge du match et dessous la herse + le temps avant les Brèches (sans les
##   mots ; « BOSS » à côté quand la prochaine Brèche ouvre sur le boss commun). Brèche ouverte : son grand « 45 s »
##   (herse levée), l'horloge passe en petit dessous. Mort subite : horloge rouge et « MORT SUBITE ».
## - De chaque côté, resserrée vers l'horloge : une Foreuse sans titre (forme d'équipe à l'extérieur, PV en % côté
##   horloge, « +n » rouge quand sa moitié déborde), sa barre de PV et sa crémaillère de PRESSION (un cran par monstre,
##   butée au seuil en vigueur ; mort subite : crans condamnés barrés ; rouge dès `warn_ratio`, battement à `beat_ratio`).
## - Sous chaque jauge, une pastille par joueur de cette équipe (hors soi) : nom du héros, petite barre de vie pour un
##   allié, « À TERRE » et forme évidée pour un héros à terre, dans les deux camps.
## - Boss commun : mode compact (jauges de part et d'autre de la barre du boss, jamais sous la série du HUD de combat,
##   part des dégâts dessous, une ligne herse + horloge).
## Affichage seul : lit `state`, posé par `debordement_hud.gd` à chaque image. Réglages : `hud.json > pvp_hud`.
##
## `state` = {clock, sudden, breach_open, breach_warn, breach_left, boss_next, boss_on, boss_share, boss_touched,
##   mine: {ratio, notches}, theirs: {ratio, notches}, ally: Color, enemy: Color, compact (0 à 1),
##   roster: [{name, ally, ratio, down}]}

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


## Mesures de la jauge selon le mode : {bar_top, bar_h, notch_h, value_px, shape}.
func _dims() -> Dictionary:
	var g: Dictionary = cfg.get("compact", {}) if _compact() else cfg.get("gauge", {})
	return {"bar_top": float(g.get("bar_top_px", 38.0)), "bar_h": float(g.get("bar_h_px", 26.0)),
		"notch_h": float(g.get("notch_h_px", 16.0)), "value_px": int(g.get("value_px", 30)), "shape": float(g.get("shape_px", 26.0))}


## Rectangle (px) de la jauge d'un côté (forme, %, barre de PV, crémaillère). En mode compact (boss commun) : contre la
## barre du boss, sans entrer dans la place réservée à la série du HUD de combat (`compact.left_reserve_px`).
func gauge_rect(side: String) -> Rect2:
	var cx := size.x * 0.5
	var d := _dims()
	var h := float(d["bar_top"]) + float(d["bar_h"]) + 8.0 + float(d["notch_h"]) + 2.0
	if _compact():
		var c: Dictionary = cfg.get("compact", {})
		var half := float(c.get("boss_half_px", 380.0))
		var gap := float(c.get("gauge_gap_px", 8.0))
		var w := clampf(cx - half - gap - float(c.get("left_reserve_px", 300.0)), float(c.get("gauge_min_px", 110.0)),
			float(c.get("gauge_max_px", 300.0)))
		var x := cx - half - gap - w if side == "mine" else cx + half + gap
		return Rect2(x, float(c.get("gauge_top_px", 30.0)), w, h)
	var g: Dictionary = cfg.get("gauge", {})
	var w := float(g.get("width_px", 280.0))
	var gap := float(g.get("gap_px", 150.0))
	return Rect2(cx - gap - w if side == "mine" else cx + gap, float(cfg.get("top_px", 16.0)), w, h)


## Rangée des pastilles des joueurs sous la jauge `side`. En mode compact, celle de l'adversaire peut s'étendre vers
## l'extérieur (droite, place libre) jusqu'à `players.compact_min_px` ; la nôtre reste sous sa jauge (la série est à
## gauche).
func players_rect(side: String) -> Rect2:
	var p: Dictionary = cfg.get("players", {})
	var g := gauge_rect(side)
	var w := g.size.x
	if _compact() and side == "theirs":
		w = maxf(w, float(p.get("compact_min_px", 260.0)))
	return Rect2(g.position.x, g.end.y + float(p.get("gap_y_px", 8.0)), w, float(p.get("height_px", 28.0)))


## Rectangle de l'horloge et de la ligne des Brèches.
func clock_rect() -> Rect2:
	var gap := float((cfg.get("gauge", {}) as Dictionary).get("gap_px", 150.0))
	if _compact():
		var c: Dictionary = cfg.get("compact", {})
		return Rect2(size.x * 0.5 - gap, float(c.get("line_top_px", 158.0)), gap * 2.0, 34.0)
	return Rect2(size.x * 0.5 - gap + 8.0, float(cfg.get("top_px", 16.0)) - 8.0, gap * 2.0 - 16.0,
		float((cfg.get("clock", {}) as Dictionary).get("height_px", 136.0)))


## Bas de tout le bandeau (px) : ≤ `compact.max_bottom_px` pendant le boss commun.
func stack_bottom() -> float:
	return maxf(clock_rect().end.y, maxf(players_rect("mine").end.y, players_rect("theirs").end.y))


func _draw() -> void:
	if state.is_empty():
		return
	_draw_veil()
	if _compact():
		_draw_boss_share()
		_draw_compact_line()
	else:
		_draw_clock()
	for side: String in ["mine", "theirs"]:
		_draw_gauge(side)
		_draw_players(side)


## Voile sombre derrière le bandeau : le texte reste lisible sur un ciel clair.
func _draw_veil() -> void:
	var h := stack_bottom() + 26.0
	var a := float(cfg.get("veil_alpha", 0.35))
	var steps := 12
	for i in steps:
		var t := float(i) / float(steps)
		draw_rect(Rect2(0.0, h * t, size.x, h / float(steps) + 1.0), Color(0, 0, 0, a * (1.0 - t)))


func _herse_alpha() -> float:
	if not (bool(state.get("breach_open", false)) or bool(state.get("breach_warn", false))):
		return 1.0
	# seule l'icône bat (0,8 à 1) : le compte à rebours reste à pleine opacité
	return 0.9 + 0.1 * sin(_time * TAU * float((cfg.get("clock", {}) as Dictionary).get("warn_pulse_hz", 2.0)))


## Vrai quand la prochaine Brèche ouvre sur le boss commun (11:30, 17:30) et qu'elle n'est pas encore ouverte.
func boss_next() -> bool:
	return int(state.get("boss_next", -1)) >= 0 and not bool(state.get("breach_open", false))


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
	var left := float(state.get("breach_left", 0.0))
	var icon := float(c.get("icon_px", 30.0))
	var y := r.position.y
	var rule_col := Color(ALERT, 0.8) if sudden else Color(ink, 0.45)
	if open:
		# Brèche ouverte : son compte à rebours est le seul grand chiffre ; l'horloge passe en petit dessous
		var big := int(c.get("breach_open_px", 56))
		var txt := tr("pvp.hud.seconds").format({"s": ceili(left)})
		var tw := Kit.text_width(title, txt, big)
		var x := cx - (icon + 12.0 + tw) * 0.5
		Kit.glyph(self, "herse_open", Rect2(x, y + float(big) * 0.34, icon, icon), Color(ink, _herse_alpha()))
		Kit.text(self, title, Vector2(x + icon + 12.0, y), txt, big, ink)
		y += float(big) * 1.2
		Kit.rule(self, Vector2(cx, y), 96.0, rule_col)
		y += 8.0
		var small := int(c.get("clock_small_px", 24))
		Kit.text(self, title, Vector2(r.position.x, y), clock_txt, small, Color(clock_col, 0.9), HORIZONTAL_ALIGNMENT_CENTER, r.size.x)
		y += float(small) * 1.3
	else:
		var px := int(c.get("size_px", 44))
		Kit.text(self, title, Vector2(r.position.x, y), clock_txt, px, clock_col, HORIZONTAL_ALIGNMENT_CENTER, r.size.x)
		y += float(px) * 1.3
		Kit.rule(self, Vector2(cx, y), 96.0, rule_col)
		y += 8.0
		# herse + temps avant les Brèches, sans les mots ; « BOSS » quand elles ouvrent sur le boss commun
		var bpx := int(c.get("breach_px", 30))
		var num := Model.clock_text(left)
		var nw := Kit.text_width(title, num, bpx)
		var boss := tr("pvp.hud.boss_sign") if boss_next() else ""
		var label_px := int(c.get("label_px", 20))
		var bw := Kit.text_width(tech, boss, label_px) + 12.0 if boss != "" else 0.0
		var x := cx - (icon + 10.0 + nw + bw) * 0.5
		Kit.glyph(self, "herse", Rect2(x, y + 3.0, icon, icon), Color(ink, _herse_alpha()))
		Kit.text(self, title, Vector2(x + icon + 10.0, y - 2.0), num, bpx, ink)
		if boss != "":
			Kit.text(self, tech, Vector2(x + icon + 22.0 + nw, y + (float(bpx) - float(label_px)) * 0.7), boss, label_px, ink)
		y += float(bpx) * 1.25
	if sudden:
		Kit.text(self, tech, Vector2(r.position.x - 60.0, y + 2.0), tr("pvp.hud.sudden_tag"), int(c.get("sudden_px", 28)),
			ALERT.lerp(ink, 0.25), HORIZONTAL_ALIGNMENT_CENTER, r.size.x + 120.0)


## Mode compact : une seule ligne sous la part des dégâts — herse, temps des Brèches, horloge.
func _draw_compact_line() -> void:
	var c: Dictionary = cfg.get("clock", {})
	var r := clock_rect()
	var ink: Color = _pal["ink"]
	var title := UiFonts.celeste_title()
	var px := int((cfg.get("compact", {}) as Dictionary).get("line_px", 30))
	var open := bool(state.get("breach_open", false))
	var left := float(state.get("breach_left", 0.0))
	var breach_txt := tr("pvp.hud.seconds").format({"s": ceili(left)}) if open else Model.clock_text(left)
	var clock_txt := Model.clock_text(float(state.get("clock", 0.0)))
	var icon := float(c.get("icon_px", 30.0)) - 4.0
	var bw := Kit.text_width(title, breach_txt, px)
	var cw := Kit.text_width(title, clock_txt, px)
	var x := r.get_center().x - (icon + 10.0 + bw + 36.0 + cw) * 0.5
	Kit.glyph(self, "herse_open" if open else "herse", Rect2(x, r.position.y + 5.0, icon, icon), Color(ink, _herse_alpha()))
	Kit.text(self, title, Vector2(x + icon + 10.0, r.position.y), breach_txt, px, ink)
	draw_circle(Vector2(x + icon + 10.0 + bw + 18.0, r.position.y + float(px) * 0.66), 2.5, Color(ink, 0.6))
	Kit.text(self, title, Vector2(x + icon + 10.0 + bw + 36.0, r.position.y), clock_txt, px,
		ALERT.lerp(ink, 0.25) if bool(state.get("sudden", false)) else Color(ink, 0.85))


func _draw_gauge(side: String) -> void:
	var g: Dictionary = cfg.get("gauge", {})
	var st: Dictionary = state.get(side, {})
	var mine := side == "mine"
	var d := _dims()
	var team: Color = state.get("ally" if mine else "enemy", Color.WHITE)
	var ink: Color = _pal["ink"]
	var r := gauge_rect(side)
	var ratio := clampf(float(st.get("ratio", 1.0)), 0.0, 1.0)
	# ligne du haut : forme d'équipe à l'extérieur, « +n » rouge à côté quand la moitié déborde, PV en % côté horloge
	var sp := float(d["shape"])
	var shape := Rect2(r.position.x if mine else r.end.x - sp, r.position.y + 2.0, sp, sp + 2.0)
	Kit.team_shape(self, mine, shape, team)
	var value_px := int(d["value_px"])
	var title := UiFonts.celeste_title()
	var over := int(((st.get("notches", {}) as Dictionary)).get("over", 0))
	if over > 0:
		var pulse := 0.5 + 0.5 * sin(_time * TAU * float(g.get("over_pulse_hz", 2.0)))
		var txt := tr("pvp.hud.over").format({"n": over})
		var ow := Kit.text_width(title, txt, value_px)
		var ox := shape.end.x + 10.0 if mine else shape.position.x - 10.0 - ow
		Kit.text(self, title, Vector2(ox, r.position.y - 4.0), txt, value_px, ALERT.lerp(ink, 0.25 * pulse))
	var pct := tr("pvp.hud.percent").format({"n": ceili(ratio * 100.0)})
	Kit.text(self, title, Vector2(r.position.x, r.position.y - 4.0), pct, value_px, ink,
		HORIZONTAL_ALIGNMENT_RIGHT if mine else HORIZONTAL_ALIGNMENT_LEFT, r.size.x)
	# barre de PV dans le cadre de fer v3 (celui de la vie du HUD de combat)
	var bar := Rect2(r.position.x, r.position.y + float(d["bar_top"]), r.size.x, float(d["bar_h"]))
	var inner := bar.grow_individual(-7.0, -6.0, -7.0, -6.0)
	draw_rect(inner, Color(0.03, 0.025, 0.02, 0.92))
	var fill := inner
	fill.size.x = inner.size.x * ratio
	if not mine:
		fill.position.x = inner.end.x - fill.size.x   # la barre adverse se vide vers l'extérieur, en miroir
	var flash := float(_flash[side]) / maxf(float(g.get("hit_flash_s", 0.3)), 0.01)
	draw_rect(fill, team.lerp(ink, 0.6 * flash))
	draw_rect(Rect2(fill.position, Vector2(fill.size.x, fill.size.y * 0.42)), Color(1, 1, 1, 0.2))
	draw_rect(Rect2(fill.position + Vector2(0.0, fill.size.y * 0.6), Vector2(fill.size.x, fill.size.y * 0.4)), Color(0, 0, 0, 0.3))
	if _frame != null:
		draw_style_box(_frame_box(), bar)
	_draw_rack(side, Rect2(r.position.x, bar.end.y + 8.0, r.size.x, float(d["notch_h"])), team)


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


## Crémaillère de pression : `total` dents ; pleines = monstres vivants, butée après la dent `limit`. Elle dit tout :
## pas de texte « PRESSION / SEUIL » à côté.
func _draw_rack(side: String, r: Rect2, team: Color) -> void:
	var g: Dictionary = cfg.get("gauge", {})
	var n: Dictionary = (state.get(side, {}) as Dictionary).get("notches", {})
	var total := maxi(int(n.get("total", 22)), 1)
	var limit := int(n.get("limit", total))
	var filled := int(n.get("filled", 0))
	var mine := side == "mine"
	var ink: Color = _pal["ink"]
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
			draw_colored_polygon(pts, full_col.lerp(ink, 0.5 * pulse))
			draw_line(pts[0], pts[1], Color(1, 1, 1, 0.35), 1.0)
		else:
			draw_colored_polygon(pts, Color(_pal["iron_dark"] as Color, 0.85))
			if pitch > 10.0:
				draw_polyline(PackedVector2Array([pts[0], pts[1], pts[2], pts[3], pts[0]]), Color(_pal["iron_light"] as Color, 0.75), 1.0, true)
	# butée du seuil en vigueur : un trait d'encre après la dernière dent permise
	var stop_x := r.position.x + pitch * float(limit) if mine else r.end.x - pitch * float(limit)
	stop_x = clampf(stop_x, r.position.x + 2.0, r.end.x - 2.0)
	draw_line(Vector2(stop_x, r.position.y - 6.0), Vector2(stop_x, r.end.y + 6.0), Color(0, 0, 0, 0.8), 5.0)
	draw_line(Vector2(stop_x, r.position.y - 6.0), Vector2(stop_x, r.end.y + 6.0), ink, 3.0)


## Libellé d'une pastille : nom du héros, suivi de « À TERRE » s'il est à terre ; « À TERRE » seul si la pastille est
## trop étroite pour les deux (l'état prime sur le nom).
func player_label(row: Dictionary, room: float) -> String:
	var name_s := str(row.get("name", ""))
	if not bool(row.get("down", false)):
		return Kit.fit_words(UiFonts.celeste_tech(), name_s, int((cfg.get("players", {}) as Dictionary).get("text_px", 18)), room)
	var both := name_s + "  " + tr("pvp.hud.down")
	var px := int((cfg.get("players", {}) as Dictionary).get("text_px", 18))
	return both if Kit.text_width(UiFonts.celeste_tech(), both, px) <= room else tr("pvp.hud.down")


## Largeur voulue d'une pastille (avant rétrécissement par `Model.players_layout`).
func player_width(row: Dictionary) -> float:
	var p: Dictionary = cfg.get("players", {})
	var px := int(p.get("text_px", 18))
	var label := str(row.get("name", "")) + ("  " + tr("pvp.hud.down") if bool(row.get("down", false)) else "")
	return float(p.get("shape_px", 16.0)) + 22.0 + Kit.text_width(UiFonts.celeste_tech(), label, px)


## Rectangles des pastilles de l'équipe `side` (dans l'ordre de `state.roster`).
func player_rects(side: String) -> Array[Rect2]:
	var rows := _rows(side)
	var widths: Array = rows.map(func(r: Dictionary) -> float: return player_width(r))
	return Model.players_layout(widths, players_rect(side), side == "theirs",
		float((cfg.get("players", {}) as Dictionary).get("gap_px", 8.0)))


func _rows(side: String) -> Array:
	return (state.get("roster", []) as Array).filter(func(r: Dictionary) -> bool: return bool(r.get("ally", false)) == (side == "mine"))


func _draw_players(side: String) -> void:
	var rows := _rows(side)
	if rows.is_empty():
		return
	var p: Dictionary = cfg.get("players", {})
	var px := int(p.get("text_px", 18))
	var sp := float(p.get("shape_px", 16.0))
	var mine := side == "mine"
	var ink: Color = _pal["ink"]
	var col: Color = state.get("ally" if mine else "enemy", Color.WHITE)
	var rects := player_rects(side)
	var font := UiFonts.celeste_tech()
	for i in rows.size():
		var row: Dictionary = rows[i]
		var r: Rect2 = rects[i]
		var down := bool(row.get("down", false))
		Kit.plate(self, r, 5.0, _pal, 0.9)
		Kit.team_shape(self, mine, Rect2(r.position.x + 6.0, r.position.y + (r.size.y - sp - 2.0) * 0.5 - (2.0 if mine else 0.0), sp,
			sp + 2.0), ALERT.lerp(ink, 0.3) if down else col, down)
		var tx := r.position.x + sp + 12.0
		var label := player_label(row, r.end.x - 6.0 - tx)
		var ty := r.position.y + (r.size.y - float(px) * 1.26) * 0.5 - (2.0 if mine else 0.0)
		Kit.text(self, font, Vector2(tx, ty), label, px, ALERT.lerp(ink, 0.3) if down else ink)
		if mine:
			# allié : petite barre de vie (rouge pleine quand il est à terre)
			var bar := Rect2(tx, r.end.y - 6.0, r.end.x - 6.0 - tx, 3.0)
			draw_rect(bar, Color(0, 0, 0, 0.75))
			if down:
				draw_rect(bar, Color(ALERT, 0.85))
			else:
				draw_rect(Rect2(bar.position, Vector2(bar.size.x * clampf(float(row.get("ratio", 1.0)), 0.0, 1.0), bar.size.y)), col)


## Part des dégâts au boss commun : une seule barre collée sous la barre du boss, nous à gauche (froid, écusson), eux
## à droite (losange) ; le trait du milieu dit qui l'emporte.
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
	draw_rect(r.grow(2.0), Color(0, 0, 0, 0.8))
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
