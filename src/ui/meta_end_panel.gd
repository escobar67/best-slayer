extends VBoxContainer
## Bloc « Maîtrise » de l'écran de fin (GDD Méta-progression, UI Requirements et Game Feel) : PM gagnés,
## objectifs accomplis, barre de rang, bandeau « Débloqué : … ». N'apparaît qu'à la fin de partie, jamais en combat.
## Affichage seul : il lit le bilan fourni et ne modifie rien.
## Exemple : `panel.show_report(ProfileService.last_meta_report)`

const UiThemeScript := preload("res://src/ui/ui_theme.gd")
const View := preload("res://src/ui/meta_ui_model.gd")

var banner_label: Label
var headline_label: Label
var lines_label: Label
var rank_label: Label
var rank_bar: ProgressBar
var progress_label: Label


func _init() -> void:
	name = "MetaEndPanel"
	add_theme_constant_override("separation", 6)
	add_child(HSeparator.new())
	banner_label = _label(30, UiThemeScript.GOLD)
	headline_label = _label(26, UiThemeScript.GOLD)
	lines_label = _label(20, UiThemeScript.TEXT)
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 14)
	add_child(row)
	rank_label = _label(20, UiThemeScript.TEXT, row)
	rank_bar = ProgressBar.new()
	rank_bar.custom_minimum_size = Vector2(260, 18)
	rank_bar.max_value = 1.0
	rank_bar.step = 0.001
	rank_bar.show_percentage = false
	rank_bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	rank_bar.add_theme_stylebox_override("fill", UiThemeScript.bar_fill(UiThemeScript.GOLD))
	row.add_child(rank_bar)
	progress_label = _label(18, UiThemeScript.TEXT_DIM, row)
	visible = false


func _label(size: int, color: Color, parent: Control = self) -> Label:
	var l := Label.new()
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 5)
	if parent == self:
		# Une ligne longue (bandeau « Débloqué : … ») passe à la ligne au lieu d'élargir l'écran de fin hors de l'écran
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	parent.add_child(l)
	return l


## Affiche le bilan de `MetaModel.apply_match` ; reste caché si le bilan est vide.
func show_report(report: Dictionary) -> void:
	var v := View.end_view(report)
	visible = bool(v["visible"])
	if not visible:
		return
	banner_label.text = str(v["banner"])
	banner_label.visible = banner_label.text != ""
	headline_label.text = str(v["headline"])
	lines_label.text = "\n".join(v["lines"])
	rank_label.text = str(v["rank_text"])
	rank_bar.value = float(v["ratio"])
	progress_label.text = str(v["progress_text"])
