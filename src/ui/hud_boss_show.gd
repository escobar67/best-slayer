extends Control
## Mise en scène locale des boss (ADR-0005 : présentation seule, jamais d'écriture dans la simulation ; demandes de
## Juan David du 2026-12-03 « rendre le boss beaucoup plus épique » et du 2026-12-04 « enlève ces phrases »,
## « un temps d'apparition »).
## - Entrée : bandes cinéma dès l'apparition, pendant que le boss sort de terre (src/vfx/boss_arrival.gd) ; à l'impact
##   (`feedback.json > boss_arrival > reveal_share` × intro_time) : flash à la couleur du boss, secousse, gel d'image
##   court et carte-titre (épithète au-dessus, NOM ; aucune phrase dessous).
## - Changement de phase : flash, gel d'image court du boss et de la caméra (hitstop, jamais Engine.time_scale),
##   carte NOM + « PHASE II ».
## - Mort : gel plus long, flash et secousse, sans carte : l'offre de récompense (boss intermédiaire) ou l'écran de
##   fin (boss final) s'ouvrent aussitôt et ont la priorité.
## Secousse et flash passent par Feedback (photosensibilité, héros local). Réglages : `feedback.json > boss_show`.

const GameData := preload("res://src/core/game_data.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const BossBarModel := preload("res://src/ui/boss_bar_model.gd")

## Vrai pendant les bandes cinéma, faux à leur retrait : le HUD de combat s'efface le temps de l'entrée du boss
## (convention des jeux AAA ; retour de Juan David du 2026-12-14, les bandes masquaient les touches).
signal cinematic_changed(on: bool)

var cfg := {}
var _top: ColorRect
var _bottom: ColorRect
var _flash: ColorRect
var _card: VBoxContainer
var _epithet: Label
var _name: Label
var _rule: ColorRect
var _tween: Tween
var _bars_tween: Tween
var _reveal_tween: Tween
## Dernière carte montrée (« intro », « phase », « death ») : lue par les tests et les outils de capture.
var last_card := ""


func _ready() -> void:
	cfg = GameData.get_domain("feedback").get("boss_show", {})
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_flash = ColorRect.new()
	_flash.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_flash.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_flash.color = Color(1, 1, 1, 0)
	add_child(_flash)
	_top = _band(true)
	_bottom = _band(false)
	_card = VBoxContainer.new()
	_card.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_card.alignment = BoxContainer.ALIGNMENT_CENTER
	_card.add_theme_constant_override("separation", 4)
	_card.anchor_left = 0.05
	_card.anchor_right = 0.95
	# Bande haute, sous la barre de vie du boss (audit du 2026-12-04, point 41 : au quart de l'écran, la carte couvrait
	# le boss) : `hud.json > announce > boss_top_px` / `boss_card_px`, place réservée dans la file des annonces
	var announce: Dictionary = GameData.get_domain("hud").get("announce", {})
	_card.anchor_top = 0.0
	_card.anchor_bottom = 0.0
	_card.offset_left = 0.0
	_card.offset_right = 0.0
	_card.offset_top = float(announce.get("boss_top_px", 150.0))
	_card.offset_bottom = _card.offset_top + float(announce.get("boss_card_px", 140.0))
	_card.modulate.a = 0.0
	add_child(_card)
	_epithet = _label(int(cfg.get("epithet_font_px", 20)), UiTheme.tech_font())
	_name = _label(int(cfg.get("name_font_px", 64)), UiTheme.title_font())
	_name.add_theme_constant_override("outline_size", 10)
	_rule = ColorRect.new()
	_rule.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_rule.custom_minimum_size = Vector2(0, 2)
	_rule.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	_card.add_child(_epithet)
	_card.add_child(_name)
	_card.add_child(_rule)


func _band(top: bool) -> ColorRect:
	var r := ColorRect.new()
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	r.color = Color(0, 0, 0, 0.92)
	r.anchor_left = 0.0
	r.anchor_right = 1.0
	r.anchor_top = 0.0 if top else 1.0
	r.anchor_bottom = 0.0 if top else 1.0
	r.offset_top = 0.0
	r.offset_bottom = 0.0
	add_child(r)
	return r


func _label(px: int, font: Font) -> Label:
	var l := Label.new()
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	if font != null:
		l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", px)
	l.add_theme_color_override("font_color", UiTheme.TEXT)
	l.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.9))
	l.add_theme_constant_override("outline_size", 6)
	return l


## Couleur propre du boss (`bosses.json > <boss> > model > telegraph`), sinon rouge corps à corps.
static func accent_of(boss_data: Dictionary) -> Color:
	var c := str((boss_data.get("model", {}) as Dictionary).get("telegraph", ""))
	return Color(c) if c != "" else Color("#E0331F")


## Entrée du boss : bandes tout de suite ; flash, secousse et carte-titre à l'impact, `reveal_delay` s plus tard.
func show_intro(boss_data: Dictionary, boss: Node = null, reveal_delay := 0.0) -> void:
	var accent := accent_of(boss_data)
	var card := float(cfg.get("card_seconds", 3.0))
	clear()
	_letterbox(reveal_delay + card)
	if reveal_delay <= 0.0:
		_reveal(boss_data, boss, accent, card)
		return
	last_card = "arrival"
	_reveal_tween = create_tween()
	_reveal_tween.tween_interval(reveal_delay)
	_reveal_tween.tween_callback(func() -> void: _reveal(boss_data, boss, accent, card))


func _reveal(boss_data: Dictionary, boss: Node, accent: Color, card: float) -> void:
	_effects(cfg.get("intro", {}), accent, boss if is_instance_valid(boss) else null)
	_show_card("intro", str(boss_data.get("epithet", "")).to_upper(), str(boss_data.get("name", tr("Boss"))),
		accent, card)


## Changement de phase `phase` (2, 3…) : gel d'image court, flash, carte « PHASE II ».
func show_phase(boss_data: Dictionary, phase: int, boss: Node = null) -> void:
	var accent := accent_of(boss_data)
	_effects(cfg.get("phase", {}), accent, boss)
	_show_card("phase", str(boss_data.get("name", "")), tr("PHASE %s") % BossBarModel.roman(phase),
		accent, float(cfg.get("phase_card_seconds", 2.2)))


## Mort du boss : gel plus long, flash et secousse (la carte en cours s'efface : la récompense prend la place).
func show_death(boss_data: Dictionary, boss: Node = null) -> void:
	clear()
	last_card = "death"
	_effects(cfg.get("death", {}), accent_of(boss_data), boss)


## Efface tout (fin de partie : l'écran de fin prend la place).
func clear() -> void:
	for t in [_tween, _bars_tween, _reveal_tween]:
		if t != null and t.is_valid():
			t.kill()
	_card.modulate.a = 0.0
	_flash.color.a = 0.0
	_top.offset_bottom = 0.0
	_bottom.offset_top = 0.0
	cinematic_changed.emit(false)


func _effects(e: Dictionary, accent: Color, boss: Node) -> void:
	var feedback := get_node_or_null(^"/root/Feedback")
	if feedback == null:
		return
	var shake := float(e.get("shake", 0.0))
	if shake > 0.0:
		feedback.call("shake", shake)
	var alpha := float(e.get("flash_alpha", 0.0)) * float(feedback.call("flash_strength", true))
	if alpha > 0.0:
		_flash.color = Color(accent.lerp(Color.WHITE, 0.55), alpha)
		var ft := create_tween()
		ft.tween_property(_flash, "color:a", 0.0, 0.45).set_ease(Tween.EASE_OUT)
	var ms := int(e.get("hitstop_ms", 0))
	if ms > 0 and boss != null and is_instance_valid(boss):
		var nodes: Array = []
		var body := boss.get_node_or_null(^"Body")
		if body != null:
			nodes.append(body)
		var cam := get_viewport().get_camera_3d() if get_viewport() != null else null
		if cam != null:
			nodes.append(cam)
		feedback.call("hitstop", ms, nodes)


func _letterbox(hold: float) -> void:
	var px := float(cfg.get("letterbox_px", 64.0))
	var t_in := float(cfg.get("letterbox_in_s", 0.35))
	if _bars_tween != null and _bars_tween.is_valid():
		_bars_tween.kill()
	_bars_tween = create_tween().set_parallel(true)
	_bars_tween.tween_property(_top, "offset_bottom", px, t_in).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	_bars_tween.tween_property(_bottom, "offset_top", -px, t_in).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	_bars_tween.chain().tween_interval(maxf(hold - t_in * 2.0, 0.1))
	_bars_tween.chain().tween_callback(cinematic_changed.emit.bind(false))
	_bars_tween.parallel().tween_property(_top, "offset_bottom", 0.0, t_in)
	_bars_tween.parallel().tween_property(_bottom, "offset_top", 0.0, t_in)
	cinematic_changed.emit(true)


func _show_card(kind: String, small: String, big: String, accent: Color, seconds: float) -> void:
	last_card = kind
	_epithet.text = small
	_epithet.visible = small != ""
	_epithet.add_theme_color_override("font_color", accent.lerp(Color.WHITE, 0.35))
	_name.text = big
	_name.add_theme_color_override("font_color", UiTheme.IVORY)
	_rule.color = accent
	_rule.custom_minimum_size.x = 0.0
	if _tween != null and _tween.is_valid():
		_tween.kill()
	_card.pivot_offset = _card.size * 0.5
	_card.scale = Vector2.ONE * 1.12
	_card.modulate.a = 0.0
	_tween = create_tween()
	_tween.tween_property(_card, "modulate:a", 1.0, 0.18)
	_tween.parallel().tween_property(_card, "scale", Vector2.ONE, 0.35).set_trans(Tween.TRANS_BACK) \
		.set_ease(Tween.EASE_OUT)
	_tween.parallel().tween_property(_rule, "custom_minimum_size:x", 420.0, 0.5).set_trans(Tween.TRANS_CUBIC) \
		.set_ease(Tween.EASE_OUT)
	_tween.tween_interval(maxf(seconds - 0.8, 0.2))
	_tween.tween_property(_card, "modulate:a", 0.0, 0.45)
