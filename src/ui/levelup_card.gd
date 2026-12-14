extends RefCounted
## Fabrique des cartes de l'écran d'amélioration (GDD Écran d'amélioration R2, R3, R9 ; Visual/Audio Requirements).
## Une carte = éclat de verre teinté (UiTheme.card_style) + cadre propre à la rareté, dessiné par-dessus :
## la rareté se lit sans la couleur (libellé, rangée de losanges pleins = rang, motif des coins), et l'Unique a un
## liseré arc-en-ciel animé et la liste complète de ses effets générés. Textes et décisions : `levelup_model.gd`.

const UiTheme := preload("res://src/ui/ui_theme.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const LevelupModel := preload("res://src/ui/levelup_model.gd")
const Transformations := preload("res://src/gameplay/items/transformations.gd")
const CardArt := preload("res://src/ui/levelup_card_art.gd")
const HudForgeSkin := preload("res://src/ui/hud_forge_skin.gd")
const GameData := preload("res://src/core/game_data.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
## Cadres v3 par famille de rareté (maquette du 2026-12-14) : fer (commun, rare), argent violet (super rare, épique),
## or (légendaire, unique). La rareté se lit aussi au libellé et à la couleur.
const FORGED_FRAMES := {
	"commun": "res://assets/ui/v3/card_common_1x.png", "rare": "res://assets/ui/v3/card_common_1x.png",
	"super_rare": "res://assets/ui/v3/card_epic_1x.png", "epique": "res://assets/ui/v3/card_epic_1x.png",
	"legendaire": "res://assets/ui/v3/card_legendary_1x.png", "unique": "res://assets/ui/v3/card_legendary_1x.png",
}

## Hauteur minimale avec l'illustration (audit visuel 2026-12-03, axe 8 : 380 → 450)
const CARD_SIZE := Vector2(330, 450)
const TEXT_WIDTH := 262.0
## Tailles en pixels sur la base 1920×1080 : texte courant au plancher UiTheme.TEXT_MIN (R9, audit 2026-12-04 point 20)
const BODY := UiTheme.TEXT_MIN
const NAME_SIZE := 24
## Bande de cartes en coop (plan multijoueur E05c ; GDD Multijoueur PVE, Améliorations, règle 5) : cartes plus
## étroites, texte d'au moins 18 px à 1080p (échelle d'interface 1,25) ; seule la carte sélectionnée montre ses détails.
const BAND_WIDTH := 260.0
const BAND_TEXT_WIDTH := 216.0
const BAND_BODY := UiTheme.TEXT_MIN
const BAND_NAME_SIZE := 20
## Teinte des cartes non choisies dans la bande (1 = pleine lumière).
const BAND_DIM := 0.62
const BETTER := Color(0.55, 1.0, 0.6)
const WORSE := Color(1.0, 0.5, 0.45)
const NEUTRAL := Color(0.76, 0.76, 0.80)


## Cadre dessiné au-dessus de la carte. Motif par rang : 0 rien, 1 coins, 2 coins doubles, 3 coins + barres latérales,
## 4 bordure pleine épaisse, 5 (Unique) lumière multicolore qui fait le tour du cadre. Ne capte jamais la souris.
class RarityFrame extends Control:
	var rank := 0
	var color := Color.WHITE
	var _hue := 0.0

	func _ready() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE
		set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
		resized.connect(queue_redraw)
		set_process(rank >= 5)

	func _process(delta: float) -> void:
		_hue = fposmod(_hue + delta * 0.22, 1.0)
		queue_redraw()

	func _draw() -> void:
		var r := Rect2(Vector2(10, 10), size - Vector2(20, 20))
		var c := color
		if rank >= 5:
			_draw_orbit(r)
			return
		if rank >= 4:
			draw_rect(r, c, false, 4.0, true)
			_corners(r, c.lightened(0.4), 30.0, 3.0)
			return
		if rank >= 1:
			_corners(r, c, 22.0, 3.0)
		if rank >= 2:
			_corners(r.grow(-8.0), c, 14.0, 2.0)
		if rank >= 3:
			var mid := r.size.y * 0.5
			draw_line(Vector2(r.position.x, r.position.y + mid - 50), Vector2(r.position.x, r.position.y + mid + 50), c, 3.0)
			draw_line(Vector2(r.end.x, r.position.y + mid - 50), Vector2(r.end.x, r.position.y + mid + 50), c, 3.0)

	## Unique (retour de Juan David du 2026-12-14) : une lumière multicolore fait le tour du cadre. Liseré irisé
	## discret sur tout le tour, halo large, et deux traînées lumineuses opposées qui tournent (tête presque blanche).
	func _draw_orbit(r: Rect2) -> void:
		var n := 180
		var pts := PackedVector2Array()
		for i in n + 1:
			pts.append(_perimeter(r, float(i) / float(n)))
		var base := PackedColorArray()
		var halo := PackedColorArray()
		for i in n + 1:
			var hue := fposmod(float(i) / float(n) + _hue, 1.0)
			base.append(Color.from_hsv(hue, 0.55, 1.0, 0.55))
			halo.append(Color.from_hsv(hue, 0.7, 1.0, 0.12))
		draw_polyline_colors(pts, halo, 10.0, true)
		draw_polyline_colors(pts, base, 2.0, true)
		for head_offset in [0.0, 0.5]:
			var head := fposmod(_hue * 1.6 + head_offset, 1.0)
			var trail := PackedVector2Array()
			var cols := PackedColorArray()
			var steps := 40
			for k in steps + 1:
				var u := float(k) / float(steps)   # 0 = queue, 1 = tête
				var at := fposmod(head - 0.22 * (1.0 - u), 1.0)
				trail.append(_perimeter(r, at))
				var col := Color.from_hsv(fposmod(at + _hue, 1.0), lerpf(0.8, 0.15, u * u), 1.0, u * u)
				cols.append(col)
			draw_polyline_colors(trail, cols, 4.0, true)
			var tip := _perimeter(r, head)
			draw_circle(tip, 7.0, Color(1, 1, 1, 0.18))
			draw_circle(tip, 3.0, Color(1, 1, 1, 0.9))

	## Point du contour de `r` à la fraction `t` (0..1) de son périmètre, sens horaire depuis le coin haut gauche.
	func _perimeter(r: Rect2, t: float) -> Vector2:
		var w := r.size.x
		var h := r.size.y
		var d := fposmod(t, 1.0) * 2.0 * (w + h)
		if d < w:
			return r.position + Vector2(d, 0)
		d -= w
		if d < h:
			return Vector2(r.end.x, r.position.y + d)
		d -= h
		if d < w:
			return Vector2(r.end.x - d, r.end.y)
		return Vector2(r.position.x, r.end.y - (d - w))

	func _corners(r: Rect2, c: Color, length: float, width: float) -> void:
		for corner in [r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]:
			var sx := 1.0 if corner.x <= r.position.x + 0.1 else -1.0
			var sy := 1.0 if corner.y <= r.position.y + 0.1 else -1.0
			draw_line(corner, corner + Vector2(length * sx, 0), c, width, true)
			draw_line(corner, corner + Vector2(0, length * sy), c, width, true)


## « ◆◆◆◇◇◇ » : rang de rareté lisible en niveaux de gris.
static func _t(msgid: String) -> String:
	return TranslationServer.translate(msgid)


## Ligne de rareté « [2]  ◆◆◆◇◇◇  SUPER RARE » : espaces insécables dans le nom de rareté et entre la touche et les
## losanges, pour qu'une carte étroite coupe la ligne en deux blocs entiers (« [2] ◆◆◆◇◇◇ » puis « SUPER RARE ») et
## jamais au milieu du nom (audit AAA 2026-12-09, lot 3 : « SUPER » / « RARE » sur deux lignes).
static func rarity_text(index: int, rank: int, rarity_label: String) -> String:
	const NBSP := "\u00a0"
	return "[%d]%s%s  %s" % [index + 1, NBSP + NBSP, rank_pips(rank), rarity_label.to_upper().replace(" ", NBSP)]


static func rank_pips(rank: int) -> String:
	var out := ""
	for i in LevelupModel.RARITY_ORDER.size():
		out += "◆" if i <= rank else "◇"
	return out


## Lignes de comparaison avant → après (Stats F1) : [{text, color}] ; [] si le héros n'a pas de bloc de stats.
static func preview_lines(player: Node, item: Dictionary) -> Array:
	var out: Array = []
	if player == null or not item.has("stats"):
		return out
	var block: Object = player.get("stat_block")
	if block == null:
		return out
	for p: Dictionary in HudModel.item_preview(block, item, StatCatalog.apply_item, HudModel.stat_context(player)):
		if p["unchanged"]:
			out.append({"text": _t("%s : %s · inchangé") % [p["label"], p["after"]], "color": NEUTRAL})
		else:
			out.append({"text": "%s : %s → %s" % [p["label"], p["before"], p["after"]], "color": BETTER if p["better"] else WORSE})
	return out


## Construit la carte d'un objet. `on_pick` est appelé avec l'index à l'appui (déclenchement à l'appui : un clic
## commencé pendant le verrou ne valide jamais au relâchement).
## `band` (coop) : carte compacte de la bande (rareté, nom, étiquettes, exemplaires), sans focus ni souris (la souris
## reste capturée pour le combat) ; son texte complet s'affiche à côté de la rangée (`detail_lines`).
static func build(item: Dictionary, index: int, player: Node, on_pick: Callable, band: bool = false) -> Button:
	var rarity := str(item.get("rarity", "commun"))
	var rank := LevelupModel.rarity_rank(rarity)
	var info := ItemDB.rarity_info(rarity)
	var color := Color(str(info.get("color", "#ffffff")))
	var unique := LevelupModel.is_unique(item)
	var button := Button.new()
	button.name = "Card%d" % index
	button.custom_minimum_size = Vector2(BAND_WIDTH, 0.0) if band else CARD_SIZE
	var style := UiTheme.card_style(color)
	var hover := UiTheme.card_style(color, true)
	var forged := not band and HudForgeSkin.enabled(GameData.get_domain("hud"))
	if forged:
		style = forged_frame(rarity, false)
		hover = forged_frame(rarity, true)
	var body := BAND_BODY if band else BODY
	var width := BAND_TEXT_WIDTH if band else TEXT_WIDTH
	if band:
		button.focus_mode = Control.FOCUS_NONE
		button.mouse_filter = Control.MOUSE_FILTER_IGNORE
		button.set_meta("style_normal", style)
		button.set_meta("style_selected", hover)
	button.add_theme_stylebox_override("normal", style)
	button.add_theme_stylebox_override("disabled", style)
	button.add_theme_stylebox_override("hover", hover)
	button.add_theme_stylebox_override("pressed", hover)
	button.add_theme_stylebox_override("focus", hover)
	button.action_mode = BaseButton.ACTION_MODE_BUTTON_PRESS
	button.disabled = true
	button.pressed.connect(on_pick.bind(index))

	# Fond sombre sous le texte : la carte de verre laissait voir les ennemis derrière (lisibilité en combat)
	var shade := ColorRect.new()
	shade.color = Color(UiTheme.INK, 0.62)
	shade.mouse_filter = Control.MOUSE_FILTER_IGNORE
	shade.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 22)
	button.add_child(shade)

	# Illustration (solo seulement : la bande coop reste compacte pour ne pas couvrir le héros)
	var art: Control = null
	if not band:
		art = CardArt.build(item, color)
		button.add_child(art)
		for sig: Signal in [button.mouse_entered, button.focus_entered]:
			sig.connect(CardArt.set_highlight.bind(art, true))
		for sig: Signal in [button.mouse_exited, button.focus_exited]:
			sig.connect(CardArt.set_highlight.bind(art, false))

	var frame := RarityFrame.new()
	frame.name = "Frame"
	frame.rank = rank
	frame.color = color
	frame.visible = not forged or rank >= 5   # v3 : le cadre de fer / argent / or porte la rareté
	button.add_child(frame)

	var box := VBoxContainer.new()
	box.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 16 if band else 34)
	box.add_theme_constant_override("separation", 5)
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	button.add_child(box)
	if art != null:
		var art_space := Control.new()
		art_space.name = "ArtSpace"
		art_space.custom_minimum_size = Vector2(0, CardArt.text_offset())
		art_space.mouse_filter = Control.MOUSE_FILTER_IGNORE
		box.add_child(art_space)

	var rarity_line := label(rarity_text(index, rank, str(info.get("label", rarity))), body, color, width)
	rarity_line.name = "Rarity"
	# Inter : la touche « [1] » doit se lire comme les touches 1 / 2 / 3 de l'aide (le 1 de Cinzel se lit I)
	rarity_line.add_theme_font_override("font", UiTheme.number_font())
	box.add_child(rarity_line)
	var item_name := label(str(item.get("name", "?")), BAND_NAME_SIZE if band else NAME_SIZE, Color.WHITE, width)
	item_name.name = "Name"
	item_name.add_theme_font_override("font", UiTheme.title_font())
	box.add_child(item_name)
	if forged:
		rarity_line.add_theme_font_override("font", UiFonts.celeste_tech())
		rarity_line.add_theme_color_override("font_color", color.lerp(Color8(226, 204, 151), 0.35))
		item_name.add_theme_color_override("font_color", Color8(237, 230, 214))
		# Le nom tient sur une ligne : la police descend de 30 à 22 px plutôt que d'allonger la carte.
		fit_one_line(item_name, 30, 22, width)
	if unique and not band and not forged:
		box.add_child(label(_t("Objet généré"), body, UiTheme.GOLD, width))
	var tags := LevelupModel.tags_for(item)
	if forged and tags.size() > 2:
		tags = tags.slice(0, 2)
	if not tags.is_empty():
		var tag_label := label(" · ".join(tags), body, UiTheme.ACCENT, width)
		tag_label.name = "Tags"
		box.add_child(tag_label)
	if not band:
		if unique and forged:
			# v3 : les statistiques s'affichent en « avant → après » plus bas ; seul l'effet spécial reste en texte.
			var effect_text := LevelupModel.effect_lines(item)
			if str(item.get("special", "")) != "" and not effect_text.is_empty():
				box.add_child(label(effect_text[effect_text.size() - 1].trim_prefix("• "), BODY, Color8(222, 214, 198)))
		elif unique:
			for line in LevelupModel.effect_lines(item):
				box.add_child(label("• " + line, BODY, Color(0.92, 0.92, 0.96)))
		else:
			box.add_child(label(str(item.get("description", "")), BODY, Color(0.85, 0.85, 0.9)))
		var spacer := Control.new()
		spacer.size_flags_vertical = Control.SIZE_EXPAND_FILL
		spacer.mouse_filter = Control.MOUSE_FILTER_IGNORE
		box.add_child(spacer)
		for p: Dictionary in preview_lines(player, item):
			box.add_child(label(str(p["text"]), BODY, p["color"]))
	var owned := 0
	if player != null:
		owned = int((player.get("inventory") as Dictionary).get(str(item.get("id", "")), 0))
	var owned_label := label(LevelupModel.owned_text(owned), body, Color(0.6, 0.9, 1.0), width)
	owned_label.name = "Owned"
	box.add_child(owned_label)
	# Progression vers une transformation (GDD Objets & raretés R14, R15) : « Puissance 2/3 → Bourreau »
	if player != null and not unique and not band:
		var progress := Transformations.card_progress(player.get("picked_items"), str(player.get("hero_id")), item, ItemDB.data())
		if not progress.is_empty():
			var transfo := label(str(progress["text"]), body, progress["color"], width)
			transfo.name = "Transfo"
			if bool(progress["completes"]):
				transfo.add_theme_font_override("font", UiTheme.tech_font())
			box.add_child(transfo)
	if forged:
		_center_forged(box)
	var min_height := 0.0 if band else CARD_SIZE.y
	var padding := 34.0 if band else 68.0
	var fit_content := func() -> void:
		if is_instance_valid(button) and is_instance_valid(box):
			button.custom_minimum_size.y = maxf(min_height, box.get_combined_minimum_size().y + padding)
	box.minimum_size_changed.connect(fit_content, CONNECT_DEFERRED)
	fit_content.call_deferred()
	if band:
		set_band_selected(button, false)
	return button


## Carte v3 (maquette level-up v5) : texte centré, étiquettes en petites capitales sobres, description en encre.
static func _center_forged(box: VBoxContainer) -> void:
	for child in box.get_children():
		var l := child as Label
		if l == null:
			continue
		l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		if l.name == &"Tags":
			l.uppercase = true
			l.add_theme_font_override("font", UiFonts.celeste_tech())
			l.add_theme_color_override("font_color", Color8(181, 173, 158))
		elif l.name == &"Name" or l.name == &"Rarity":
			continue
		elif l.get_theme_color("font_color").is_equal_approx(Color(0.85, 0.85, 0.9)):
			l.add_theme_color_override("font_color", Color8(222, 214, 198))


## Cadre v3 de la rareté `rarity` (9 tranches) ; `lit` : survol / sélection, un peu plus clair.
static func forged_frame(rarity: String, lit: bool) -> StyleBoxTexture:
	var sb := StyleBoxTexture.new()
	sb.texture = load(str(FORGED_FRAMES.get(rarity, FORGED_FRAMES["commun"])))
	sb.texture_margin_left = 26
	sb.texture_margin_right = 26
	sb.texture_margin_top = 26
	sb.texture_margin_bottom = 26
	sb.set_content_margin_all(0)
	if lit:
		sb.modulate_color = Color(1.25, 1.2, 1.15)
	return sb


## Bande de cartes : la carte sélectionnée est mise en avant (cadre éclairé) ; toutes restent compactes (rareté, nom,
## étiquettes, exemplaires) pour ne jamais couvrir le héros ; le texte complet de la carte choisie s'affiche à côté de
## la rangée (`detail_lines`).
static func set_band_selected(card: Button, selected: bool) -> void:
	if not card.has_meta("style_normal"):
		return
	var style: StyleBox = card.get_meta("style_selected") if selected else card.get_meta("style_normal")
	card.add_theme_stylebox_override("normal", style)
	card.add_theme_stylebox_override("disabled", style)
	# Les autres cartes sont assombries (teinte seulement : l'opacité reste au verrou anti-clic de l'écran)
	var tint := 1.0 if selected else BAND_DIM
	card.modulate = Color(tint, tint, tint, card.modulate.a)


## Texte complet d'une carte, une entrée par ligne : effets (ou description), comparaison avant → après, progression
## vers une transformation. [{"text": String, "color": Color}] — sert au panneau de détail de la bande (coop).
static func detail_lines(item: Dictionary, player: Node) -> Array:
	var out: Array = []
	var unique := LevelupModel.is_unique(item)
	if unique:
		for line in LevelupModel.effect_lines(item):
			out.append({"text": "• " + line, "color": Color(0.92, 0.92, 0.96)})
	elif str(item.get("description", "")) != "":
		out.append({"text": str(item.get("description", "")), "color": Color(0.85, 0.85, 0.9)})
	out.append_array(preview_lines(player, item))
	if player != null and not unique:
		var progress := Transformations.card_progress(player.get("picked_items"), str(player.get("hero_id")), item, ItemDB.data())
		if not progress.is_empty():
			out.append({"text": str(progress["text"]), "color": progress["color"]})
	return out


## Libellé de carte : retour à la ligne, ne capte pas la souris. Taille ≥ 18 px à 1080p (R9).
static func label(text: String, size: int, color: Color, width: float = TEXT_WIDTH) -> Label:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.custom_minimum_size = Vector2(width, 0)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l


## Garde `l` sur une seule ligne dans `width` : taille de police de `max_size` à `min_size`, puis points de suspension.
static func fit_one_line(l: Label, max_size: int, min_size: int, width: float) -> void:
	l.autowrap_mode = TextServer.AUTOWRAP_OFF
	l.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	l.clip_text = true
	var font := l.get_theme_font("font")
	var size := max_size
	while size > min_size and font != null and font.get_string_size(l.text, HORIZONTAL_ALIGNMENT_LEFT, -1, size).x > width:
		size -= 1
	l.add_theme_font_size_override("font_size", size)
