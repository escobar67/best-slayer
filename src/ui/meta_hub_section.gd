extends VBoxContainer
## Bloc « Maîtrise » du Tableau des records (GDD Méta-progression Core Rule 5, UI Requirements) : rang et barre,
## les objectifs actifs, les déblocages récents, le titre équipé et un bouton pour en changer.
## Affichage seul : le changement de titre est demandé par le signal `title_change_requested`.
## Exemple : `var s := MetaHubSection.new(); box.add_child(s); s.refresh(ProfileService.profile, GameData.get_domain("meta"))`

signal title_change_requested

const UiThemeScript := preload("res://src/ui/ui_theme.gd")
const View := preload("res://src/ui/meta_ui_model.gd")

var rank_label: Label
var rank_bar: ProgressBar
var objectives_label: Label
var recent_label: Label
var title_label: Label
var title_button: Button


func _init() -> void:
	name = "MetaHubSection"
	add_theme_constant_override("separation", 6)
	# Deux colonnes pour rester compact dans le Tableau des records : rang et titre à gauche, objectifs à droite.
	var columns := HBoxContainer.new()
	columns.add_theme_constant_override("separation", 28)
	add_child(columns)
	var left := _column(columns)
	var right := _column(columns)
	rank_label = _label(20, UiThemeScript.GOLD, left)
	rank_bar = ProgressBar.new()
	rank_bar.custom_minimum_size = Vector2(0, 14)
	rank_bar.max_value = 1.0
	rank_bar.step = 0.001
	rank_bar.show_percentage = false
	rank_bar.add_theme_stylebox_override("fill", UiThemeScript.bar_fill(UiThemeScript.GOLD))
	left.add_child(rank_bar)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 14)
	left.add_child(row)
	title_label = _label(17, UiThemeScript.TEXT, row)
	title_label.autowrap_mode = TextServer.AUTOWRAP_OFF
	title_button = Button.new()
	title_button.text = tr("meta.hub_title_button")
	title_button.add_theme_font_size_override("font_size", 15)
	title_button.pressed.connect(func() -> void: title_change_requested.emit())
	row.add_child(title_button)
	var head := _label(16, UiThemeScript.TEXT_DIM, right)
	head.text = tr("meta.hub_objectives")
	objectives_label = _label(17, UiThemeScript.TEXT, right)
	recent_label = _label(15, UiThemeScript.TEXT_DIM, left)
	add_child(HSeparator.new())


func _column(parent: Control) -> VBoxContainer:
	var c := VBoxContainer.new()
	c.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	c.add_theme_constant_override("separation", 6)
	parent.add_child(c)
	return c


func _label(size: int, color: Color, parent: Control = self) -> Label:
	var l := Label.new()
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	parent.add_child(l)
	return l


## Met à jour le bloc avec le profil et le domaine `meta` des données.
func refresh(profile: Dictionary, cfg: Dictionary) -> void:
	var v := View.hub_view(profile, cfg)
	rank_label.text = str(v["rank_text"])
	rank_bar.value = float(v["ratio"])
	objectives_label.text = "\n".join(v["objectives"])
	recent_label.text = str(v["recent"])
	title_label.text = str(v["title"])
	title_button.disabled = (profile.get("titles", []) as Array).is_empty()


## Ligne de résumé pour le Tableau des records : rang et PM en or, et un bouton nommé « Open » qui ouvre le
## panneau Maîtrise (le hub branche son signal `pressed`).
static func summary_row(profile: Dictionary, cfg: Dictionary) -> HBoxContainer:
	var row := HBoxContainer.new()
	row.name = "MetaSummaryRow"
	row.add_theme_constant_override("separation", 16)
	var l := Label.new()
	l.name = "Rank"
	l.text = str(View.hub_view(profile, cfg)["rank_text"])
	l.add_theme_font_size_override("font_size", 20)
	l.add_theme_color_override("font_color", UiThemeScript.GOLD)
	l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(l)
	var b := Button.new()
	b.name = "Open"
	b.text = TranslationServer.translate("meta.hub_open")
	b.add_theme_font_size_override("font_size", 16)
	row.add_child(b)
	return row
