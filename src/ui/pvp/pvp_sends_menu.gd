extends Control
## Menu d'envois du Débordement (HUD PvP v2 du 2026-12-17, liste finale du juge extérieur) : une RANGÉE basse sous le
## réticule, au style des capacités du HUD de combat v3 (même biseau), qui laisse voir son héros et les monstres. Chaque
## case : numéro (touche 1 à 9), glyphe, nombre de monstres (×n), prix en Rancune, signe « accord d'un allié » (deux
## écussons) au-delà du seuil de confirmation, et l'étiquette du refus (« MANQUE 3 », « PLUS DE PLACE », « TROP
## D'ENVOIS », « DÉJÀ MAUDITS », attente d'ouverture ou recharge chiffrée). Au-dessus, UNE ligne pour la case choisie :
## nom, motif du refus, effet, affixe du Champion (↑ ↓ et ses pastilles) et touche d'envoi. Pendant l'attente de
## l'accord d'un allié, la rangée s'estompe sans autre texte : la plaque d'accord (`pvp_overlay.gd`) le dit, une fois.
## Affichage seul : `entries` vient du directeur. Réglages : `hud.json > pvp_hud > menu`.

const Kit := preload("res://src/ui/pvp/pvp_forge_draw.gd")
const Model := preload("res://src/ui/pvp/pvp_hud_model.gd")
const HudModel := preload("res://src/ui/combat_hud_model.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const ALERT := HudModel.HP_LOW_COLOR

var cfg: Dictionary = {}
## Entrées de `director.menu_entries` enrichies par le HUD : + name, effect, affix_labels.
var entries: Array = []
var cursor := 0
## Affixe choisi (id), et horloge du mode pour les attentes.
var affix := ""
var now := 0.0
var rancune := 0.0
var cold := Color.WHITE
var warm := Color.WHITE
## Libellés des touches : {send, affix}.
var hints := {}
## Secondes restantes de l'attente de l'accord d'un allié (0 = aucune attente).
var pending_left := 0.0
## 0 = fermé, 1 = ouvert (fondu d'ouverture).
var open_amount := 0.0
var _pal: Dictionary


func _ready() -> void:
	name = "PvpSendsMenu"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_pal = Kit.palette(cfg)


func _m() -> Dictionary:
	return cfg.get("menu", {})


func _total_width() -> float:
	var m := _m()
	var n := maxi(entries.size(), 1)
	return float(m.get("cell_w_px", 134.0)) * float(n) + float(m.get("gap_px", 6.0)) * float(n - 1)


## Rectangle de la case `i` (px) ; la case choisie monte de `lift_px`.
func cell_rect(i: int) -> Rect2:
	var m := _m()
	var w := float(m.get("cell_w_px", 134.0))
	var h := float(m.get("cell_h_px", 144.0))
	var x := size.x * 0.5 - _total_width() * 0.5 + (w + float(m.get("gap_px", 6.0))) * float(i)
	var y := size.y - float(m.get("bottom_px", 182.0)) - h
	if i == cursor:
		y -= float(m.get("lift_px", 6.0))
	return Rect2(x, y, w, h)


## Ligne de la case choisie, au-dessus de la rangée.
func detail_rect() -> Rect2:
	var m := _m()
	var top := size.y - float(m.get("bottom_px", 182.0)) - float(m.get("cell_h_px", 144.0)) - float(m.get("lift_px", 6.0))
	var h := float(m.get("detail_h_px", 34.0))
	return Rect2(size.x * 0.5 - _total_width() * 0.5, top - float(m.get("detail_gap_px", 6.0)) - h, _total_width(), h)


## Rectangle de tout le menu (ligne + rangée) : pour vérifier qu'il laisse le centre de l'écran libre.
func bounds() -> Rect2:
	var d := detail_rect()
	return Rect2(d.position, Vector2(d.size.x, size.y - float(_m().get("bottom_px", 182.0)) - d.position.y))


## Coupe `text` en une ou deux lignes qui tiennent dans `width` px (coupe à l'espace la plus équilibrée).
static func fit_lines(font: Font, text: String, px: int, width: float) -> PackedStringArray:
	if Kit.text_width(font, text, px) <= width or not text.contains(" "):
		return PackedStringArray([text])
	var words := text.split(" ")
	var best := PackedStringArray([text])
	var best_w := INF
	for i in range(1, words.size()):
		var a := " ".join(words.slice(0, i))
		var b := " ".join(words.slice(i))
		var w := maxf(Kit.text_width(font, a, px), Kit.text_width(font, b, px))
		if w < best_w:
			best_w = w
			best = PackedStringArray([a, b])
	return best


## Étiquette courte du refus d'un envoi : dit quoi faire (« MANQUE 3 », attente chiffrée). « » s'il est permis.
func tag_text(e: Dictionary) -> String:
	var reason := str(e.get("reason", ""))
	if reason == "":
		return ""
	if reason == "funds":
		return tr("pvp.tag.funds").format({"n": maxi(ceili(float(e.get("price", 0)) - rancune), 1)})
	var tag := tr(Model.reason_tag_key(reason))
	var wait := Model.reason_wait(e, now)
	if wait > 0.0:
		tag += " " + Model.clock_text(ceilf(wait))
	return tag


## Lignes de l'étiquette de refus de la case `i` (une ou deux, coupées au mot), [] si l'envoi est permis ou si la
## rangée attend l'accord d'un allié. Chaque ligne tient dans la case.
func tag_lines(i: int) -> PackedStringArray:
	if i < 0 or i >= entries.size() or pending_left > 0.0:
		return PackedStringArray()
	var tag := tag_text(entries[i])
	if tag == "":
		return PackedStringArray()
	var m := _m()
	return fit_lines(UiFonts.celeste_tech(), tag, int(m.get("tag_px", 18)), float(m.get("cell_w_px", 134.0)) - 6.0)


func _draw() -> void:
	if open_amount <= 0.01 or entries.is_empty():
		return
	var a := open_amount
	var waiting := pending_left > 0.0
	draw_set_transform(Vector2(0.0, (1.0 - a) * 20.0))
	for i in entries.size():
		_draw_cell(i, a * (float(_m().get("waiting_alpha", 0.65)) if waiting else 1.0), waiting)
	_draw_detail(a)
	draw_set_transform(Vector2.ZERO)


func _draw_cell(i: int, a: float, waiting: bool) -> void:
	var m := _m()
	var e: Dictionary = entries[i]
	var r := cell_rect(i)
	var sel := i == cursor
	var ok := bool(e.get("ok", false))
	var ink: Color = _pal["ink"]
	var lit := ok or waiting
	Kit.plate(self, r, 7.0, _pal, a * (1.0 if sel else float(m.get("idle_alpha", 0.8))), cold if sel else null)
	# touche (1 à 9) en haut à gauche
	var num := UiFonts.celeste_number()
	Kit.text(self, num, r.position + Vector2(7.0, 3.0), str(i + 1), int(m.get("number_px", 18)), Color(ink, a * 0.75))
	# accord d'un allié demandé au-delà du seuil : deux petits écussons en haut à droite
	if bool(e.get("confirm", false)):
		Kit.team_shape(self, true, Rect2(r.end.x - 28.0, r.position.y + 6.0, 11.0, 13.0), Color(cold, a))
		Kit.team_shape(self, true, Rect2(r.end.x - 15.0, r.position.y + 6.0, 11.0, 13.0), Color(cold, a))
	# glyphe dans le biseau des capacités
	var icon := float(m.get("icon_px", 54.0))
	var ir := Rect2(r.get_center().x - icon * 0.5, r.position.y + 8.0, icon, icon)
	var inner := Kit.bezel(self, ir, a)
	Kit.glyph(self, str(e["kind"]), inner.grow(-inner.size.x * 0.1), Color(ink if lit else (_pal["iron_light"] as Color), a))
	# ×n et prix
	var price_px := int(m.get("price_px", 22))
	var tech := UiFonts.celeste_tech()
	var price := str(int(e.get("price", 0)))
	var units := int(e.get("units", 0))
	var extra := tr("pvp.menu.units").format({"n": units}) if units > 1 else ""
	var small := int(m.get("units_px", 18))
	var ew := Kit.text_width(tech, extra, small) + 8.0 if extra != "" else 0.0
	var cw := float(price_px) * 0.8
	var pw := ew + cw + 4.0 + Kit.text_width(num, price, price_px)
	var px0 := r.get_center().x - pw * 0.5
	var py := ir.end.y + 2.0
	var pay_col := Color(ink, a * (1.0 if rancune >= float(e.get("price", 0)) else 0.55))
	if extra != "":
		Kit.text(self, tech, Vector2(px0, py + float(price_px - small) * 0.6), extra, small, Color(ink, a * 0.8))
	Kit.glyph(self, "caltrop", Rect2(px0 + ew, py + float(price_px) * 0.22, cw, cw), pay_col)
	Kit.text(self, num, Vector2(px0 + ew + cw + 4.0, py), price, price_px, pay_col)
	# étiquette du refus : bande sombre en bas de la case, une ou deux lignes
	var lines := tag_lines(i)
	if lines.is_empty():
		return
	var tag_px := int(m.get("tag_px", 18))
	var line_h := float(tag_px) * 1.12
	var bh := line_h * float(lines.size()) + 6.0
	var br := Rect2(r.position.x + 3.0, r.end.y - bh - 4.0, r.size.x - 6.0, bh)
	draw_rect(br, Color(0, 0, 0, 0.72 * a))
	draw_rect(Rect2(br.position.x, br.position.y, 2.0, br.size.y), Color(ALERT.lerp(ink, 0.35), a))
	var ty := br.position.y + 3.0 - float(tag_px) * 0.07
	for l: String in lines:
		Kit.text(self, tech, Vector2(br.position.x, ty), l, tag_px, Color(ink, a), HORIZONTAL_ALIGNMENT_CENTER, br.size.x)
		ty += line_h


## Ligne de la case choisie : nom · motif du refus · effet (coupé au mot) … affixe du Champion, accord d'un allié,
## touche d'envoi. Une seule ligne.
func _draw_detail(a: float) -> void:
	if cursor < 0 or cursor >= entries.size():
		return
	var m := _m()
	var e: Dictionary = entries[cursor]
	var r := detail_rect()
	var ink: Color = _pal["ink"]
	Kit.plate(self, r, 7.0, _pal, a)
	var px := int(m.get("effect_px", 20))
	var body := UiFonts.body()
	var tech := UiFonts.celeste_tech()
	var title := UiFonts.celeste_title()
	var ty := r.position.y + (r.size.y - float(px) * 1.26) * 0.5
	var x := r.position.x + 14.0
	var name_s := str(e.get("name", ""))
	Kit.text(self, title, Vector2(x, ty - 2.0), name_s, px + 2, Color(cold, a))
	x += Kit.text_width(title, name_s, px + 2) + 10.0
	var waiting := pending_left > 0.0
	var reason := str(e.get("reason", "")) if not waiting else ""
	if reason != "":
		draw_circle(Vector2(x, r.get_center().y), 2.5, Color(ink, 0.6 * a))
		x += 10.0
		var why := tr(Model.reason_key(reason))
		Kit.text(self, tech, Vector2(x, ty), why, px, Color(ALERT.lerp(ink, 0.45), a))
		x += Kit.text_width(tech, why, px) + 10.0
	# à droite : touche d'envoi (si l'envoi part), accord d'un allié, affixes du Champion
	var right_px := int(m.get("tag_px", 18))
	var right_x := r.end.x - 14.0
	var cap_y := r.get_center().y - Kit.keycap_height(right_px) * 0.5
	if reason == "" and not waiting:
		var send_txt := tr("pvp.menu.hint_send")
		var sw := Kit.text_width(tech, send_txt, right_px)
		Kit.text(self, tech, Vector2(right_x - sw, ty + 1.0), send_txt, right_px, Color(ink, 0.9 * a))
		right_x -= sw + 8.0
		var kw := Kit.keycap_width(str(hints.get("send", "")), right_px)
		Kit.keycap(self, Vector2(right_x - kw, cap_y), str(hints.get("send", "")), right_px, _pal, a, cold)
		right_x -= kw + 18.0
	# pendant l'attente, la plaque de confirmation dit déjà « accord d'un allié » : pas de deuxième fois ici
	if bool(e.get("confirm", false)) and not waiting:
		var need := tr("pvp.menu.needs_ally")
		var nw := Kit.text_width(tech, need, right_px)
		Kit.text(self, tech, Vector2(right_x - nw, ty + 1.0), need, right_px, Color(cold, a))
		Kit.team_shape(self, true, Rect2(right_x - nw - 22.0, r.get_center().y - 9.0, 14.0, 17.0), Color(cold, a))
		right_x -= nw + 40.0
	var affixes: Array = e.get("affixes", [])
	if not affixes.is_empty():
		var step := 30.0
		var label := str((e.get("affix_labels", {}) as Dictionary).get(affix, ""))
		var lw := Kit.text_width(tech, label, right_px)
		var akw := Kit.keycap_width(str(hints.get("affix", "")), right_px)
		var block := akw + 8.0 + step * float(affixes.size()) + 6.0 + lw
		var ax := right_x - block
		Kit.keycap(self, Vector2(ax, cap_y), str(hints.get("affix", "")), right_px, _pal, a)
		ax += akw + 8.0
		for i in affixes.size():
			var on := str(affixes[i]) == affix
			var gr := Rect2(ax + step * float(i) + 2.0, r.get_center().y - 12.0, 24.0, 24.0)
			Kit.glyph(self, str(affixes[i]), gr, Color(ink if on else (_pal["iron_light"] as Color), a))
			if on:
				draw_line(Vector2(gr.position.x, gr.end.y + 3.0), Vector2(gr.end.x, gr.end.y + 3.0), Color(cold, a), 2.0)
		Kit.text(self, tech, Vector2(ax + step * float(affixes.size()) + 6.0, ty + 1.0), label, right_px, Color(cold, a))
		right_x -= block + 18.0
	var room := right_x - x - 10.0
	if room > 60.0:
		draw_circle(Vector2(x, r.get_center().y), 2.5, Color(ink, 0.6 * a))
		x += 10.0
		var effect := str(e.get("effect", ""))
		var epx := px if Kit.text_width(body, effect, px) <= room else px - 2
		Kit.text(self, body, Vector2(x, ty + float(px - epx) * 0.6), Kit.fit_words(body, effect, epx, room), epx, Color(ink, a))
