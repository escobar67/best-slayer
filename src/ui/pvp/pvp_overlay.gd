extends Control
## Calque du HUD PvP (Débordement, lot 5), style v3 fer forgé : bloc Rancune sur plaque (chausse-trape, montant, coût
## du prochain envoi, touche du menu en cabochon quand un envoi est payable, « +n » qui monte quand on en gagne),
## fiches d'équipe (écusson = allié, losange = adversaire ; un héros à terre est écrit « À TERRE », barre rouge),
## repères au-dessus des héros dessinés à l'écran (nets, jamais dédoublés ; un adversaire caché par le décor n'est pas
## montré), messages des zones de `pvp_message_feed.gd`, demande de confirmation d'un allié (centre bas, barre de
## temps) et liseré rouge en bord d'écran tant que notre moitié déborde. Affichage seul : lit `state` et `feed`.
## Réglages : `hud.json > pvp_hud`.
##
## `state` = {rancune, next: {price, wait_s}, key, curses: [String], menu_open, ally: Color, enemy: Color,
##   roster: [{name, ally, ratio, down}], markers: [{pos: Vector2, name, ally}], stack_bottom, overflowing,
##   confirm: {text, key, ratio} ou {}, menu_top (px, 0 = menu fermé)}

const Kit := preload("res://src/ui/pvp/pvp_forge_draw.gd")
const Model := preload("res://src/ui/pvp/pvp_hud_model.gd")
const HudModel := preload("res://src/ui/combat_hud_model.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const BEZEL := "res://assets/ui/v3/bezel.png"
const ALERT := HudModel.HP_LOW_COLOR

var cfg: Dictionary = {}
var state: Dictionary = {}
## File des messages (`pvp_message_feed.gd`).
var feed: RefCounted
var _pal: Dictionary
var _bezel: Texture2D
var _time := 0.0
## Gains de Rancune en cours d'affichage : [{amount, age}].
var _gains: Array = []
var _pulse := 0.0


func _ready() -> void:
	name = "PvpOverlay"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_pal = Kit.palette(cfg)
	_bezel = load(BEZEL) as Texture2D


## Retour visuel d'un gain de Rancune : « +n » qui monte et battement de l'icône.
func show_gain(amount: float) -> void:
	if amount < 0.5:
		return
	_gains.append({"amount": amount, "age": 0.0})
	if _gains.size() > 4:
		_gains.pop_front()
	_pulse = float((cfg.get("rancune", {}) as Dictionary).get("pulse_s", 0.35))


func _process(delta: float) -> void:
	_time += delta
	_pulse = maxf(_pulse - delta, 0.0)
	var life := float((cfg.get("rancune", {}) as Dictionary).get("gain_s", 1.2))
	for g: Dictionary in _gains:
		g["age"] = float(g["age"]) + delta
	_gains = _gains.filter(func(g: Dictionary) -> bool: return float(g["age"]) < life)
	queue_redraw()


## Rectangle du bloc Rancune (px) : icône et montant.
func rancune_rect() -> Rect2:
	var c: Dictionary = cfg.get("rancune", {})
	var icon := float(c.get("icon_px", 66.0))
	var w := float(c.get("width_px", 260.0))
	return Rect2(size.x - float(c.get("right_px", 70.0)) - w, size.y - float(c.get("bottom_px", 300.0)) - icon, w, icon)


## Plaque du bloc Rancune : icône, montant, prochain coût et touche.
func rancune_plate() -> Rect2:
	var r := rancune_rect()
	var label_px := float((cfg.get("rancune", {}) as Dictionary).get("label_px", 22))
	return Rect2(r.position.x - 14.0, r.position.y - 12.0, r.size.x + 28.0, r.size.y + 24.0 + label_px * 3.3)


## Rectangle d'une zone de messages, ligne `row` (0 = la plus prioritaire).
func zone_rect(zone: String, row: int) -> Rect2:
	var z: Dictionary = ((cfg.get("messages", {}) as Dictionary).get("zones", {}) as Dictionary).get(zone, {})
	var w := float(z.get("width_px", 900.0))
	var line := float(z.get("line_px", 40.0))
	match zone:
		"feed":
			# colonne de droite, sous les fiches d'équipe et sous la zone d'alerte : les lignes descendent
			var right := size.x - float((cfg.get("roster", {}) as Dictionary).get("right_px", 20.0))
			return Rect2(right - w, float(z.get("top_px", 366.0)) + line * float(row), w, line)
		"refusal":
			return Rect2(size.x * 0.5 - w * 0.5, size.y - float(z.get("bottom_px", 152.0)) - line, w, line)
		"guide":
			# colonne de gauche, sous la zone d'alerte : loin de l'horloge, des fiches (droite) et de la vie (bas gauche)
			return Rect2(float(z.get("left_px", 58.0)), float(z.get("top_px", 372.0)), w, guide_height(row))
	var top := float(z.get("top_px", 200.0))
	# pendant le boss commun, le bandeau compact descend : les zones du haut passent dessous
	var push := maxf(float(state.get("stack_bottom", 0.0)) + 14.0 - float(((cfg.get("messages", {}) as Dictionary).get("zones", {}) as Dictionary)
		.get("breach", {}).get("top_px", 168.0)), 0.0)
	return Rect2(size.x * 0.5 - w * 0.5, top + push + line * float(row), w, line)


## Hauteur (px) de la plaque de la consigne affichée en ligne `row` : titre + ses lignes de texte coupées au mot.
func guide_height(row: int) -> float:
	var z: Dictionary = ((cfg.get("messages", {}) as Dictionary).get("zones", {}) as Dictionary).get("guide", {})
	var lines: Array[Dictionary] = feed.call("lines", "guide") if feed != null else ([] as Array[Dictionary])
	var count := 1
	if row < lines.size():
		count = Kit.wrap_words(UiFonts.celeste_tech(), str(lines[row].get("title", "")), int(z.get("title_px", 26)),
			float(z.get("width_px", 470.0)) - 38.0).size()
	return 24.0 + float(z.get("sub_px", 18)) * 1.3 + float(z.get("line_px", 34.0)) * float(maxi(count, 1))


func _draw() -> void:
	if state.is_empty():
		return
	if bool(state.get("overflowing", false)):
		_draw_edge()
	_draw_markers()
	_draw_roster()
	_draw_rancune()
	if feed != null:
		for zone: String in ["breach", "feed", "refusal", "guide", "alert"]:
			var lines: Array[Dictionary] = feed.call("lines", zone)
			for i in lines.size():
				_draw_message(zone, i, lines[i])
	_draw_confirm()


## Liseré rouge en bord d'écran : notre moitié déborde (reste après le repli du bandeau d'alerte).
func _draw_edge() -> void:
	var w := float(cfg.get("edge_px", 26.0))
	var beat := 0.55 + 0.45 * sin(_time * TAU)
	var steps := 8
	for i in steps:
		var t := float(i) / float(steps)
		var a := 0.42 * beat * (1.0 - t) * (1.0 - t)
		var d := w * t
		var th := w / float(steps) + 1.0
		draw_rect(Rect2(d, 0.0, th, size.y), Color(ALERT, a))
		draw_rect(Rect2(size.x - d - th, 0.0, th, size.y), Color(ALERT, a))
		draw_rect(Rect2(0.0, size.y - d - th, size.x, th), Color(ALERT, a))


func _tone(e: Dictionary) -> Color:
	match str(e.get("tone", "")):
		"ally":
			return state.get("ally", Color.WHITE)
		"enemy":
			return state.get("enemy", Color.WHITE)
		"alert":
			return ALERT
	return _pal["ink"]


func _draw_message(zone: String, row: int, e: Dictionary) -> void:
	var z: Dictionary = ((cfg.get("messages", {}) as Dictionary).get("zones", {}) as Dictionary).get(zone, {})
	var a := float(feed.call("alpha_of", e))
	var r := zone_rect(zone, row)
	var title_px := int(z.get("title_px", 24))
	var sub_px := int(z.get("sub_px", 18))
	var col := _tone(e)
	var ink: Color = _pal["ink"]
	var title := str(e.get("title", ""))
	var sub := str(e.get("sub", ""))
	var tone := str(e.get("tone", ""))
	match zone:
		"alert":
			# grand, central : voile sombre, deux filets à rivet, titre en Cormorant TOUJOURS en encre ; la teinte
			# (rouge d'alerte, froid, cuivre) ne porte que les filets
			var veil := Rect2(r.position.x, r.position.y - 10.0, r.size.x, r.size.y + 20.0)
			var steps := 24
			for i in steps:
				var t := float(i) / float(steps - 1)
				var k := 1.0 - absf(t * 2.0 - 1.0)
				draw_rect(Rect2(veil.position.x + veil.size.x * float(i) / float(steps), veil.position.y, veil.size.x / float(steps) + 1.0,
					veil.size.y), Color(0, 0, 0, 0.62 * a * smoothstep(0.0, 0.6, k)))
			var cx := r.get_center().x
			for y: float in [veil.position.y, veil.end.y]:
				Kit.rule(self, Vector2(cx, y), 380.0, Color(col, a), 2.0)
			var font := UiFonts.celeste_title()
			var tw := Kit.text_width(font, title, title_px)
			if bool(e.get("shield", false)):
				Kit.team_shape(self, true, Rect2(cx - tw * 0.5 - 56.0, r.position.y + float(title_px) * 0.28, 36.0, 40.0),
					Color(state.get("ally", ink) as Color, a))
			Kit.text(self, font, Vector2(r.position.x, r.position.y + 2.0), title, title_px, Color(ink, a), HORIZONTAL_ALIGNMENT_CENTER, r.size.x)
			if sub != "":
				Kit.text(self, UiFonts.celeste_tech(), Vector2(r.position.x, r.position.y + float(title_px) * 1.22), sub, sub_px,
					Color(ink, 0.9 * a), HORIZONTAL_ALIGNMENT_CENTER, r.size.x)
		"guide":
			# consigne de première partie : plaque sombre, filet de laiton à gauche, « CONSIGNE » en petit, texte en
			# encre sur une à trois lignes coupées au mot (jamais de couleur réservée : c'est une aide, pas une alerte)
			var font := UiFonts.celeste_tech()
			var brass: Color = _pal.get("brass", ink)
			var pad := 16.0
			var rows := Kit.wrap_words(font, title, title_px, r.size.x - pad * 2.0 - 6.0)
			draw_colored_polygon(Kit.chamfer(r, 8.0), Color(0, 0, 0, 0.66 * a))
			draw_rect(Rect2(r.position.x, r.position.y + 8.0, 4.0, r.size.y - 16.0), Color(brass, a))
			Kit.rivet(self, r.position + Vector2(r.size.x - 12.0, 12.0), 3.0, Color(brass, 0.8 * a))
			Kit.text(self, font, r.position + Vector2(pad + 4.0, 8.0), sub.to_upper(), sub_px, Color(brass, a))
			for i in rows.size():
				Kit.text(self, font, r.position + Vector2(pad + 4.0, 12.0 + float(sub_px) * 1.3 + float(z.get("line_px", 34.0)) * float(i)),
					rows[i], title_px, Color(ink, a))
		"feed":
			var font := UiFonts.celeste_tech()
			var tw := Kit.text_width(font, title, title_px)
			var x := r.end.x - tw
			var plate := Rect2(x - 46.0, r.position.y + 1.0, tw + 58.0, r.size.y - 4.0)
			draw_rect(plate, Color(0, 0, 0, 0.55 * a))
			draw_rect(Rect2(plate.end.x - 3.0, plate.position.y, 3.0, plate.size.y), Color(col, a))
			if tone == "ally" or tone == "enemy":
				Kit.team_shape(self, tone == "ally", Rect2(x - 36.0, r.position.y + (r.size.y - 22.0) * 0.5, 20.0, 22.0), Color(col, a))
			Kit.text(self, font, Vector2(x - 6.0, r.position.y + (r.size.y - float(title_px) * 1.26) * 0.5), title, title_px, Color(ink, a))
		_:
			var font := UiFonts.celeste_title() if zone == "breach" else UiFonts.celeste_tech()
			var tw := Kit.text_width(font, title, title_px)
			var plate := Rect2(r.get_center().x - tw * 0.5 - 26.0, r.position.y, tw + 52.0, r.size.y)
			draw_colored_polygon(Kit.chamfer(plate, 8.0), Color(0, 0, 0, 0.6 * a))
			Kit.text(self, font, Vector2(r.position.x, r.position.y + (r.size.y - float(title_px) * 1.26) * 0.5), title, title_px,
				Color(ink if tone == "" else col, a), HORIZONTAL_ALIGNMENT_CENTER, r.size.x)


## Rectangle de la demande de confirmation (centre bas, zone des refus).
func confirm_rect() -> Rect2:
	var c: Dictionary = cfg.get("confirm", {})
	var w := float(c.get("width_px", 760.0))
	var h := float(c.get("height_px", 64.0))
	var z: Dictionary = ((cfg.get("messages", {}) as Dictionary).get("zones", {}) as Dictionary).get("refusal", {})
	var menu_top := float(state.get("menu_top", 0.0))
	if menu_top > 0.0:
		return Rect2(size.x * 0.5 - w * 0.5, menu_top - h - 10.0, w, h)   # menu ouvert : au-dessus de l'arcade, jamais dessous
	return Rect2(size.x * 0.5 - w * 0.5, size.y - float(z.get("bottom_px", 152.0)) - float(z.get("line_px", 34.0)) - h - 10.0, w, h)


## Envoi en attente de l'accord d'un allié : plaque centrale basse, touche en cabochon, barre de temps qui se vide.
func _draw_confirm() -> void:
	var c: Dictionary = state.get("confirm", {})
	if c.is_empty():
		return
	var cc: Dictionary = cfg.get("confirm", {})
	var px := int(cc.get("text_px", 30))
	var r := confirm_rect()
	var ink: Color = _pal["ink"]
	var cold: Color = state.get("ally", ink)
	Kit.plate(self, r, 12.0, _pal, 1.0, cold)
	var font := UiFonts.celeste_tech()
	var key := str(c.get("key", ""))
	var txt := str(c.get("text", ""))
	var kw := Kit.keycap_width(key, px - 4) + 14.0 if key != "" else 0.0
	var tw := Kit.text_width(font, txt, px)
	var x := r.get_center().x - (36.0 + tw + kw) * 0.5
	var ty := r.position.y + (r.size.y - 8.0 - float(px) * 1.26) * 0.5
	Kit.team_shape(self, true, Rect2(x, ty + 5.0, 26.0, 30.0), cold)
	Kit.text(self, font, Vector2(x + 36.0, ty), txt, px, ink)
	if key != "":
		Kit.keycap(self, Vector2(x + 36.0 + tw + 14.0, ty - 2.0), key, px - 4, _pal, 1.0, cold)
	var bar := Rect2(r.position.x + 14.0, r.end.y - 11.0, r.size.x - 28.0, 5.0)
	draw_rect(bar, Color(0, 0, 0, 0.7))
	draw_rect(Rect2(bar.position, Vector2(bar.size.x * clampf(float(c.get("ratio", 0.0)), 0.0, 1.0), bar.size.y)), cold)


func _draw_rancune() -> void:
	var c: Dictionary = cfg.get("rancune", {})
	var r := rancune_rect()
	var ink: Color = _pal["ink"]
	var cold: Color = state.get("ally", ink)
	var icon := float(c.get("icon_px", 66.0))
	var label_px := int(c.get("label_px", 22))
	var next: Dictionary = state.get("next", {})
	var can := not next.is_empty() and float(next.get("wait_s", 0.0)) <= 0.0 and float(state.get("rancune", 0.0)) >= float(next.get("price", 0))
	# plaque sombre : le bloc se lit devant un monstre ou un brasero
	draw_colored_polygon(Kit.chamfer(rancune_plate(), 12.0), Color(0, 0, 0, float(c.get("plate_alpha", 0.55))))
	var pulse := _pulse / maxf(float(c.get("pulse_s", 0.35)), 0.01)
	var ir := Rect2(r.end.x - icon, r.position.y, icon, icon).grow(4.0 * pulse)
	if _bezel != null:
		draw_rect(ir.grow(-8.0), Color(0.03, 0.03, 0.03, 0.9))
		draw_texture_rect(_bezel, ir, false)
	if can:
		draw_polyline(Kit._closed(Kit.chamfer(ir.grow(2.0), 14.0)), cold, 2.0, true)   # liseré froid : un envoi est payable
	Kit.glyph(self, "caltrop", ir.grow(-icon * 0.24), ink.lerp(Color.WHITE, pulse))
	var amount_px := int(c.get("amount_px", 54))
	var amount := str(int(float(state.get("rancune", 0.0))))
	var tx := r.position.x
	var tw := r.size.x - icon - 16.0
	Kit.text(self, UiFonts.celeste_title(), Vector2(tx, r.position.y - 16.0), amount, amount_px, ink.lerp(Color.WHITE, pulse),
		HORIZONTAL_ALIGNMENT_RIGHT, tw)
	Kit.text(self, UiFonts.celeste_tech(), Vector2(tx, r.position.y + float(amount_px) * 0.82), tr("pvp.hud.rancune"), label_px,
		Color(ink, 0.85), HORIZONTAL_ALIGNMENT_RIGHT, tw)
	# sous le bloc : coût du prochain envoi (avec la chausse-trape : c'est de la Rancune), puis la touche du menu
	var num := UiFonts.celeste_number()
	var y := r.end.y + 18.0
	if not next.is_empty():
		if float(next.get("wait_s", 0.0)) > 0.0:
			Kit.text(self, num, Vector2(r.position.x, y), tr("pvp.hud.next_locked").format({"time": Model.clock_text(float(next["wait_s"]))}),
				label_px, Color(ink, 0.8), HORIZONTAL_ALIGNMENT_RIGHT, r.size.x)
		else:
			var price := str(int(next["price"]))
			var pw := Kit.text_width(num, price, label_px)
			var col := Color(ink, 1.0 if can else 0.7)
			Kit.text(self, num, Vector2(r.end.x - pw, y), price, label_px, col)
			Kit.glyph(self, "caltrop", Rect2(r.end.x - pw - float(label_px) - 6.0, y + 3.0, float(label_px), float(label_px)), col)
			Kit.text(self, num, Vector2(r.position.x, y), tr("pvp.hud.next_cost"), label_px, col, HORIZONTAL_ALIGNMENT_RIGHT,
				r.size.x - pw - float(label_px) - 14.0)
	y += float(label_px) * 1.5
	var open_txt := tr("pvp.hud.close_menu") if bool(state.get("menu_open", false)) else tr("pvp.hud.open_menu")
	var key_px := int(c.get("key_px", 24))
	var ow := Kit.text_width(UiFonts.celeste_tech(), open_txt, label_px)
	Kit.text(self, UiFonts.celeste_tech(), Vector2(r.end.x - ow, y + 4.0), open_txt, label_px, Color(ink, 1.0 if can else 0.7))
	var key := str(state.get("key", ""))
	Kit.keycap(self, Vector2(r.end.x - ow - 12.0 - Kit.keycap_width(key, key_px), y), key, key_px, _pal, 1.0 if can else 0.7,
		cold if can else null)
	# malédictions qui pèsent sur notre équipe : au-dessus du bloc, à la couleur de l'adversaire (elles viennent d'eux)
	var curses: Array = state.get("curses", [])
	for i in curses.size():
		var cy := rancune_plate().position.y - 34.0 - 30.0 * float(i)
		Kit.text(self, UiFonts.celeste_tech(), Vector2(r.position.x - 200.0, cy), str(curses[i]), label_px,
			state.get("enemy", ink) as Color, HORIZONTAL_ALIGNMENT_RIGHT, r.size.x + 200.0)
	# « +n » : part du montant et monte
	var life := float(c.get("gain_s", 1.2))
	var rise := float(c.get("gain_rise_px", 46.0))
	for g: Dictionary in _gains:
		var t := clampf(float(g["age"]) / life, 0.0, 1.0)
		var txt := tr("pvp.hud.gain").format({"n": roundi(float(g["amount"]))})
		Kit.text(self, num, Vector2(r.position.x, r.position.y - 44.0 - rise * t), txt, int(c.get("gain_px", 30)),
			Color(ink, 1.0 - t * t), HORIZONTAL_ALIGNMENT_RIGHT, tw)


func _draw_roster() -> void:
	var c: Dictionary = cfg.get("roster", {})
	var rows: Array = state.get("roster", [])
	if rows.is_empty():
		return
	var w := float(c.get("width_px", 290.0))
	var h := float(c.get("row_h_px", 46.0))
	var px := int(c.get("text_px", 22))
	var x := size.x - float(c.get("right_px", 20.0)) - w
	var y := float(c.get("top_px", 168.0))
	var last_ally := true
	var ink: Color = _pal["ink"]
	for row: Dictionary in rows:
		var ally := bool(row["ally"])
		if ally != last_ally:
			y += float(c.get("group_gap_px", 12.0))
		last_ally = ally
		var col: Color = state.get("ally" if ally else "enemy", Color.WHITE)
		var down := bool(row.get("down", false))
		var r := Rect2(x, y, w, h - 4.0)
		draw_colored_polygon(Kit.chamfer(r, 7.0), Color(0.03, 0.03, 0.03, 0.66))
		draw_rect(Rect2(r.position.x, r.position.y + 6.0, 3.0, r.size.y - 12.0), ALERT if down else col)
		Kit.team_shape(self, ally, Rect2(r.position.x + 12.0, r.position.y + 6.0, 22.0, 24.0), col)
		# à terre : la fiche reste opaque, l'état est ÉCRIT et la barre passe au rouge d'alerte
		var name_s := str(row["name"])
		Kit.text(self, UiFonts.celeste_tech(), Vector2(r.position.x + 44.0, r.position.y + 1.0), name_s, px, ink)
		if down:
			Kit.text(self, UiFonts.celeste_tech(), Vector2(r.position.x, r.position.y + 1.0), tr("pvp.hud.down"), px, ALERT.lerp(ink, 0.3),
				HORIZONTAL_ALIGNMENT_RIGHT, r.size.x - 10.0)
		var bh := float(c.get("bar_h_px", 8.0))
		var bar := Rect2(r.position.x + 44.0, r.end.y - bh - 4.0, r.size.x - 56.0, bh)
		draw_rect(bar, Color(0, 0, 0, 0.75))
		if down:
			draw_rect(bar, Color(ALERT, 0.85))
		else:
			draw_rect(Rect2(bar.position, Vector2(bar.size.x * clampf(float(row["ratio"]), 0.0, 1.0), bh)), col)
		y += h


func _draw_markers() -> void:
	var c: Dictionary = cfg.get("markers", {})
	var icon := float(c.get("icon_px", 22.0))
	var px := int(c.get("text_px", 20))
	var font := UiFonts.celeste_tech()
	for m: Dictionary in state.get("markers", []):
		var ally := bool(m["ally"])
		var col: Color = state.get("ally" if ally else "enemy", Color.WHITE)
		var p: Vector2 = m["pos"]
		var name_s := str(m["name"])
		var tw := Kit.text_width(font, name_s, px)
		var total := icon + 8.0 + tw
		var x := p.x - total * 0.5
		Kit.team_shape(self, ally, Rect2(x, p.y - icon * 0.5 - 1.0, icon, icon + 2.0), col)
		Kit.text(self, font, Vector2(x + icon + 8.0, p.y - float(px) * 0.66), name_s, px, col)
