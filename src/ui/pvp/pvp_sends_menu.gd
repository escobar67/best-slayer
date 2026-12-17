extends Control
## Menu d'envois du Débordement (lot 5) : une ARCADE d'ogives de fer forgé, une niche par envoi. La forme vient du lieu :
## la cour de La Fonderie est bordée d'arches gothiques, et un envoi « passe la Brèche » ; chaque niche montre son
## glyphe, son nom entier, le nombre de monstres et son prix sur un poinçon. Arcade basse (sous le réticule) : le jeu
## continue derrière. Un envoi refusé est assombri et barré d'une traverse qui dit quoi faire (« MANQUE 3 », « TROP
## D'ENVOIS », « PLUS DE PLACE », attente chiffrée). Pendant l'attente de l'accord d'un allié : toute l'arcade
## s'estompe sous UNE seule traverse. L'ogive choisie monte et son filet prend le froid de l'arène ; le cartouche du
## bas donne l'effet en une ligne (ou le motif du refus), les pastilles d'affixe du Champion et les touches ; le nom
## de l'affixe choisi s'écrit sous « Champion », dans sa niche.
## Affichage seul : `entries` vient du directeur. Réglages : `hud.json > pvp_hud > menu`.

const Kit := preload("res://src/ui/pvp/pvp_forge_draw.gd")
const Model := preload("res://src/ui/pvp/pvp_hud_model.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")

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
	return float(m.get("arch_w_px", 132.0)) * float(n) + float(m.get("gap_px", 8.0)) * float(n - 1)


## Centre du menu (px) : au milieu de l'écran, décalé à gauche quand il toucherait la plaque de Rancune.
func _cx() -> float:
	return minf(size.x * 0.5, size.x - float(_m().get("right_reserve_px", 340.0)) - _total_width() * 0.5)


## Rectangle de la niche `i` (px), ogive choisie montée de `lift_px`.
func arch_rect(i: int) -> Rect2:
	var m := _m()
	var w := float(m.get("arch_w_px", 132.0))
	var h := float(m.get("arch_h_px", 228.0))
	var x := _cx() - _total_width() * 0.5 + (w + float(m.get("gap_px", 8.0))) * float(i)
	var y := size.y - float(m.get("bottom_px", 292.0)) - h
	if i == cursor:
		y -= float(m.get("lift_px", 12.0))
	return Rect2(x, y, w, h)


## Rectangle du cartouche du bas (effet ou refus, affixe, touches).
func footer_rect() -> Rect2:
	var m := _m()
	var total := _total_width()
	return Rect2(_cx() - total * 0.5, size.y - float(m.get("bottom_px", 292.0)) + 8.0, total, float(m.get("footer_h_px", 62.0)))


## Rectangle de tout le menu (arcade + cartouche) : pour vérifier qu'il laisse le centre de l'écran libre.
func bounds() -> Rect2:
	var m := _m()
	var top := size.y - float(m.get("bottom_px", 292.0)) - float(m.get("arch_h_px", 228.0)) - float(m.get("lift_px", 12.0))
	return Rect2(_cx() - _total_width() * 0.5, top, _total_width(), footer_rect().end.y - top)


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


## Étiquette courte de la traverse d'un envoi refusé : dit quoi faire (« MANQUE 3 », attente chiffrée).
func tag_text(e: Dictionary) -> String:
	var reason := str(e.get("reason", ""))
	if reason == "funds":
		return tr("pvp.tag.funds").format({"n": maxi(ceili(float(e.get("price", 0)) - rancune), 1)})
	var tag := tr(Model.reason_tag_key(reason))
	var wait := Model.reason_wait(e, now)
	if wait > 0.0:
		tag += " " + Model.clock_text(ceilf(wait))
	return tag


func _draw() -> void:
	if open_amount <= 0.01 or entries.is_empty():
		return
	var a := open_amount
	var waiting := pending_left > 0.0
	draw_set_transform(Vector2(0.0, (1.0 - a) * 30.0))
	for i in entries.size():
		if i != cursor:
			_draw_arch(i, a * (0.5 if waiting else 1.0), waiting)
	if cursor >= 0 and cursor < entries.size():
		_draw_arch(cursor, a * (0.5 if waiting else 1.0), waiting)
	if waiting:
		_draw_wait_bar(a)
	_draw_footer(a)
	draw_set_transform(Vector2.ZERO)


func _bar(br: Rect2, a: float) -> void:
	draw_rect(br, Color(_pal["iron"] as Color, a))
	draw_rect(br.grow_individual(0.0, -2.0, 0.0, -2.0), Color(_pal["iron_dark"] as Color, 0.94 * a))
	draw_line(br.position + Vector2(0.0, 1.0), Vector2(br.end.x, br.position.y + 1.0), Color(_pal["iron_light"] as Color, 0.7 * a), 1.0)
	for rx: float in [br.position.x + 8.0, br.end.x - 8.0]:
		Kit.rivet(self, Vector2(rx, br.get_center().y), 3.5, Color(_pal["iron_light"] as Color, a))


## Une seule traverse sur toute l'arcade : « EN ATTENTE DE L'ALLIÉ · 5 s ».
func _draw_wait_bar(a: float) -> void:
	var m := _m()
	var px := int(m.get("tag_px", 20)) + 4
	var first := arch_rect(0 if cursor != 0 else mini(1, entries.size() - 1))
	var br := Rect2(_cx() - _total_width() * 0.5 - 6.0, first.end.y - 96.0, _total_width() + 12.0, 42.0)
	_bar(br, a)
	var txt := tr("pvp.menu.waiting_ally").format({"s": ceili(pending_left)})
	Kit.text(self, UiFonts.celeste_tech(), Vector2(br.position.x, br.position.y + (42.0 - float(px) * 1.26) * 0.5), txt, px,
		Color(_pal["ink"] as Color, a), HORIZONTAL_ALIGNMENT_CENTER, br.size.x)


func _draw_arch(i: int, a: float, waiting: bool) -> void:
	var m := _m()
	var e: Dictionary = entries[i]
	var r := arch_rect(i)
	var sel := i == cursor
	var ok := bool(e.get("ok", false))
	var ink: Color = _pal["ink"]
	var dim := 1.0 if (ok or waiting) else float(m.get("dim", 0.5))
	# les ogives non choisies laissent voir le jeu derrière
	Kit.arch(self, r, _pal, cold if sel else (_pal["brass"] as Color), a * (1.0 if sel else float(m.get("idle_alpha", 0.75))), sel)
	var cx := r.get_center().x
	Kit.text(self, UiFonts.celeste_number(), Vector2(r.position.x, r.position.y + 18.0), str(i + 1), 18, Color(_pal["brass"] as Color, a),
		HORIZONTAL_ALIGNMENT_CENTER, r.size.x)
	var icon := float(m.get("icon_px", 56.0))
	var icon_r := Rect2(cx - icon * 0.5, r.position.y + 42.0, icon, icon)
	Kit.glyph(self, str(e["kind"]), icon_r, Color(ink if (ok or waiting) else (_pal["iron_light"] as Color), a))
	var name_px := int(m.get("name_px", 22))
	var title := UiFonts.celeste_title()
	var y := icon_r.end.y + 2.0
	var refused := str(e.get("reason", "")) != "" and not waiting
	var lines := fit_lines(title, str(e.get("name", "")), name_px, r.size.x - 18.0)
	for line: String in lines:
		Kit.text(self, title, Vector2(r.position.x + 2.0, y), line, name_px, Color(ink, a * dim), HORIZONTAL_ALIGNMENT_CENTER, r.size.x - 4.0)
		y += float(name_px) * 1.02
	# poinçon du prix au pied de la niche
	var price_px := int(m.get("price_px", 28))
	var pr := Rect2(r.position.x + 16.0, r.end.y - 48.0, r.size.x - 32.0, 38.0)
	var can_pay := rancune >= float(e.get("price", 0))
	Kit.plate(self, pr, 8.0, _pal, a * (1.0 if ok else 0.85), cold if sel else null)
	var price := str(int(e.get("price", 0)))
	var num := UiFonts.celeste_number()
	var units := int(e.get("units", 0))
	var extra := tr("pvp.menu.units").format({"n": units}) if units > 1 else ""
	var ew := Kit.text_width(UiFonts.celeste_tech(), extra, 18) + 10.0 if extra != "" else 0.0
	var pw := Kit.text_width(num, price, price_px) + 28.0 + ew
	var px0 := pr.get_center().x - pw * 0.5
	var pay_col := Color(ink, a * (1.0 if can_pay else 0.55))
	if extra != "":
		Kit.text(self, UiFonts.celeste_tech(), Vector2(px0, pr.position.y + 9.0), extra, 18, Color(ink, a * 0.8))
	Kit.glyph(self, "caltrop", Rect2(px0 + ew, pr.position.y + 8.0, 22.0, 22.0), pay_col)
	Kit.text(self, num, Vector2(px0 + ew + 28.0, pr.position.y + (38.0 - float(price_px) * 1.26) * 0.5), price, price_px, pay_col)
	# traverse du refus : une barre de fer en travers de la niche, avec ce qu'il manque
	if refused:
		var tag_px := int(m.get("tag_px", 20))
		var font := UiFonts.celeste_tech()
		var room := r.size.x + 6.0 - 28.0
		var tag := tag_text(e)
		# une ligne si elle tient, sinon deux (coupe au mot) : jamais de mot tronqué
		var tag_lines := PackedStringArray([tag])
		var size_px := tag_px
		if Kit.text_width(font, tag, tag_px) > room:
			size_px = tag_px - 2
			tag_lines = fit_lines(font, tag, size_px, room)
			for l: String in tag_lines:
				if Kit.text_width(font, l, size_px) > room:
					size_px = tag_px - 4
		var line_h := float(size_px) * 1.12
		var bh := 32.0 if tag_lines.size() == 1 else line_h * 2.0 + 8.0
		var br := Rect2(r.position.x - 3.0, r.end.y - 52.0 - bh, r.size.x + 6.0, bh)
		_bar(br, a)
		var ty := br.position.y + (bh - line_h * float(tag_lines.size())) * 0.5 - float(size_px) * 0.07
		for l: String in tag_lines:
			Kit.text(self, font, Vector2(br.position.x + 14.0, ty), l, size_px, Color(ink, a), HORIZONTAL_ALIGNMENT_CENTER, room)
			ty += line_h
	elif sel and lines.size() == 1 and not (e.get("affixes", []) as Array).is_empty():
		# affixe choisi, sous le nom du Champion
		var al := str((e.get("affix_labels", {}) as Dictionary).get(affix, ""))
		Kit.text(self, UiFonts.celeste_tech(), Vector2(r.position.x + 2.0, y + 2.0), al, int(m.get("tag_px", 20)), Color(cold, a),
			HORIZONTAL_ALIGNMENT_CENTER, r.size.x - 4.0)
	elif bool(e.get("confirm", false)) and ok and lines.size() == 1:
		# deux écussons : cet envoi demande l'accord d'un allié
		Kit.team_shape(self, true, Rect2(cx - 17.0, y + 4.0, 15.0, 17.0), Color(cold, a))
		Kit.team_shape(self, true, Rect2(cx + 2.0, y + 4.0, 15.0, 17.0), Color(cold, a))


func _draw_footer(a: float) -> void:
	if cursor < 0 or cursor >= entries.size():
		return
	var m := _m()
	var e: Dictionary = entries[cursor]
	var r := footer_rect()
	var ink: Color = _pal["ink"]
	Kit.plate(self, r, 12.0, _pal, a)
	var px := int(m.get("effect_px", 22))
	var body := UiFonts.body()
	var tech := UiFonts.celeste_tech()
	var ty := r.position.y + (r.size.y - float(px) * 1.26) * 0.5
	var x := r.position.x + 24.0
	var title := UiFonts.celeste_title()
	var name_s := str(e.get("name", ""))
	Kit.text(self, title, Vector2(x, ty - 3.0), name_s, px + 4, Color(cold, a))
	x += Kit.text_width(title, name_s, px + 4) + 14.0
	Kit.rivet(self, Vector2(x, r.get_center().y), 3.5, Color(_pal["brass"] as Color, a))
	x += 14.0
	var reason := str(e.get("reason", ""))
	if pending_left > 0.0 or reason != "":
		# refusé : le motif prend la place de l'effet (en encre : le cuivre est réservé à ce qui vient de l'adversaire)
		var why := tr("pvp.refuse.pending") if pending_left > 0.0 else tr(Model.reason_key(reason))
		Kit.text(self, tech, Vector2(x, ty), Kit.fit_words(tech, why, px, r.end.x - 24.0 - x), px, Color(ink, 0.8 * a))
		return
	# à droite : les touches ; au milieu : l'effet, coupé au mot s'il ne tient pas
	var right_px := int(m.get("tag_px", 20))
	var right_x := r.end.x - 24.0
	var send_txt := tr("pvp.menu.hint_send")
	var sw := Kit.text_width(tech, send_txt, right_px)
	Kit.text(self, tech, Vector2(right_x - sw, ty + 1.0), send_txt, right_px, Color(ink, 0.9 * a))
	right_x -= sw + 10.0
	var kw := Kit.keycap_width(str(hints.get("send", "")), right_px)
	Kit.keycap(self, Vector2(right_x - kw, ty - 3.0), str(hints.get("send", "")), right_px, _pal, a, cold)
	right_x -= kw + 22.0
	if bool(e.get("confirm", false)):
		var need := tr("pvp.menu.needs_ally")
		var nw := Kit.text_width(tech, need, right_px)
		Kit.text(self, tech, Vector2(right_x - nw, ty + 1.0), need, right_px, Color(cold, a))
		Kit.team_shape(self, true, Rect2(right_x - nw - 24.0, ty + 3.0, 16.0, 19.0), Color(cold, a))
		right_x -= nw + 46.0
	# affixes du Champion : pastilles dans le cartouche, nom de celle choisie, touches ↑ ↓
	var affixes: Array = e.get("affixes", [])
	if not affixes.is_empty():
		var step := 34.0
		var akw := Kit.keycap_width(str(hints.get("affix", "")), right_px)
		var block := akw + 10.0 + step * float(affixes.size())
		var ax := right_x - block
		Kit.keycap(self, Vector2(ax, ty - 3.0), str(hints.get("affix", "")), right_px, _pal, a)
		ax += akw + 10.0
		for i in affixes.size():
			var on := str(affixes[i]) == affix
			var gr := Rect2(ax + step * float(i) + 3.0, r.get_center().y - 14.0, 28.0, 28.0)
			Kit.glyph(self, str(affixes[i]), gr, Color(ink if on else (_pal["iron_light"] as Color), a))
			if on:
				draw_line(Vector2(gr.position.x, gr.end.y + 4.0), Vector2(gr.end.x, gr.end.y + 4.0), Color(cold, a), 2.0)
		right_x -= block + 22.0
	var room := right_x - x
	if room > 80.0:
		var effect := str(e.get("effect", ""))
		var epx := px if Kit.text_width(body, effect, px) <= room else px - 2
		Kit.text(self, body, Vector2(x, ty + float(px - epx) * 0.6), Kit.fit_words(body, effect, epx, room), epx, Color(ink, a))
