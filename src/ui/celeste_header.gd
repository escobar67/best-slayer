extends Control
## En-tête d'écran Céleste (planche ui_selection_celeste_v1) : titre espacé, sous-titre cyan, arche fine sous le
## texte, étoile à quatre branches au sommet et constellations de chaque côté. Affichage seulement ; les textes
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
			label.add_theme_color_override("font_color", Orn.CYAN)
			label.offset_top = 56
		if text == subtitle_text:
			_subtitle = label
		add_child(label)


func set_subtitle(text: String) -> void:
	subtitle_text = text
	if _subtitle != null:
		_subtitle.text = text


func _draw() -> void:
	var w := size.x
	var center := w * 0.5
	Orn.arch(self, Rect2(center - 240.0, 4.0, 480.0, size.y - 8.0), Color(Orn.IVORY, 0.7), Orn.CYAN, 1.0)
	Orn.star(self, Vector2(center, 6.0), 9.0, Color(Orn.IVORY, 0.95))
	for side in [-1.0, 1.0]:
		var x0: float = center + side * 300.0
		var pts := PackedVector2Array([Vector2(x0, 44.0), Vector2(x0 + side * 60.0, 30.0),
				Vector2(x0 + side * 120.0, 46.0), Vector2(x0 + side * 190.0, 22.0), Vector2(x0 + side * 260.0, 34.0)])
		Orn.constellation(self, pts, Color(Orn.CYAN, 0.6))
