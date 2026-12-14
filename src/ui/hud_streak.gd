extends Control
## Série d'éliminations du HUD v3 (coin haut gauche, maquette du 2026-12-14) : « ×14 » en grand, la ligne
## « Série · +1 % dégâts » et une jauge qui se vide pendant le délai avant la fin de la série (`MatchMath.STREAK_GAP`).
## Affichage seul : la série et son bonus viennent du signal `streak_changed` du serveur de partie.
## Exemple : `var s := HudStreak.new(); add_child(s); s.show_streak(14, 0.01)`

const UiFonts := preload("res://src/core/ui_fonts.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const INK := Color8(237, 230, 214)
const GOLD := Color8(184, 151, 90)
const GOLD_LIGHT := Color8(226, 204, 151)

var streak := 0
var bonus := 0.0
## Secondes restantes avant la fin de la série (jauge), remises à `MatchMath.STREAK_GAP` à chaque élimination.
var time_left := 0.0

var _count: Label
var _cross: Label
var _caption: Label


func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	custom_minimum_size = Vector2(320, 120)
	_cross = _make(tr("×"), UiFonts.celeste_title(), 26, GOLD_LIGHT)
	_cross.position = Vector2(0, 22)
	_count = _make("", UiFonts.celeste_title(), 56, INK)
	_count.position = Vector2(20, -8)
	_caption = _make("", UiFonts.celeste_tech(), 18, GOLD_LIGHT)
	_caption.position = Vector2(0, 66)
	visible = false


## Nouvelle valeur de série (0 : masquée) ; relance la jauge.
func show_streak(new_streak: int, new_bonus: float) -> void:
	streak = new_streak
	bonus = new_bonus
	visible = streak > 0
	if streak <= 0:
		return
	time_left = MatchMath.STREAK_GAP
	_count.text = str(streak)
	_caption.text = caption_text(tr("Série"), tr("+%d %% dégâts"), bonus)
	queue_redraw()


## « SÉRIE · +1 % DÉGÂTS » ; « SÉRIE » seul tant que le bonus est nul. `series` et `bonus_fmt` : textes traduits.
static func caption_text(series: String, bonus_fmt: String, b: float) -> String:
	if b <= 0.0:
		return series.to_upper()
	var dot := String.chr(0xB7)   # point médian (écrit en code : signe typographique, pas un texte à traduire)
	return series.to_upper() + "  " + dot + "  " + (bonus_fmt % roundi(b * 100.0)).to_upper()


## Part restante de la jauge (1 → 0).
func gauge_ratio() -> float:
	return clampf(time_left / MatchMath.STREAK_GAP, 0.0, 1.0)


func _process(delta: float) -> void:
	if not visible or get_tree().paused:
		return
	time_left = maxf(time_left - delta, 0.0)
	queue_redraw()


func _draw() -> void:
	var y := 98.0
	var w := 180.0
	draw_rect(Rect2(0, y, w, 2), Color(0, 0, 0, 0.55))
	draw_rect(Rect2(0, y, w * gauge_ratio(), 2), GOLD)


func _make(text: String, font: Font, px: int, color: Color) -> Label:
	var l := Label.new()
	l.text = text
	l.add_theme_font_override("font", font)
	l.add_theme_font_size_override("font_size", px)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_shadow_color", Color(0, 0, 0, 0.85))
	l.add_theme_constant_override("shadow_offset_y", 2)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(l)
	return l
