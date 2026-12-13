extends VBoxContainer
## Bloc « Récapitulatif » de l'écran de fin (idée retenue le 2026-12-02), refait le 2026-12-10 (maquette validée) :
## d'abord les objets décisifs en cartes (emblème de l'objet cerclé de sa rareté, rareté écrite en toutes lettres, nom,
## raison courte, part des dégâts en grand), puis d'où viennent les dégâts (barres, les plus petites sources regroupées).
## Affichage seul : il lit le résultat de `EndRecapModel.build` et ne modifie rien.
## Exemple : `panel.show_recap(Recap.build(by_tag, cfg, hero, picked), Color.CYAN, rarities)` puis `panel.animate(t, anim)`.

const UiThemeScript := preload("res://src/ui/ui_theme.gd")
const Recap := preload("res://src/ui/end_recap_model.gd")
const Model := preload("res://src/ui/end_screen_model.gd")
const Parts := preload("res://src/ui/end_screen_parts.gd")
const CardArt := preload("res://src/ui/levelup_card_art.gd")

## Largeurs (px, base 1920×1080) — `hud.json > end_recap` : barre, nom de la source, pourcentage, raison d'un objet.
var bar_width := 280
var name_width := 230
var percent_width := 64
var reason_width := 380
## Sources gardées telles quelles avant le regroupement « N autres sources » (`hud.json > end_screen_anim > source_keep`).
var source_keep := 3
var sources_box: VBoxContainer
## Dégâts par source visibles (titre, barres). Faux dans la mise en page « hero », où « Détails » les ouvre.
var show_sources := true:
	set(v):
		show_sources = v
		for n: Variant in [_sources_gap, _sources_title, sources_box]:
			if n != null:
				(n as CanvasItem).visible = v
var items_box: VBoxContainer

var _bars: Array = []   # [[ProgressBar, part]]
var _sources_gap: Control
var _sources_title: Control


func _init() -> void:
	name = "EndRecapPanel"
	add_theme_constant_override("separation", 12)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	Parts.section(self, tr("recap.items_title"))
	items_box = VBoxContainer.new()
	items_box.add_theme_constant_override("separation", 12)
	items_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(items_box)
	_sources_gap = Control.new()
	_sources_gap.custom_minimum_size = Vector2(0, 14)
	add_child(_sources_gap)
	_sources_title = Parts.section(self, tr("recap.sources_title"))
	sources_box = VBoxContainer.new()
	sources_box.add_theme_constant_override("separation", 4)
	sources_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(sources_box)
	visible = false


## Affiche `recap` = {visible, sources, items} ; `accent` colore les pièces du kit, `rarities` = {id: {label, color}}
## (`loot_items.json > rarities`) colore et nomme les raretés. Reste caché si le récapitulatif est vide.
func show_recap(recap: Dictionary, accent: Color, rarities: Dictionary) -> void:
	for box: Node in [sources_box, items_box]:
		for c in box.get_children():
			box.remove_child(c)
			c.queue_free()
	_bars.clear()
	visible = bool(recap.get("visible", false))
	if not visible:
		return
	for row: Dictionary in Model.compact_sources(recap.get("sources", []), source_keep):
		var color := accent
		if str(row.get("kind", "")) == "item":
			color = _rarity_color(rarities, str(row.get("rarity", "")))
		elif str(row.get("kind", "")) == "other":
			color = UiThemeScript.TEXT_DIM
		_source_row(str(row["label"]), float(row["share"]), color, str(row.get("kind", "")) == "other")
	var items: Array = recap.get("items", [])
	if items.is_empty():
		var none := Parts.label(items_box, 20, UiThemeScript.TEXT_DIM)
		none.text = tr("recap.no_items")
	for it: Dictionary in items:
		_item_card(it, rarities)
	animate(INF, {})


func _source_row(label: String, share: float, color: Color, dim: bool) -> void:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 14)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	sources_box.add_child(row)
	var name_label := Parts.label(row, 19, UiThemeScript.TEXT_DIM if dim else UiThemeScript.TEXT)
	name_label.text = label
	name_label.custom_minimum_size = Vector2(name_width, 0)
	name_label.clip_text = true
	name_label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	var bar := ProgressBar.new()
	bar.custom_minimum_size = Vector2(bar_width, 10)
	bar.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	bar.max_value = 1.0
	bar.step = 0.001
	bar.value = clampf(share, 0.0, 1.0)
	bar.show_percentage = false
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bar.add_theme_stylebox_override("fill", UiThemeScript.bar_fill(color))
	bar.add_theme_stylebox_override("background", UiThemeScript.bar_background())
	row.add_child(bar)
	_bars.append([bar, clampf(share, 0.0, 1.0)])
	var pct := Parts.label(row, 19, Color.WHITE)
	pct.text = Recap.percent_text(share)
	pct.custom_minimum_size = Vector2(percent_width, 0)
	pct.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT


## Carte d'un objet décisif. Enfants : [0] emblème, [1] textes (rareté, nom, raison), [2] part des dégâts.
func _item_card(it: Dictionary, rarities: Dictionary) -> void:
	var rarity := str(it.get("rarity", ""))
	var color := _rarity_color(rarities, rarity)
	var card := PanelContainer.new()
	card.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var sb := Parts.tile_box(color, 14)
	sb.border_width_left = 4
	sb.content_margin_top = 10
	sb.content_margin_bottom = 10
	sb.shadow_color = Color(color, 0.18)
	sb.shadow_size = 6
	card.add_theme_stylebox_override("panel", sb)
	items_box.add_child(card)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 16)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	card.add_child(row)
	row.add_child(_emblem(it, color))
	var texts := VBoxContainer.new()
	texts.add_theme_constant_override("separation", 0)
	texts.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	texts.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	texts.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(texts)
	# Rareté lisible sans la couleur (règle de l'équipe Interface) : son libellé au-dessus du nom
	var tier := Parts.label(texts, 15, Color8(174, 184, 194), Parts.spaced_font(4, UiThemeScript.body_font()))
	tier.text = str((rarities.get(rarity, {}) as Dictionary).get("label", rarity)).to_upper()
	var name_label := Parts.label(texts, 25, color, UiThemeScript.title_font())
	name_label.text = str(it.get("name", ""))
	name_label.clip_text = true
	name_label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	name_label.custom_minimum_size = Vector2(reason_width - 60, 0)
	var reason := Parts.label(texts, 18, Color8(174, 184, 194))
	reason.text = str(it.get("short", it.get("reason", "")))
	reason.clip_text = true
	reason.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	reason.custom_minimum_size = Vector2(reason_width - 60, 0)
	reason.tooltip_text = str(it.get("reason", ""))
	var share := float(it.get("share", -1.0))
	var right := VBoxContainer.new()
	right.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	right.add_theme_constant_override("separation", -4)
	right.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(right)
	if share >= 0.0:
		var pct := Parts.label(right, 34, Color.WHITE, UiThemeScript.number_font())
		pct.text = Recap.percent_text(share)
		pct.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		var cap := Parts.label(right, 14, UiThemeScript.TEXT_DIM)
		cap.text = tr("end.item_share")
		cap.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT


## Emblème de l'objet (même art que la carte d'amélioration), cerclé de sa rareté.
func _emblem(it: Dictionary, color: Color) -> Control:
	var frame := PanelContainer.new()
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	frame.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	var sb := StyleBoxFlat.new()
	sb.bg_color = Color(0.04, 0.06, 0.08)
	sb.border_color = color
	sb.set_border_width_all(2)
	sb.set_corner_radius_all(6)
	sb.shadow_color = Color(color, 0.4)
	sb.shadow_size = 8
	frame.add_theme_stylebox_override("panel", sb)
	var tex := TextureRect.new()
	tex.custom_minimum_size = Vector2(72, 72)
	tex.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	tex.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	tex.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var art := CardArt.data()
	var path := CardArt.emblem_path(CardArt.art_key(it, art), art)
	if ResourceLoader.exists(path):
		tex.texture = load(path)
	frame.add_child(tex)
	return frame


## Pose l'entrée animée au temps `t` : cartes d'objets en cascade (glissent depuis la droite), puis barres qui poussent.
## `t` = INF : état final.
func animate(t: float, anim: Dictionary) -> void:
	var at := float(anim.get("items_at", 0.9))
	var gap := float(anim.get("items_gap", 0.14))
	var dur := float(anim.get("items_s", 0.4))
	var slide := float(anim.get("slide_px", 60.0))
	var i := 0
	for card: Node in items_box.get_children():
		var k := Model.step(t, at + gap * i, dur)
		(card as CanvasItem).modulate.a = k
		(card as Control).position.x = slide * (1.0 - k) if k < 1.0 else 0.0
		i += 1
	var bars_at := float(anim.get("bars_at", 1.3))
	var bars_s := float(anim.get("bars_s", 0.8))
	for pair: Array in _bars:
		(pair[0] as ProgressBar).value = float(pair[1]) * Model.step(t, bars_at, bars_s)


static func _rarity_color(rarities: Dictionary, rarity: String) -> Color:
	return Color(str((rarities.get(rarity, {}) as Dictionary).get("color", "#dce4ea")))
