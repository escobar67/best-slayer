extends RefCounted
## HUD de combat v3 « fer forgé » (maquette validée par Juan David le 2026-12-14, `design/ux/hud-v3.md`) : vie et XP
## en bas à gauche dans un cadre de fer, vague au centre haut sans plaque, série en haut à gauche (`hud_streak.gd`),
## capacités en biseaux de fer en bas à droite (`hud_ability_icon.gd`, mode `forged`). Mise en page seulement :
## aucune valeur de jeu n'est lue ni modifiée ici. Positions en pixels d'un écran de 1080 px de haut (la racine du
## HUD est mise à l'échelle par `hud_scaler.gd`) ; réglages dans `hud.json > forged_hud`.
## Exemple : `HudForgeSkin.apply(self)` à la fin de `hud.gd > _layout_scene_nodes()`.

const UiTheme := preload("res://src/ui/ui_theme.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const DIR := "res://assets/ui/v3/"
## Encre (texte principal) et or désaturé de la maquette v3.
const INK := Color8(237, 230, 214)
const GOLD := Color8(184, 151, 90)
const GOLD_LIGHT := Color8(226, 204, 151)


## Réglages `hud.json > forged_hud` : `enabled` (false = HUD Céleste d'avant), `vitals` [gauche, haut, largeur],
## `ability_px`, `ability_gap_px`, `ability_right_px`, `ability_bottom_px`, `icons` (textures par héros).
static func settings(cfg: Dictionary) -> Dictionary:
	return cfg.get("forged_hud", {}) as Dictionary


static func enabled(cfg: Dictionary) -> bool:
	return bool(settings(cfg).get("enabled", false))


## Applique la mise en page v3 aux nœuds du HUD `hud` (hud.gd) déjà placés par la mise en page Céleste.
static func apply(hud: CanvasLayer) -> void:
	var cfg: Dictionary = hud.get("cfg")
	var s := settings(cfg)
	var root: Control = hud.get("root")
	for n: String in ["VitalsPlate", "WavePlate", "KillsPlate"]:
		var plate := root.get_node_or_null(n) as CanvasItem
		if plate != null:
			plate.visible = false
	var caption := hud.get_node_or_null("KillsCaption") as CanvasItem
	if caption != null:
		caption.visible = false
	# Les éliminations restent comptées (écran de pause, fin de partie) ; le coin haut gauche montre la série.
	(hud.get("kills_label") as CanvasItem).visible = false
	_layout_vitals(hud, root, s)
	_layout_wave(hud, root)


static func _layout_vitals(hud: CanvasLayer, root: Control, s: Dictionary) -> void:
	var v: Array = s.get("vitals", [58.0, -120.0, 576.0])
	var left := float(v[0])
	var top := float(v[1])
	var width := float(v[2])
	var frame := NinePatchRect.new()
	frame.name = "VitalsFrame"
	frame.texture = load(DIR + "hp_frame_1x.png")
	frame.patch_margin_left = 12
	frame.patch_margin_right = 12
	frame.patch_margin_top = 6
	frame.patch_margin_bottom = 6
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(frame)
	hud.call("place", frame, Control.PRESET_BOTTOM_LEFT, left, top, left + width, top + 31.0)
	var bar: ProgressBar = hud.get("health_bar")
	hud.call("place", bar, Control.PRESET_BOTTOM_LEFT, left + 7.0, top + 7.0, left + width - 7.0, top + 24.0)
	bar.add_theme_stylebox_override("background", _flat(Color(0.03, 0.025, 0.02, 0.92)))
	var fill: StyleBoxFlat = hud.get("_hp_fill")
	fill.corner_radius_top_left = 0
	fill.corner_radius_top_right = 0
	fill.corner_radius_bottom_left = 0
	fill.corner_radius_bottom_right = 0
	fill.border_width_left = 0
	fill.border_width_top = 0
	fill.border_width_right = 0
	fill.border_width_bottom = 0
	fill.expand_margin_top = 0.0
	fill.expand_margin_bottom = 0.0
	# Relief de la barre : reflet clair en haut, ombre en bas, par-dessus le remplissage
	var sheen := TextureRect.new()
	sheen.name = "Sheen"
	sheen.texture = _vertical_gradient([Color(1, 1, 1, 0.22), Color(1, 1, 1, 0.0), Color(0, 0, 0, 0.0), Color(0, 0, 0, 0.35)],
		[0.0, 0.45, 0.55, 1.0])
	sheen.stretch_mode = TextureRect.STRETCH_SCALE
	sheen.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	sheen.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bar.add_child(sheen)
	sheen.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	# Valeur de vie au-dessus de la barre, à gauche : « 54 / 100 »
	var hp: Label = hud.get("health_label")
	hp.reparent(root)
	hud.call("place", hp, Control.PRESET_BOTTOM_LEFT, left, top - 34.0, left + 240.0, top - 2.0)
	hp.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT
	hp.vertical_alignment = VERTICAL_ALIGNMENT_BOTTOM
	hp.add_theme_font_override("font", UiFonts.celeste_number())
	hp.add_theme_font_size_override("font_size", 24)
	hp.add_theme_color_override("font_color", INK)
	hp.add_theme_constant_override("outline_size", 0)
	hp.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.8))
	hp.add_theme_constant_override("shadow_offset_y", 2)
	# XP : filet d'or sous la vie ; niveau à droite au-dessus de la barre de vie
	var xp: ProgressBar = hud.get("xp_bar")
	hud.call("place", xp, Control.PRESET_BOTTOM_LEFT, left + 10.0, top + 39.0, left + width - 10.0, top + 43.0)
	xp.add_theme_stylebox_override("background", _flat(Color(0.0, 0.0, 0.0, 0.55)))
	xp.add_theme_stylebox_override("fill", _flat(GOLD))
	var level: Label = hud.get("level_label")
	hud.call("place", level, Control.PRESET_BOTTOM_LEFT, left + width - 200.0, top - 34.0, left + width - 6.0, top - 2.0)
	level.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	level.vertical_alignment = VERTICAL_ALIGNMENT_BOTTOM
	level.add_theme_font_override("font", UiFonts.celeste_tech())
	level.add_theme_font_size_override("font_size", UiTheme.TEXT_SECONDARY_MIN)
	level.add_theme_color_override("font_color", GOLD_LIGHT)
	level.add_theme_constant_override("outline_size", 0)
	level.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.8))
	level.add_theme_constant_override("shadow_offset_y", 2)


static func _layout_wave(hud: CanvasLayer, root: Control) -> void:
	# Pas de plaque : un voile sombre très doux derrière le numéro garde la lecture sur un ciel clair
	var veil := TextureRect.new()
	veil.name = "WaveVeil"
	veil.texture = _radial_veil(0.55)
	veil.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	veil.stretch_mode = TextureRect.STRETCH_SCALE
	veil.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(veil)
	root.move_child(veil, 1)
	hud.call("place", veil, Control.PRESET_CENTER_TOP, -260.0, 0.0, 260.0, 130.0)
	var wave: Label = hud.get("wave_label")
	hud.call("place", wave, Control.PRESET_CENTER_TOP, -260.0, 18.0, 260.0, 70.0)
	wave.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	wave.add_theme_font_override("font", UiFonts.celeste_title())
	wave.add_theme_font_size_override("font_size", 38)
	wave.add_theme_color_override("font_color", INK)
	wave.add_theme_constant_override("outline_size", 0)
	wave.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.85))
	wave.add_theme_constant_override("shadow_offset_y", 2)
	# Filet d'or fondu sous la vague ; le chrono (hud_extra.gd) se place dessous
	var rule := TextureRect.new()
	rule.name = "WaveRule"
	rule.texture = _horizontal_rule()
	rule.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	rule.stretch_mode = TextureRect.STRETCH_SCALE
	rule.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.add_child(rule)
	hud.call("place", rule, Control.PRESET_CENTER_TOP, -110.0, 78.0, 110.0, 79.0)


## Texture du glyphe d'une capacité (`slot_id` : dash, skill, ult) pour le héros `hero_id` ; null : glyphe dessiné.
static func ability_texture(cfg: Dictionary, hero_id: String, slot_id: String) -> Texture2D:
	var icons: Dictionary = settings(cfg).get("icons", {})
	var hero: Dictionary = icons.get(hero_id, {})
	var path := str(hero.get(slot_id, icons.get(slot_id, "")))
	if path == "" or not ResourceLoader.exists(path):
		return null
	return load(path) as Texture2D


static func _flat(color: Color) -> StyleBoxFlat:
	var sb := StyleBoxFlat.new()
	sb.bg_color = color
	return sb


static func _vertical_gradient(colors: Array, offsets: Array) -> GradientTexture2D:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array(offsets)
	g.colors = PackedColorArray(colors)
	var t := GradientTexture2D.new()
	t.gradient = g
	t.fill_from = Vector2(0.5, 0.0)
	t.fill_to = Vector2(0.5, 1.0)
	t.width = 4
	t.height = 32
	return t


static func _horizontal_rule() -> GradientTexture2D:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array([0.0, 0.5, 1.0])
	g.colors = PackedColorArray([Color(GOLD, 0.0), Color(GOLD, 0.85), Color(GOLD, 0.0)])
	var t := GradientTexture2D.new()
	t.gradient = g
	t.width = 128
	t.height = 2
	return t


static func _radial_veil(alpha: float) -> GradientTexture2D:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array([0.0, 1.0])
	g.colors = PackedColorArray([Color(0, 0, 0, alpha), Color(0, 0, 0, 0.0)])
	var t := GradientTexture2D.new()
	t.gradient = g
	t.fill = GradientTexture2D.FILL_RADIAL
	t.fill_from = Vector2(0.5, 0.5)
	t.fill_to = Vector2(1.0, 0.5)
	t.width = 128
	t.height = 64
	return t
