extends Control
## Calque du HUD PvP (Débordement ; HUD PvP v2 du 2026-12-17, liste finale du juge extérieur), au style du HUD de
## combat v3 du même écran (biseau et cabochons des capacités), sans ornement propre au PvP :
## - Rancune collée à gauche des capacités (bas droite) : montant, icône de chausse-trape dans le biseau des capacités,
##   « +n » qui monte, touche du menu dessous (allumée — filet froid, pleine opacité — quand un envoi est payable) ;
##   l'attente avant les premiers envois est un secteur qui se vide sur l'icône, avec le temps restant ;
## - malédictions subies, à droite de sa barre de vie : glyphe à la couleur de l'adversaire, nom et temps restant ;
## - repères au-dessus des héros (nom gardé dans l'écran ; pendant une Brèche, barre de vie sous un adversaire) ;
## - messages des zones de `pvp_message_feed.gd` (fil des événements en haut à droite, 2 lignes au plus) ;
## - demande d'accord d'un allié : une seule plaque en bas au centre, au-dessus du menu, barre de temps ; la touche
##   n'apparaît que pour celui qui doit répondre.
## Plus de liseré rouge au bord de l'écran pendant un débordement : il se confondait avec l'alerte de vie basse.
## Affichage seul : lit `state` et `feed`. Réglages : `hud.json > pvp_hud`.
##
## `state` = {rancune, next: {price, wait_s, unlock_s}, affordable, key, curses: [{kind, text}], menu_open, ally: Color,
##   enemy: Color, markers: [{pos: Vector2, name, ally, ratio}], breach_open, stack_bottom, compact,
##   confirm: {text, key, ratio} ou {}, menu_top (px, 0 = menu fermé), skills_rect: Rect2, vitals_rect: Rect2}

const Kit := preload("res://src/ui/pvp/pvp_forge_draw.gd")
const Model := preload("res://src/ui/pvp/pvp_hud_model.gd")
const HudModel := preload("res://src/ui/combat_hud_model.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const ALERT := HudModel.HP_LOW_COLOR

var cfg: Dictionary = {}
var state: Dictionary = {}
## File des messages (`pvp_message_feed.gd`).
var feed: RefCounted
var _pal: Dictionary
var _time := 0.0
## Gains de Rancune en cours d'affichage : [{amount, age}].
var _gains: Array = []
var _pulse := 0.0


func _ready() -> void:
	name = "PvpOverlay"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_pal = Kit.palette(cfg)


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


## Biseau de la capacité la plus à gauche du HUD de combat (posé par `debordement_hud.gd`) ; à défaut, sa place lue
## dans `rancune.skills_right_px / skills_bottom_px / skill_px` (HUD v3 à l'échelle 1).
func skills_rect() -> Rect2:
	var s: Variant = state.get("skills_rect")
	if s is Rect2 and (s as Rect2).size.x > 1.0:
		return s
	var c: Dictionary = cfg.get("rancune", {})
	var px := float(c.get("skill_px", 82.0))
	return Rect2(size.x - float(c.get("skills_right_px", 352.0)), size.y - float(c.get("skills_bottom_px", 58.0)) - px, px, px)


## Barre de vie du héros local (HUD de combat), ou sa place par défaut (`curses.vitals`).
func vitals_rect() -> Rect2:
	var s: Variant = state.get("vitals_rect")
	if s is Rect2 and (s as Rect2).size.x > 1.0:
		return s
	var v: Array = (cfg.get("curses", {}) as Dictionary).get("vitals", [65.0, -113.0, 562.0, 17.0])
	return Rect2(float(v[0]), size.y + float(v[1]), float(v[2]), float(v[3]))


## Icône de la Rancune : même biseau et même taille que les capacités, à leur gauche, même hauteur.
func rancune_rect() -> Rect2:
	var s := skills_rect()
	var gap := float((cfg.get("rancune", {}) as Dictionary).get("gap_px", 18.0))
	return Rect2(s.position.x - gap - s.size.x, s.position.y, s.size.x, s.size.y)


## Tout le bloc Rancune : montant à gauche de l'icône, touche du menu dessous (pour les contrôles de chevauchement).
func rancune_plate() -> Rect2:
	var r := rancune_rect()
	var c: Dictionary = cfg.get("rancune", {})
	var aw := float(c.get("amount_w_px", 96.0))
	return Rect2(r.position.x - aw - 8.0, r.position.y, aw + 8.0 + r.size.x, r.size.y + 8.0 + Kit.keycap_height(int(c.get("key_px", 18))))


## Rectangle d'une zone de messages, ligne `row` (0 = la plus prioritaire).
func zone_rect(zone: String, row: int) -> Rect2:
	var zones: Dictionary = (cfg.get("messages", {}) as Dictionary).get("zones", {})
	var z: Dictionary = zones.get(zone, {})
	var w := float(z.get("width_px", 900.0))
	var line := float(z.get("line_px", 40.0))
	var stack := float(state.get("stack_bottom", 0.0))
	match zone:
		"feed":
			# haut droit, petit : sous le bandeau compact pendant le boss commun (la jauge adverse y est plus à droite)
			var top := float(z.get("top_px", 16.0))
			if float(state.get("compact", 0.0)) > 0.5:
				top = maxf(top, stack + 10.0)
			return Rect2(size.x - float(z.get("right_px", 20.0)) - w, top + line * float(row), w, line)
		"refusal":
			var menu_top := float(state.get("menu_top", 0.0))
			if menu_top > 0.0:
				return Rect2(size.x * 0.5 - w * 0.5, menu_top - line - 6.0, w, line)   # menu ouvert : juste au-dessus
			return Rect2(size.x * 0.5 - w * 0.5, size.y - float(z.get("bottom_px", 152.0)) - line, w, line)
		"guide":
			# colonne de gauche, sous la série : loin de l'horloge, du fil (droite) et de la vie (bas gauche)
			return Rect2(float(z.get("left_px", 58.0)), float(z.get("top_px", 372.0)), w, guide_height(row))
	var top := float(z.get("top_px", 200.0))
	# le bandeau du haut (compact pendant le boss commun) pousse les zones centrales dessous
	# … de même qu'une annonce du HUD de combat (« VAGUE 1 ») affichée au même endroit
	var base := float((zones.get("breach", {}) as Dictionary).get("top_px", 160.0))
	var push := maxf(stack + 14.0 - base, 0.0)
	var banner := float(state.get("announce_bottom", 0.0))
	if banner > 0.0:
		push = maxf(push, banner + 8.0 - base)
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
	_draw_markers()
	_draw_rancune()
	_draw_curses()
	if feed != null:
		for zone: String in ["breach", "feed", "refusal", "guide", "alert"]:
			var lines: Array[Dictionary] = feed.call("lines", zone)
			for i in lines.size():
				_draw_message(zone, i, lines[i])
	_draw_confirm()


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
			# grand, central, réservé aux événements rares (mort subite, fin) : voile sombre, deux filets fondus, titre
			# TOUJOURS en encre ; la teinte ne porte que les filets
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
			Kit.text(self, font, Vector2(r.position.x, r.position.y + 2.0), title, title_px, Color(ink, a), HORIZONTAL_ALIGNMENT_CENTER, r.size.x)
			if sub != "":
				Kit.text(self, UiFonts.celeste_tech(), Vector2(r.position.x, r.position.y + float(title_px) * 1.22), sub, sub_px,
					Color(ink, 0.9 * a), HORIZONTAL_ALIGNMENT_CENTER, r.size.x)
		"guide":
			# consigne de première partie : plaque sombre, filet d'encre à gauche, « CONSIGNE » en petit, texte en encre
			# sur une à trois lignes coupées au mot (jamais de couleur réservée : c'est une aide, pas une alerte)
			var font := UiFonts.celeste_tech()
			var pad := 16.0
			var rows := Kit.wrap_words(font, title, title_px, r.size.x - pad * 2.0 - 6.0)
			Kit.plate(self, r, 8.0, _pal, a)
			draw_rect(Rect2(r.position.x, r.position.y + 8.0, 3.0, r.size.y - 16.0), Color(ink, 0.6 * a))
			Kit.text(self, font, r.position + Vector2(pad + 4.0, 8.0), sub.to_upper(), sub_px, Color(ink, 0.7 * a))
			for i in rows.size():
				Kit.text(self, font, r.position + Vector2(pad + 4.0, 12.0 + float(sub_px) * 1.3 + float(z.get("line_px", 34.0)) * float(i)),
					rows[i], title_px, Color(ink, a))
		"feed":
			# fil des événements, haut droit : petit, aligné à droite, filet de la couleur de l'équipe qui en est la source
			var font := UiFonts.celeste_tech()
			var shape := 16.0 if (tone == "ally" or tone == "enemy") else 0.0
			var tw := minf(Kit.text_width(font, title, title_px), r.size.x - 30.0 - shape)
			var x := r.end.x - 10.0 - tw
			var plate := Rect2(x - 12.0 - (shape + 8.0 if shape > 0.0 else 0.0), r.position.y + 1.0, r.end.x - x + 12.0 + (shape + 8.0 if shape > 0.0 else 0.0), r.size.y - 4.0)
			Kit.plate(self, plate, 5.0, _pal, 0.85 * a)
			draw_rect(Rect2(plate.end.x - 3.0, plate.position.y + 4.0, 3.0, plate.size.y - 8.0), Color(col, a))
			if shape > 0.0:
				Kit.team_shape(self, tone == "ally", Rect2(plate.position.x + 8.0, r.position.y + (r.size.y - shape - 4.0) * 0.5, shape, shape + 2.0), Color(col, a))
			Kit.text(self, font, Vector2(x - 2.0, r.position.y + (r.size.y - float(title_px) * 1.26) * 0.5 - 1.0),
				Kit.fit_words(font, title, title_px, tw + 2.0), title_px, Color(ink, a))
		_:
			# ligne courte centrée (Brèches, boss commun, débordement, refus) ; le débordement porte un filet rouge
			var font := UiFonts.celeste_title() if zone == "breach" else UiFonts.celeste_tech()
			var tw := Kit.text_width(font, title, title_px)
			var lead := 30.0 if tone == "alert" else 0.0   # place de l'écusson, à gauche du texte
			var plate := Rect2(r.get_center().x - tw * 0.5 - 26.0 - lead, r.position.y, tw + 52.0 + lead, r.size.y)
			Kit.plate(self, plate, 8.0, _pal, 0.9 * a)
			if tone == "alert":
				draw_rect(Rect2(plate.position.x + 10.0, plate.end.y - 5.0, plate.size.x - 20.0, 2.0), Color(ALERT, a))
				Kit.team_shape(self, true, Rect2(plate.position.x + 18.0, r.position.y + (r.size.y - 20.0) * 0.5, 16.0, 19.0),
					Color(state.get("ally", ink) as Color, a))
			Kit.text(self, font, Vector2(r.position.x, r.position.y + (r.size.y - float(title_px) * 1.26) * 0.5), title, title_px,
				Color(ink if (tone == "" or tone == "alert") else col, a), HORIZONTAL_ALIGNMENT_CENTER, r.size.x)


## Rectangle de la demande d'accord d'un allié : en bas au centre, au-dessus du menu ouvert (et de sa ligne de refus),
## sinon au-dessus de la zone des refus.
func confirm_rect() -> Rect2:
	var c: Dictionary = cfg.get("confirm", {})
	var w := float(c.get("width_px", 560.0))
	var h := float(c.get("height_px", 46.0))
	var refusal := zone_rect("refusal", 0)
	return Rect2(size.x * 0.5 - w * 0.5, refusal.position.y - h - 6.0, w, h)


## Envoi en attente de l'accord d'un allié : UNE plaque (texte, touche seulement pour celui qui doit répondre, barre de
## temps qui se vide, GDD D5).
func _draw_confirm() -> void:
	var c: Dictionary = state.get("confirm", {})
	if c.is_empty():
		return
	var cc: Dictionary = cfg.get("confirm", {})
	var px := int(cc.get("text_px", 22))
	var r := confirm_rect()
	var ink: Color = _pal["ink"]
	var cold: Color = state.get("ally", ink)
	Kit.plate(self, r, 8.0, _pal, 1.0, cold)
	var font := UiFonts.celeste_tech()
	var key := str(c.get("key", ""))
	var txt := str(c.get("text", ""))
	var kpx := int(cc.get("key_px", 18))
	var kw := Kit.keycap_width(key, kpx) + 12.0 if key != "" else 0.0
	var tw := Kit.text_width(font, txt, px)
	var x := r.get_center().x - (28.0 + tw + kw) * 0.5
	var ty := r.position.y + (r.size.y - 6.0 - float(px) * 1.26) * 0.5
	Kit.team_shape(self, true, Rect2(x, ty + 3.0, 18.0, 21.0), cold)
	Kit.text(self, font, Vector2(x + 28.0, ty), txt, px, ink)
	if key != "":
		Kit.keycap(self, Vector2(x + 28.0 + tw + 12.0, ty + (float(px) * 1.26 - Kit.keycap_height(kpx)) * 0.5), key, kpx, _pal, 1.0, cold)
	var bar := Rect2(r.position.x + 12.0, r.end.y - 8.0, r.size.x - 24.0, 3.0)
	draw_rect(bar, Color(0, 0, 0, 0.7))
	draw_rect(Rect2(bar.position, Vector2(bar.size.x * clampf(float(c.get("ratio", 0.0)), 0.0, 1.0), bar.size.y)), cold)


## Rancune, collée à gauche des capacités : montant, icône (biseau des capacités), « +n », touche du menu dessous.
func _draw_rancune() -> void:
	var c: Dictionary = cfg.get("rancune", {})
	var r := rancune_rect()
	var ink: Color = _pal["ink"]
	var cold: Color = state.get("ally", ink)
	var can := bool(state.get("affordable", false))
	var next: Dictionary = state.get("next", {})
	var pulse := _pulse / maxf(float(c.get("pulse_s", 0.35)), 0.01)
	var inner := Kit.bezel(self, r.grow(3.0 * pulse))
	# attente avant les premiers envois : secteur qui se vide, temps restant au milieu (comme une recharge) ; l'icône
	# s'efface alors pour que le temps se lise net
	var wait := Model.wait_ratio(next)
	var glyph_col := ink.lerp(Color(1, 1, 1), 0.4 * pulse)
	Kit.glyph(self, "caltrop", inner.grow(-inner.size.x * 0.12), Color(glyph_col, 0.3) if wait > 0.0 else glyph_col)
	if wait > 0.0:
		Kit.sector(self, inner, wait, Color(0, 0, 0, 0.62))
		var num := UiFonts.celeste_number()
		var wpx := int(c.get("wait_px", 20))
		Kit.text(self, num, Vector2(inner.position.x, inner.get_center().y - float(wpx) * 0.66), Model.clock_text(ceilf(float(next.get("wait_s", 0.0)))),
			wpx, ink, HORIZONTAL_ALIGNMENT_CENTER, inner.size.x)
	if can:
		draw_rect(r.grow(-r.size.x * 0.1), Color(cold, 0.9), false, 2.0)   # liseré froid : un envoi est payable
	# montant à gauche de l'icône
	var amount_px := int(c.get("amount_px", 40))
	var aw := float(c.get("amount_w_px", 96.0))
	var title := UiFonts.celeste_title()
	var ay := r.get_center().y - float(amount_px) * 0.66
	Kit.text(self, title, Vector2(r.position.x - aw - 8.0, ay), str(int(float(state.get("rancune", 0.0)))), amount_px,
		ink.lerp(Color(1, 1, 1), 0.4 * pulse), HORIZONTAL_ALIGNMENT_RIGHT, aw)
	# touche du menu sous l'icône, sur la ligne des touches des capacités : allumée quand un envoi est payable
	var kpx := int(c.get("key_px", 18))
	var key := str(state.get("key", ""))
	var kw := Kit.keycap_width(key, kpx)
	Kit.keycap(self, Vector2(r.get_center().x - kw * 0.5, r.end.y + 6.0), key, kpx, _pal, 1.0 if can else 0.55, cold if can else null)
	# « +n » : part du montant et monte
	var life := float(c.get("gain_s", 1.2))
	var rise := float(c.get("gain_rise_px", 46.0))
	var num := UiFonts.celeste_number()
	for g: Dictionary in _gains:
		var t := clampf(float(g["age"]) / life, 0.0, 1.0)
		var txt := tr("pvp.hud.gain").format({"n": roundi(float(g["amount"]))})
		Kit.text(self, num, Vector2(r.position.x - aw - 8.0, ay - float(c.get("gain_px", 26)) - 4.0 - rise * t), txt, int(c.get("gain_px", 26)),
			Color(ink, 1.0 - t * t), HORIZONTAL_ALIGNMENT_RIGHT, aw)


## Rectangle de la pastille de malédiction `i` (à droite de la barre de vie, même hauteur).
func curse_rect(i: int, width: float) -> Rect2:
	var c: Dictionary = cfg.get("curses", {})
	var v := vitals_rect()
	var h := float(c.get("height_px", 30.0))
	var x := v.end.x + float(c.get("gap_px", 22.0)) + (width + float(c.get("spacing_px", 8.0))) * float(i)
	return Rect2(x, v.get_center().y - h * 0.5, width, h)


## Malédictions qui pèsent sur notre équipe : près de sa barre de vie (GDD D6), glyphe à la couleur de l'adversaire
## (elles viennent d'eux), nom et temps restant.
func _draw_curses() -> void:
	var curses: Array = state.get("curses", [])
	if curses.is_empty():
		return
	var c: Dictionary = cfg.get("curses", {})
	var px := int(c.get("text_px", 18))
	var font := UiFonts.celeste_tech()
	var enemy: Color = state.get("enemy", _pal["ink"])
	var width := 0.0
	for e: Dictionary in curses:
		width = maxf(width, Kit.text_width(font, str(e.get("text", "")), px) + 46.0)
	for i in curses.size():
		var e: Dictionary = curses[i]
		var r := curse_rect(i, width)
		Kit.plate(self, r, 5.0, _pal, 0.9, enemy)
		Kit.glyph(self, str(e.get("kind", "")), Rect2(r.position.x + 7.0, r.position.y + (r.size.y - 22.0) * 0.5, 22.0, 22.0), enemy)
		Kit.text(self, font, Vector2(r.position.x + 36.0, r.position.y + (r.size.y - float(px) * 1.26) * 0.5), str(e.get("text", "")), px,
			_pal["ink"])


func _draw_markers() -> void:
	var c: Dictionary = cfg.get("markers", {})
	var icon := float(c.get("icon_px", 22.0))
	var px := int(c.get("text_px", 20))
	var pad := float(c.get("edge_pad_px", 12.0))
	var font := UiFonts.celeste_tech()
	var breach := bool(state.get("breach_open", false))
	for m: Dictionary in state.get("markers", []):
		var ally := bool(m["ally"])
		var col: Color = state.get("ally" if ally else "enemy", Color.WHITE)
		var p: Vector2 = m["pos"]
		p.y = Model.marker_y(p.y, icon * 0.5 + 1.0, float(state.get("stack_bottom", 0.0)), size.y, pad)
		var name_s := str(m["name"])
		var tw := Kit.text_width(font, name_s, px)
		var total := icon + 8.0 + tw
		var x := Model.marker_left(p.x, total, size.x, pad)
		Kit.team_shape(self, ally, Rect2(x, p.y - icon * 0.5 - 1.0, icon, icon + 2.0), col)
		Kit.text(self, font, Vector2(x + icon + 8.0, p.y - float(px) * 0.66), name_s, px, col)
		if breach and not ally:
			# Brèche ouverte : la vie de l'adversaire se lit sur lui, pas en haut de l'écran
			var bw := float(c.get("bar_w_px", 72.0))
			var bar := Rect2(clampf(x + total * 0.5 - bw * 0.5, pad, size.x - pad - bw), p.y + float(px) * 0.62, bw,
				float(c.get("bar_h_px", 5.0)))
			draw_rect(bar.grow(1.0), Color(0, 0, 0, 0.8))
			draw_rect(Rect2(bar.position, Vector2(bar.size.x * clampf(float(m.get("ratio", 1.0)), 0.0, 1.0), bar.size.y)), col)
