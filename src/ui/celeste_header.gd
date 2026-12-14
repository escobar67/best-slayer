extends Control
## En-tête d'écran : titre, sous-titre cuivre pâle, filet fin dessous (sobre depuis le 2026-12-14). Affichage seulement ; les textes
## viennent de l'appelant (`assets/i18n/fr.po`).

const Orn := preload("res://src/ui/celeste_ornament.gd")

var title_text := ""
var subtitle_text := ""
var _subtitle: Label


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	custom_minimum_size = Vector2(0, 96)
	for text: String in [title_text, subtitle_text]:
		var label := Label.new()
		label.text = text
		label.mouse_filter = Control.MOUSE_FILTER_IGNORE
		label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		label.set_anchors_preset(Control.PRESET_TOP_WIDE)
		if text == title_text:
			label.theme_type_variation = &"HeaderLabel"
			label.add_theme_font_size_override("font_size", 34)
			label.add_theme_color_override("font_color", Orn.IVORY)
			label.offset_top = 14
		else:
			label.theme_type_variation = &"TechLabel"
			label.add_theme_font_size_override("font_size", 18)
			label.add_theme_color_override("font_color", Color(0.784, 0.569, 0.353).lightened(0.25))
			label.offset_top = 56
		if text == subtitle_text:
			_subtitle = label
		add_child(label)


func set_subtitle(text: String) -> void:
	subtitle_text = text
	if _subtitle != null:
		_subtitle.text = text


func _draw() -> void:
	# Refonte du 2026-12-14 : plus d'arche, d'étoile ni de constellations ; un filet fin qui s'éteint aux deux bouts
	# sous le sous-titre.
	var center := size.x * 0.5
	var y := size.y - 6.0
	draw_polyline_colors(PackedVector2Array([Vector2(center - 260.0, y), Vector2(center, y), Vector2(center + 260.0, y)]),
		PackedColorArray([Color(Orn.IVORY, 0.0), Color(Orn.IVORY, 0.35), Color(Orn.IVORY, 0.0)]), 1.0, true)
