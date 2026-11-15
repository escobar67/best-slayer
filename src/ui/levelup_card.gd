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

const CARD_SIZE := Vector2(330, 380)
const TEXT_WIDTH := 262.0
## Tailles en pixels de la fenêtre de base 1152×648 (étirée ×1,67 à 1080p) : 13 → ~22 px, 17 → ~28 px à 1080p (R9 : ≥ 18 px)
const BODY := 13
const NAME_SIZE := 24
const BETTER := Color(0.55, 1.0, 0.6)
const WORSE := Color(1.0, 0.5, 0.45)
const NEUTRAL := Color(0.76, 0.76, 0.80)


## Cadre dessiné au-dessus de la carte. Motif par rang : 0 rien, 1 coins, 2 coins doubles, 3 coins + barres latérales,
## 4 bordure pleine épaisse, 5 (Unique) bordure arc-en-ciel animée. Ne capte jamais la souris.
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
		_hue = fposmod(_hue + delta * 0.35, 1.0)
		queue_redraw()

	func _draw() -> void:
		var r := Rect2(Vector2(10, 10), size - Vector2(20, 20))
		var c := color
		if rank >= 5:
			# Liseré arc-en-ciel : 4 côtés, teintes décalées qui tournent
			var pts := [r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]
			for i in 4:
				var col := Color.from_hsv(fposmod(_hue + float(i) * 0.25, 1.0), 0.75, 1.0)
				draw_line(pts[i], pts[(i + 1) % 4], col, 4.0, true)
			_corners(r, Color.WHITE, 26.0, 3.0)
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

	func _corners(r: Rect2, c: Color, length: float, width: float) -> void:
		for corner in [r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]:
			var sx := 1.0 if corner.x <= r.position.x + 0.1 else -1.0
			var sy := 1.0 if corner.y <= r.position.y + 0.1 else -1.0
			draw_line(corner, corner + Vector2(length * sx, 0), c, width, true)
			draw_line(corner, corner + Vector2(0, length * sy), c, width, true)


## « ◆◆◆◇◇◇ » : rang de rareté lisible en niveaux de gris.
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
			out.append({"text": "%s : %s · inchangé" % [p["label"], p["after"]], "color": NEUTRAL})
		else:
			out.append({"text": "%s : %s → %s" % [p["label"], p["before"], p["after"]], "color": BETTER if p["better"] else WORSE})
	return out


## Construit la carte d'un objet. `on_pick` est appelé avec l'index à l'appui (déclenchement à l'appui : un clic
## commencé pendant le verrou ne valide jamais au relâchement).
static func build(item: Dictionary, index: int, player: Node, on_pick: Callable) -> Button:
	var rarity := str(item.get("rarity", "commun"))
	var rank := LevelupModel.rarity_rank(rarity)
	var info := ItemDB.rarity_info(rarity)
	var color := Color(str(info.get("color", "#ffffff")))
	var unique := LevelupModel.is_unique(item)
	var button := Button.new()
	button.name = "Card%d" % index
	button.custom_minimum_size = CARD_SIZE
	var style := UiTheme.card_style(color)
	var hover := UiTheme.card_style(color, true)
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

	var frame := RarityFrame.new()
	frame.name = "Frame"
	frame.rank = rank
	frame.color = color
	button.add_child(frame)

	var box := VBoxContainer.new()
	box.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 34)
	box.add_theme_constant_override("separation", 5)
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	button.add_child(box)

	var rarity_line := label("[%d]  %s  %s" % [index + 1, rank_pips(rank), str(info.get("label", rarity)).to_upper()], BODY, color)
	rarity_line.name = "Rarity"
	rarity_line.add_theme_font_override("font", UiTheme.tech_font())
	box.add_child(rarity_line)
	var item_name := label(str(item.get("name", "?")), NAME_SIZE, Color.WHITE)
	item_name.name = "Name"
	item_name.add_theme_font_override("font", UiTheme.title_font())
	box.add_child(item_name)
	if unique:
		box.add_child(label("Objet généré", BODY, UiTheme.GOLD))
	var tags := LevelupModel.tags_for(item)
	if not tags.is_empty():
		var tag_label := label(" · ".join(tags), BODY, UiTheme.ACCENT)
		tag_label.name = "Tags"
		box.add_child(tag_label)
	if unique:
		for line in LevelupModel.effect_lines(item):
			box.add_child(label("• " + line, BODY, Color(0.92, 0.92, 0.96)))
	else:
		var description := label(str(item.get("description", "")), BODY, Color(0.85, 0.85, 0.9))
		box.add_child(description)
	var spacer := Control.new()
	spacer.size_flags_vertical = Control.SIZE_EXPAND_FILL
	spacer.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_child(spacer)
	for p: Dictionary in preview_lines(player, item):
		box.add_child(label(str(p["text"]), BODY, p["color"]))
	var owned := 0
	if player != null:
		owned = int((player.get("inventory") as Dictionary).get(str(item.get("id", "")), 0))
	var owned_label := label(LevelupModel.owned_text(owned), BODY, Color(0.6, 0.9, 1.0))
	owned_label.name = "Owned"
	box.add_child(owned_label)
	# Progression vers une transformation (GDD Objets & raretés R14, R15) : « Puissance 2/3 → Bourreau »
	if player != null and not unique:
		var progress := Transformations.card_progress(player.get("picked_items"), str(player.get("hero_id")), item, ItemDB.data())
		if not progress.is_empty():
			var transfo := label(str(progress["text"]), BODY, progress["color"])
			transfo.name = "Transfo"
			if bool(progress["completes"]):
				transfo.add_theme_font_override("font", UiTheme.tech_font())
			box.add_child(transfo)
	var fit_content := func() -> void:
		if is_instance_valid(button) and is_instance_valid(box):
			button.custom_minimum_size.y = maxf(CARD_SIZE.y, box.get_combined_minimum_size().y + 68.0)
	box.minimum_size_changed.connect(fit_content, CONNECT_DEFERRED)
	fit_content.call_deferred()
	return button


## Libellé de carte : retour à la ligne, ne capte pas la souris. Taille ≥ 18 px à 1080p (R9).
static func label(text: String, size: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.custom_minimum_size = Vector2(TEXT_WIDTH, 0)
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l
