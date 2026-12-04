extends Button
## Carte de héros Céleste (liste de gauche de la sélection, solo et coop). Dessinée à la main : fond de verre sombre,
## nom en capitales espacées, rôle en petit, buste qui se fond dans la carte.
## Un seul état « choisi » à l'écran (audit visuel du 2026-12-03, axe 8 : deux cartes avaient l'air sélectionnées, la
## carte choisie et la carte survolée). Choisie : liseré cyan, halo, barre d'accent à gauche, losange devant le nom,
## buste en pleine lumière. Survol ou focus clavier : la carte s'éclaire un peu et avance de quelques pixels, liseré
## ivoire, ni cyan ni halo ; le focus clavier ajoute deux équerres fines aux coins. Les autres cartes sont en retrait
## (buste assombri). Détail des valeurs : `visual()`. Les sons de survol (`hero_hover`) sont joués ici pour que le
## solo et la coop sonnent pareil.
##
## Utilisation : `var card := HeroCard.new(); card.setup(id, name, role, bust_texture, accent)`, puis `toggle_mode`
## et `button_group` comme pour un Button ordinaire. `set_picks()` affiche les places des autres joueurs (coop).

const Orn := preload("res://src/ui/celeste_ornament.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")

const FADE_SHADER := """
shader_type canvas_item;
uniform vec2 rect_size = vec2(200.0, 90.0);
varying vec2 lp;
uniform float radius = 14.0;
uniform float dim = 1.0;
uniform vec4 tint : source_color = vec4(0.37, 0.89, 0.95, 1.0);
uniform float glow = 0.0;
void vertex() {
	lp = VERTEX;
}
void fragment() {
	vec4 c = texture(TEXTURE, UV);
	vec2 r = lp / rect_size;
	float fade = smoothstep(0.0, 0.7, r.x);
	float bottom = 1.0 - smoothstep(0.82, 1.0, r.y) * 0.5;
	vec2 p = (r - 0.5) * rect_size;
	vec2 q = abs(p) - (rect_size * 0.5 - vec2(radius));
	float d = length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - radius;
	float mask = 1.0 - smoothstep(-1.0, 0.5, d);
	vec3 rgb = c.rgb * dim;
	rgb = mix(rgb, rgb * (1.0 + 0.35 * glow) + tint.rgb * 0.08 * glow, 1.0);
	COLOR = vec4(rgb, c.a * fade * bottom * mask);
}
"""

var hero_id := ""
var accent := Orn.CYAN
var title_text := ""
var role_text := ""
var _hover := 0.0   # 0 → 1 au survol ou au focus
var _sel := 0.0     # 0 → 1 une fois sélectionnée
var _portrait: TextureRect
var _overlay: Control   # texte et emblème, dessinés au-dessus du buste
var _material: ShaderMaterial
var _picks: Array = []   # [{ "text": "J1", "color": Color }]


func setup(id: String, title: String, role: String, bust: Texture2D, hero_color: Color) -> void:
	hero_id = id
	title_text = title.to_upper()
	role_text = role
	accent = hero_color
	_portrait.texture = bust
	queue_redraw()


## Apparence d'une carte selon son survol `hover` et sa sélection `sel` (0 à 1, déjà lissés) : décalage `lift` (px),
## couleur et épaisseur du liseré, halo, luminosité du buste `dim`, barre d'accent `bar` (0 à 1). Seule la
## sélection donne du cyan, un halo et la barre : une carte survolée ne ressemble jamais à la carte choisie.
static func visual(hover: float, sel: float, disabled := false) -> Dictionary:
	var h := hover * (1.0 - sel)   # le survol d'une carte déjà choisie n'ajoute rien
	var border := Color(Orn.IVORY, 0.16 + 0.3 * h).lerp(Color(Orn.CYAN, 0.98), sel)
	return {
		"lift": 3.0 * h + 6.0 * sel,
		"border": border,
		"border_width": 2 if sel >= 0.5 else 1,
		"glow": 0.38 * sel,
		"shadow": 16.0 * sel,
		"dim": (0.45 if disabled and sel < 0.5 else 0.58) + 0.17 * h + 0.42 * sel,
		"bar": sel,
		"bg": Color(0.03, 0.038, 0.055, 0.86).lerp(Color(0.045, 0.06, 0.08, 0.9), h).lerp(Color(0.035, 0.12, 0.15, 0.95), sel),
	}


func set_picks(picks: Array) -> void:
	_picks = picks
	queue_redraw()


func _init() -> void:
	toggle_mode = true
	clip_contents = false
	focus_mode = Control.FOCUS_ALL
	custom_minimum_size = Vector2(0, 96)
	var empty := StyleBoxEmpty.new()
	for state in ["normal", "hover", "pressed", "hover_pressed", "focus", "disabled"]:
		add_theme_stylebox_override(state, empty)
	var shader := Shader.new()
	shader.code = FADE_SHADER
	_material = ShaderMaterial.new()
	_material.shader = shader
	_portrait = TextureRect.new()
	_portrait.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_portrait.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_portrait.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_COVERED
	_portrait.material = _material
	_portrait.anchor_left = 0.42
	_portrait.anchor_right = 1.0
	_portrait.anchor_bottom = 1.0
	_portrait.offset_top = 2
	_portrait.offset_bottom = -2
	_portrait.offset_right = -2
	add_child(_portrait)
	_overlay = Control.new()
	_overlay.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_overlay.set_anchors_preset(Control.PRESET_FULL_RECT)
	_overlay.draw.connect(_draw_front)
	add_child(_overlay)


func _ready() -> void:
	mouse_entered.connect(func() -> void: if not disabled: Audio.play("hero_hover"))
	focus_entered.connect(func() -> void: if not disabled: Audio.play("hero_hover"))
	resized.connect(_sync_portrait)
	_sync_portrait()


func _sync_portrait() -> void:
	_material.set_shader_parameter("rect_size", _portrait.size if _portrait.size.x > 1.0 else size * Vector2(0.62, 1.0))


func _process(delta: float) -> void:
	var want_hover := 1.0 if (is_hovered() or has_focus()) and not disabled else 0.0
	var want_sel := 1.0 if button_pressed else 0.0
	var changed := false
	if not is_equal_approx(_hover, want_hover):
		_hover = move_toward(_hover, want_hover, delta * 7.0)
		changed = true
	if not is_equal_approx(_sel, want_sel):
		_sel = move_toward(_sel, want_sel, delta * 5.0)
		changed = true
	if changed:
		queue_redraw()
	var v := visual(_ease(_hover), _ease(_sel), disabled)
	_material.set_shader_parameter("dim", float(v["dim"]))
	_material.set_shader_parameter("glow", _ease(_sel))
	_material.set_shader_parameter("tint", Color(accent.lerp(Orn.CYAN, 0.5)))
	_sync_portrait()


func _draw() -> void:
	var rect := _card_rect()
	_portrait.offset_left = rect.position.x + size.x * 0.0
	var sel := _ease(_sel)
	var v := visual(_ease(_hover), sel, disabled)
	# fond de verre sombre ; seule la sélection y fait monter une lueur cyan
	var box := StyleBoxFlat.new()
	box.set_corner_radius_all(16)
	box.bg_color = v["bg"]
	box.border_color = v["border"]
	box.set_border_width_all(int(v["border_width"]))
	box.shadow_color = Color(Orn.CYAN, float(v["glow"]))
	box.shadow_size = int(float(v["shadow"]))
	box.anti_aliasing = true
	draw_style_box(box, rect)
	# filet de lumière en haut de la carte
	draw_line(rect.position + Vector2(18, 1.5), Vector2(rect.end.x - 18, rect.position.y + 1.5),
			Color(1, 1, 1, 0.05 + 0.1 * sel), 1.0)
	_overlay.queue_redraw()


func _card_rect() -> Rect2:
	var lift := float(visual(_ease(_hover), _ease(_sel))["lift"])
	return Rect2(Vector2(lift, 0.0), size - Vector2(lift, 0.0)).grow(-2.0)


func _draw_front() -> void:
	var rect := _card_rect()
	var sel := _ease(_sel)
	var hov := _ease(_hover)
	var ci: Control = _overlay
	# nom et rôle
	var text_x := rect.position.x + 26.0
	var max_w := rect.size.x * 0.58 - (text_x - rect.position.x)
	var title_font: Font = UiFonts.celeste_title()
	var fs := 19
	var lines: Array[String] = [title_text]
	while fs > 15 and title_font.get_string_size(title_text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x > max_w:
		fs -= 1
	if title_font.get_string_size(title_text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x > max_w and title_text.contains(" "):
		var cut := title_text.rfind(" ", title_text.length() / 2 + 2)   # coupe au milieu, sur un espace
		if cut < 0:
			cut = title_text.find(" ")
		lines = [title_text.substr(0, cut), title_text.substr(cut + 1)]
	var base_y := rect.position.y + rect.size.y * 0.5
	var has_picks := not _picks.is_empty()
	var block := fs * lines.size() + 22.0 + (18.0 if has_picks else 0.0)
	var name_y := base_y - block * 0.5 + fs * 0.85
	var name_color := Color(Orn.IVORY, 0.72 + 0.14 * hov).lerp(Color(1.0, 1.0, 1.0), sel)
	# barre d'accent du héros choisi, le long du bord gauche, et losange devant le nom
	if sel > 0.01:
		var bar := Rect2(rect.position + Vector2(7.0, 16.0), Vector2(3.0, rect.size.y - 32.0))
		ci.draw_rect(bar, Color(accent.lerp(Orn.CYAN, 0.35), 0.95 * sel))
		ci.draw_rect(bar.grow(2.0), Color(Orn.CYAN, 0.18 * sel))
		var d := Vector2(text_x - 12.0, name_y - fs * 0.36)
		var k := 4.0 * sel
		ci.draw_colored_polygon(PackedVector2Array([d + Vector2(0, -k), d + Vector2(k, 0), d + Vector2(0, k), d + Vector2(-k, 0)]),
				Color(Orn.CYAN, sel))
	# focus clavier ou manette sur une carte non choisie : deux équerres fines, pas de cyan
	if has_focus() and sel < 0.5:
		var c := Color(Orn.IVORY, 0.7)
		var a := rect.grow(-5.0)
		ci.draw_polyline(PackedVector2Array([a.position + Vector2(0, 14), a.position, a.position + Vector2(14, 0)]), c, 1.5)
		ci.draw_polyline(PackedVector2Array([a.end - Vector2(0, 14), a.end, a.end - Vector2(14, 0)]), c, 1.5)
	for i in lines.size():
		ci.draw_string(title_font, Vector2(text_x, name_y + i * (fs + 2.0)), lines[i], HORIZONTAL_ALIGNMENT_LEFT, -1, fs, name_color)
	name_y += (lines.size() - 1) * (fs + 2.0)
	var tech: Font = UiFonts.celeste_tech()
	var role_color := Color(accent.lerp(Color.WHITE, 0.35), 0.5 + 0.4 * maxf(sel, hov))
	ci.draw_string(tech, Vector2(text_x, name_y + 19.0), role_text.to_upper(), HORIZONTAL_ALIGNMENT_LEFT, max_w, 11, role_color)
	var x := text_x
	for pick: Dictionary in _picks:
		ci.draw_string(tech, Vector2(x, name_y + 38.0), str(pick["text"]), HORIZONTAL_ALIGNMENT_LEFT, -1, 12, pick["color"])
		x += 30.0


func _ease(t: float) -> float:
	return t * t * (3.0 - 2.0 * t)
