extends Label
## Nom du héros en très grand, en filigrane derrière lui (écrans de sélection solo et coop). Taille calculée pour
## tenir dans la largeur disponible ; la teinte suit la couleur du héros, à peine visible. Affichage seulement.

const UiFonts := preload("res://src/core/ui_fonts.gd")
const BASE_SIZE := 220

var _glow: TextureRect


func _init() -> void:
	name = "Watermark"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	clip_text = false
	add_theme_constant_override("outline_size", 0)
	add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0))
	add_theme_font_override("font", UiFonts.celeste_title())
	# déborde de la zone du héros de chaque côté, pour que le mot soit lisible en entier
	anchor_left = -0.45
	anchor_right = 1.45
	anchor_top = 0.06
	anchor_bottom = 0.46
	# halo de contre-jour à la couleur du héros, derrière lui
	var gradient := Gradient.new()
	gradient.offsets = PackedFloat32Array([0.0, 0.5, 1.0])
	gradient.colors = PackedColorArray([Color(1, 1, 1, 0.34), Color(1, 1, 1, 0.1), Color(1, 1, 1, 0.0)])
	var tex := GradientTexture2D.new()
	tex.gradient = gradient
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.5)
	tex.fill_to = Vector2(1.0, 0.5)
	tex.width = 256
	tex.height = 256
	_glow = TextureRect.new()
	_glow.name = "Backlight"
	_glow.texture = tex
	_glow.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_glow.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_glow.stretch_mode = TextureRect.STRETCH_SCALE
	_glow.show_behind_parent = true
	add_child(_glow)


## Affiche `title` (mis en capitales) à la teinte `color`. Le mot rétrécit s'il dépasse la largeur disponible.
func show_hero(title: String, color: Color) -> void:
	text = title.to_upper()
	var font: Font = UiFonts.celeste_title()
	var avail := maxf(get_parent_area_size().x * 1.0, 400.0)
	var width := font.get_string_size(text, HORIZONTAL_ALIGNMENT_CENTER, -1, BASE_SIZE).x
	add_theme_font_size_override("font_size", int(BASE_SIZE * minf(1.0, avail / maxf(width, 1.0))))
	add_theme_color_override("font_color", Color(color.lerp(Color.WHITE, 0.55), 0.11))
	_glow.modulate = Color(color.lerp(Color.WHITE, 0.2), 0.9)
	_place_glow()


## Le halo couvre la zone du héros, centré sur lui, quelle que soit la taille du filigrane.
func _place_glow() -> void:
	var span := size.x / 1.9   # largeur de la zone du héros
	_glow.set_anchors_preset(Control.PRESET_TOP_LEFT)
	_glow.position = Vector2(size.x * 0.5 - span * 0.85, -size.y * 0.05)
	_glow.size = Vector2(span * 1.7, span * 1.7)


func _ready() -> void:
	resized.connect(_place_glow)
