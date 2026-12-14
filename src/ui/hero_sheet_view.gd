extends PanelContainer
## Fiche condensée d'un héros pour les écrans de sélection (solo et coop), demande du 2026-11-25 : « simplement
## l'essentiel ». Nom, rôle et prise en main sur une ligne, une ligne de style, trois barres de stats, puis quatre
## médaillons de capacités ; la description de la capacité visée (survol, clic ou focus manette) s'affiche dessous.
## Affichage seulement : les données viennent de `HeroSheet.sheet(id)` et des textes de `fr.po`.
##
## Exemple : `var fiche := HeroSheetView.new(); parent.add_child(fiche); fiche.show_hero("severe")`

const Orn := preload("res://src/ui/celeste_ornament.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const HeroSheet := preload("res://src/ui/hero_sheet_model.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")

var name_label: Label
var role_label: Label
var style_label: Label
var pips_label: Label
var caption_name: Label
var caption_desc: Label
var medallions := {}   # pièce → Medallion
var stat_fills := {}   # clé → Panel
var stat_values := {}  # clé → Label

var _style: StyleBox
var _sheet := {}
var _color := Color.WHITE
var _active := "attack"


## Médaillon rond d'une pièce du kit : glyphe ivoire dans un anneau fin, liseré de la couleur du héros quand il est visé.
class Medallion extends Control:
	signal aimed(piece: String)
	var piece := ""
	var accent := Color.WHITE
	var active := false

	func _init(p := "") -> void:
		piece = p
		custom_minimum_size = Vector2(60, 60)
		focus_mode = Control.FOCUS_ALL
		mouse_filter = Control.MOUSE_FILTER_STOP
		size_flags_horizontal = Control.SIZE_SHRINK_CENTER

	func _ready() -> void:
		mouse_entered.connect(func() -> void: aimed.emit(piece))
		focus_entered.connect(func() -> void: aimed.emit(piece))
		focus_exited.connect(queue_redraw)

	func _gui_input(event: InputEvent) -> void:
		if event is InputEventMouseButton and event.pressed:
			aimed.emit(piece)

	func _draw() -> void:
		var c := size * 0.5
		var r := minf(size.x, size.y) * 0.5 - 3.0
		var line := Color(accent, 0.95) if active else Color(Orn.IVORY, 0.55)
		if active:
			draw_arc(c, r + 2.0, 0.0, TAU, 56, Color(accent, 0.25), 5.0, true)
		Orn.ring(self, c, r, line, 1.8 if active else 1.3, Color(0.03, 0.045, 0.06, 0.9))
		if has_focus():
			draw_arc(c, r + 5.0, 0.0, TAU, 56, Color(Orn.IVORY, 0.9), 1.6, true)
		var col := Color(0.96, 0.97, 1.0) if active else Color(Orn.IVORY, 0.8)
		var s := r * 0.5
		match piece:
			"attack":   # deux lames croisées
				draw_line(c + Vector2(-0.9, -0.9) * s, c + Vector2(0.9, 0.9) * s, col, 2.6, true)
				draw_line(c + Vector2(0.9, -0.9) * s, c + Vector2(-0.9, 0.9) * s, col, 2.6, true)
			"skill":    # chevron en V
				draw_colored_polygon(PackedVector2Array([c + Vector2(-1.0, -0.6) * s, c + Vector2(-0.55, -0.9) * s,
						c + Vector2(0.0, -0.05) * s, c + Vector2(0.55, -0.9) * s, c + Vector2(1.0, -0.6) * s,
						c + Vector2(0.0, 0.9) * s]), col)
			"passive":  # étoile à quatre branches
				Orn.star(self, c, r * 0.55, col)
			_:          # ultime : étoile à cinq branches
				var pts := PackedVector2Array()
				for i in 10:
					var a := -PI * 0.5 + i * PI / 5.0
					pts.append(c + Vector2.from_angle(a) * (s * 1.15 if i % 2 == 0 else s * 0.5))
				draw_colored_polygon(pts, col)


func _init() -> void:
	name = "HeroSheet"
	clip_contents = true
	custom_minimum_size = Vector2(0, 0)
	_style = UiTheme.celeste_panel(true, 22.0, 26)
	add_theme_stylebox_override("panel", _style)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_theme_constant_override("separation", 10)
	add_child(box)
	name_label = Label.new()
	name_label.theme_type_variation = &"HeaderLabel"
	name_label.add_theme_font_size_override("font_size", UiTheme.heading_size(36))
	name_label.add_theme_color_override("font_color", UiTheme.IVORY)
	name_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(name_label)
	var head := HBoxContainer.new()
	box.add_child(head)
	role_label = Label.new()
	role_label.theme_type_variation = &"TechLabel"
	role_label.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	role_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(role_label)
	pips_label = Label.new()
	pips_label.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	pips_label.mouse_filter = Control.MOUSE_FILTER_STOP   # l'infobulle donne le niveau en toutes lettres
	head.add_child(pips_label)
	style_label = Label.new()
	style_label.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	style_label.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	style_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	box.add_child(style_label)
	box.add_child(_rule())
	for key: String in HeroSheet.STATS:
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 10)
		box.add_child(row)
		var caption := Label.new()
		caption.theme_type_variation = &"TechLabel"
		caption.text = tr("hero.stat.%s" % key)
		caption.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
		caption.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
		caption.custom_minimum_size.x = 104
		row.add_child(caption)
		var track := Panel.new()
		track.custom_minimum_size = Vector2(0, 6)
		track.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		track.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		track.add_theme_stylebox_override("panel", UiTheme.bar_background())
		row.add_child(track)
		var fill := Panel.new()
		fill.mouse_filter = Control.MOUSE_FILTER_IGNORE
		fill.anchor_bottom = 1.0
		track.add_child(fill)
		var value := Label.new()
		value.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
		value.add_theme_color_override("font_color", UiTheme.IVORY)
		value.custom_minimum_size.x = 54
		value.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		row.add_child(value)
		stat_fills[key] = fill
		stat_values[key] = value
	box.add_child(_rule())
	var cells := HBoxContainer.new()
	cells.add_theme_constant_override("separation", 6)
	box.add_child(cells)
	for piece: String in HeroSheet.KIT:
		var cell := VBoxContainer.new()
		cell.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		cell.add_theme_constant_override("separation", 4)
		cells.add_child(cell)
		var medal := Medallion.new(piece)
		medal.name = "Medal_%s" % piece
		medal.aimed.connect(_aim)
		cell.add_child(medal)
		var tag := Label.new()
		tag.theme_type_variation = &"TechLabel"
		tag.text = tr("hero.kit.%s" % piece)
		tag.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
		tag.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
		tag.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		cell.add_child(tag)
		medallions[piece] = medal
	caption_name = Label.new()
	caption_name.theme_type_variation = &"TechLabel"
	caption_name.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	caption_name.add_theme_color_override("font_color", UiTheme.IVORY)
	box.add_child(caption_name)
	caption_desc = Label.new()
	caption_desc.add_theme_font_size_override("font_size", UiTheme.TEXT_MIN)
	caption_desc.add_theme_color_override("font_color", UiTheme.TEXT_DIM)
	caption_desc.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	caption_desc.max_lines_visible = 3
	caption_desc.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	box.add_child(caption_desc)


## Filet fin à étoile centrale (séparateur Céleste).
func _rule() -> Control:
	var rule := Control.new()
	rule.custom_minimum_size = Vector2(0, 14)
	rule.mouse_filter = Control.MOUSE_FILTER_IGNORE
	rule.draw.connect(func() -> void:
		var y := rule.size.y * 0.5
		Orn.divider(rule, Vector2(0, y), Vector2(rule.size.x, y), Color(Orn.IVORY, 0.4)))
	rule.resized.connect(rule.queue_redraw)
	return rule


## Affiche la fiche du héros `id` (id inconnu : le Fantassin, comme ailleurs).
func show_hero(id: String) -> void:
	_sheet = HeroSheet.sheet(id)
	_color = Roster.COLORS.get(_sheet["id"], Color.WHITE)
	_style.set("border", Color(_color, 0.8))
	name_label.text = str(_sheet["name"])
	role_label.text = str(_sheet["role"]).to_upper()
	role_label.add_theme_color_override("font_color", _color)
	style_label.text = tr(str(_sheet["style_key"]))
	var level := int(_sheet["difficulty"])
	pips_label.text = "◆".repeat(level) + "◇".repeat(3 - level)
	pips_label.add_theme_color_override("font_color", _color)
	pips_label.tooltip_text = tr(str(_sheet["difficulty_key"]))
	for row: Dictionary in _sheet["stats"]:
		var fill := stat_fills[row["key"]] as Panel
		fill.anchor_right = maxf(float(row["ratio"]), 0.04)
		fill.offset_right = 0
		fill.add_theme_stylebox_override("panel", UiTheme.bar_fill(_color))
		var value := float(row["value"])
		(stat_values[row["key"]] as Label).text = tr("hero.stat.move_speed.value") % value \
				if row["key"] == "move_speed" else str(int(value))
	for piece: String in medallions:
		(medallions[piece] as Medallion).accent = _color
	_aim(_active)


## Vise une capacité : médaillon allumé, nom et description dessous.
func _aim(piece: String) -> void:
	if piece != _active and not _active.is_empty():
		Audio.play("skill_hover")
	_active = piece
	for p: String in medallions:
		var medal := medallions[p] as Medallion
		medal.active = p == piece
		medal.queue_redraw()
	for row: Dictionary in _sheet.get("kit", []):
		if row["piece"] == piece:
			caption_name.text = str(row["name"])
			caption_desc.text = tr(str(row["desc_key"]))
