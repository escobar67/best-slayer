extends VBoxContainer
## Bloc « Récapitulatif » de l'écran de fin (idée retenue le 2026-12-02) : d'où viennent les dégâts du joueur (une barre
## par pièce du kit ou effet d'objet, part en %) et ses objets décisifs (nom dans la couleur de rareté ET libellé de
## rareté, puis la raison mesurée). Affichage seul : il lit le résultat de `EndRecapModel.build` et ne modifie rien.
## Exemple : `panel.show_recap(Recap.build(by_tag, cfg, hero, picked), Color.CYAN, rarities)`

const UiThemeScript := preload("res://src/ui/ui_theme.gd")
const Recap := preload("res://src/ui/end_recap_model.gd")

## Largeurs (px, base 1920×1080) — `hud.json > end_recap` : barre, nom de la source, pourcentage, raison d'un objet.
var bar_width := 220
var name_width := 300
var percent_width := 70
var reason_width := 620
var sources_box: VBoxContainer
var items_box: VBoxContainer


func _init() -> void:
	name = "EndRecapPanel"
	add_theme_constant_override("separation", 8)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_header(tr("recap.sources_title"))
	sources_box = VBoxContainer.new()
	sources_box.add_theme_constant_override("separation", 6)
	add_child(sources_box)
	var gap := Control.new()
	gap.custom_minimum_size = Vector2(0, 8)
	add_child(gap)
	_header(tr("recap.items_title"))
	items_box = VBoxContainer.new()
	items_box.add_theme_constant_override("separation", 10)
	add_child(items_box)
	visible = false


func _header(text: String) -> void:
	var l := _label(self, 26, UiThemeScript.TEXT)
	l.theme_type_variation = &"HeaderLabel"
	l.add_theme_font_size_override("font_size", 28)
	l.text = text


func _label(parent: Control, size: int, color: Color) -> Label:
	var l := Label.new()
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 4)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(l)
	return l


## Affiche `recap` = {visible, sources, items} ; `accent` colore les pièces du kit, `rarities` = {id: {label, color}}
## (`loot_items.json > rarities`) colore et nomme les raretés. Reste caché si le récapitulatif est vide.
func show_recap(recap: Dictionary, accent: Color, rarities: Dictionary) -> void:
	for box: Node in [sources_box, items_box]:
		for c in box.get_children():
			box.remove_child(c)
			c.queue_free()
	visible = bool(recap.get("visible", false))
	if not visible:
		return
	for row: Dictionary in recap.get("sources", []):
		var color := accent
		if str(row.get("kind", "")) == "item":
			color = _rarity_color(rarities, str(row.get("rarity", "")))
		elif str(row.get("kind", "")) == "other":
			color = UiThemeScript.TEXT_DIM
		_source_row(str(row["label"]), float(row["share"]), color)
	var items: Array = recap.get("items", [])
	if items.is_empty():
		var none := _label(items_box, 20, UiThemeScript.TEXT_DIM)
		none.text = tr("recap.no_items")
	for it: Dictionary in items:
		_item_row(it, rarities)


func _source_row(label: String, share: float, color: Color) -> void:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	sources_box.add_child(row)
	var name_label := _label(row, 21, UiThemeScript.TEXT)
	name_label.text = label
	name_label.custom_minimum_size = Vector2(name_width, 0)
	name_label.clip_text = true
	name_label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	var bar := ProgressBar.new()
	bar.custom_minimum_size = Vector2(bar_width, 14)
	bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	bar.max_value = 1.0
	bar.step = 0.001
	bar.value = clampf(share, 0.0, 1.0)
	bar.show_percentage = false
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bar.add_theme_stylebox_override("fill", UiThemeScript.bar_fill(color))
	bar.add_theme_stylebox_override("background", UiThemeScript.bar_background())
	row.add_child(bar)
	var pct := _label(row, 21, UiThemeScript.TEXT)
	pct.text = Recap.percent_text(share)
	pct.custom_minimum_size = Vector2(percent_width, 0)
	pct.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT


func _item_row(it: Dictionary, rarities: Dictionary) -> void:
	var rarity := str(it.get("rarity", ""))
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 0)
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	items_box.add_child(box)
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 10)
	head.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_child(head)
	var name_label := _label(head, 23, _rarity_color(rarities, rarity))
	name_label.text = str(it.get("name", ""))
	# Rareté lisible sans la couleur (règle de l'équipe Interface) : son libellé à côté du nom
	var tier := _label(head, 19, UiThemeScript.TEXT_DIM)
	tier.text = str((rarities.get(rarity, {}) as Dictionary).get("label", rarity)).to_upper()
	tier.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	var reason := _label(box, 20, UiThemeScript.TEXT_DIM)
	reason.text = str(it.get("reason", ""))
	reason.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	reason.custom_minimum_size = Vector2(reason_width, 0)


static func _rarity_color(rarities: Dictionary, rarity: String) -> Color:
	return Color(str((rarities.get(rarity, {}) as Dictionary).get("color", "#dce4ea")))
