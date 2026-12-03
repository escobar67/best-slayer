extends Control
## Vignette illustrée de la carte choisie, écran de préparation de la partie (audit visuel du 2026-12-03, axe 8 : le
## panneau des réglages était à moitié vide et sans image). Illustration de la carte recadrée et étalonnée
## (`assets/ui/maps/`, `tools/art/gen_map_art.py`), cadre fin ivoire aux coins arrondis, petite étoile cyan, nom de la
## carte en Cinzel et moment de la journée en bas à gauche, description en Inter dessous.
## Affichage seul : la carte se choisit avec les boutons au-dessus (`main_menu.gd > _set_map`).
##
##   var v := MapVignette.new(); v.show_map("cour", "Cour des Astres Morts", "Nuit", "Cour gothique…")

const Orn := preload("res://src/ui/celeste_ornament.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const CONFIG_PATH := "res://assets/ui/maps/map_art.json"

const FRAME_SHADER := """
shader_type canvas_item;
uniform vec2 rect_size = vec2(400.0, 200.0);
uniform float radius = 14.0;
varying vec2 lp;
void vertex() {
	lp = VERTEX;
}
void fragment() {
	vec2 p = lp - rect_size * 0.5;
	vec2 q = abs(p) - (rect_size * 0.5 - vec2(radius));
	float d = length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - radius;
	COLOR = texture(TEXTURE, UV);
	COLOR.a *= 1.0 - smoothstep(-1.0, 0.5, d);
}
"""

## Identifiant de la carte affichée.
var map_id := ""
var title_text := ""
var time_text := ""
var info_text := ""
var _image: TextureRect
var _material: ShaderMaterial
var _fade := 1.0


## Réglages des vignettes (`map_art.json`), lus une fois ; dictionnaire vide si le fichier manque.
static func config() -> Dictionary:
	if not FileAccess.file_exists(CONFIG_PATH):
		return {}
	var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(CONFIG_PATH))
	return parsed if parsed is Dictionary else {}


## Chemin de l'image de la carte `id` dans `cfg` ; l'image de repli pour une carte sans vignette (« » sans repli).
static func art_path(id: String, cfg: Dictionary) -> String:
	var maps: Dictionary = cfg.get("maps", {})
	return str(maps.get(id, cfg.get("fallback", "")))


func _init() -> void:
	clip_contents = true
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	var cfg := config()
	custom_minimum_size = Vector2(0, float(cfg.get("height", 168)))
	var shader := Shader.new()
	shader.code = FRAME_SHADER
	_material = ShaderMaterial.new()
	_material.shader = shader
	_image = TextureRect.new()
	_image.name = "Art"
	_image.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_image.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_image.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	_image.material = _material
	_image.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(_image)
	var front := Control.new()
	front.name = "Front"
	front.mouse_filter = Control.MOUSE_FILTER_IGNORE
	front.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	front.draw.connect(_draw_front.bind(front))
	add_child(front)
	resized.connect(func() -> void: _material.set_shader_parameter("rect_size", size))


## Affiche la carte `id` : image (ou repli), nom, moment de la journée et description. Fondu court (0,18 s) quand la
## carte change.
func show_map(id: String, title: String, time: String, info: String) -> void:
	var path := art_path(id, config())
	var changed := id != map_id
	map_id = id
	title_text = title
	time_text = time
	info_text = info
	_image.texture = load(path) as Texture2D if path != "" and ResourceLoader.exists(path) else null
	if changed and is_inside_tree():
		_fade = 0.0
		create_tween().tween_property(self, "_fade", 1.0, 0.18).set_ease(Tween.EASE_OUT)
	_image.modulate = Color(1, 1, 1, 1)
	(get_node("Front") as Control).queue_redraw()


func _process(_delta: float) -> void:
	_image.modulate.a = _fade


func _draw_front(ci: Control) -> void:
	var r := Rect2(Vector2.ZERO, size).grow(-0.5)
	# cadre fin, plus lumineux en haut
	var box := StyleBoxFlat.new()
	box.draw_center = false
	box.set_corner_radius_all(14)
	box.set_border_width_all(1)
	box.border_color = Color(Orn.IVORY, 0.42)
	box.anti_aliasing = true
	ci.draw_style_box(box, r)
	Orn.star(ci, Vector2(r.position.x + 20.0, r.position.y + 1.0), 7.0, Orn.CYAN)
	# textes en bas à gauche, sur le fondu sombre de l'image
	var pad := 18.0
	var title_font: Font = UiFonts.celeste_title()
	var body: Font = UiFonts.body()
	var tech: Font = UiFonts.celeste_tech()
	var info_h := 0.0
	if info_text != "":
		info_h = body.get_multiline_string_size(info_text, HORIZONTAL_ALIGNMENT_LEFT, r.size.x - pad * 2.0, 13).y
	var y := r.end.y - pad + 4.0 - info_h
	if time_text != "":
		var tw := tech.get_string_size(time_text.to_upper(), HORIZONTAL_ALIGNMENT_LEFT, -1, 11).x
		var pill := Rect2(Vector2(r.position.x + pad, y - 56.0), Vector2(tw + 18.0, 18.0))
		var pb := StyleBoxFlat.new()
		pb.bg_color = Color(0.02, 0.03, 0.045, 0.7)
		pb.border_color = Color(Orn.CYAN, 0.55)
		pb.set_border_width_all(1)
		pb.set_corner_radius_all(9)
		pb.anti_aliasing = true
		ci.draw_style_box(pb, pill)
		ci.draw_string(tech, pill.position + Vector2(9.0, 13.5), time_text.to_upper(), HORIZONTAL_ALIGNMENT_LEFT, -1, 11,
				Color(Orn.CYAN, 0.95))
	ci.draw_string_outline(title_font, Vector2(r.position.x + pad, y - 10.0), title_text, HORIZONTAL_ALIGNMENT_LEFT,
			r.size.x - pad * 2.0, 26, 6, Color(0, 0, 0, 0.55))
	ci.draw_string(title_font, Vector2(r.position.x + pad, y - 10.0), title_text, HORIZONTAL_ALIGNMENT_LEFT,
			r.size.x - pad * 2.0, 26, Color(Orn.IVORY, 0.98))
	if info_text != "":
		ci.draw_multiline_string(body, Vector2(r.position.x + pad, y + 8.0), info_text, HORIZONTAL_ALIGNMENT_LEFT,
				r.size.x - pad * 2.0, 13, 2, Color(0.84, 0.86, 0.9, 0.92))
