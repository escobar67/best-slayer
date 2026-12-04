extends Control
## Alerte de vie basse (GDD HUD de combat R5) : bord de l'écran rouge qui pulse, uniquement sur les bords
## (le centre reste libre pour les télégraphes). Purement visuel ; activé par le HUD.

const Model := preload("res://src/ui/combat_hud_model.gd")
## Rouge « danger corps à corps » de l'art bible
const ALERT_COLOR := Color("#e0331f")
const BANDS := 10
const BAND_WIDTH := 5.0

## Alerte affichée
var active := false
var period := 0.9
var min_alpha := 0.25
var max_alpha := 0.6
var _t := 0.0


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE


## Active ou coupe l'alerte (la pulsation repart de son minimum à chaque activation).
func set_active(on: bool) -> void:
	if on and not active:
		_t = 0.0
	active = on
	queue_redraw()


## Opacité actuelle du bord (0 si inactif).
func current_alpha() -> float:
	return Model.pulse_alpha(_t, period, min_alpha, max_alpha) if active else 0.0


func _process(delta: float) -> void:
	if active:
		_t += delta
		queue_redraw()


func _draw() -> void:
	if not active:
		return
	var a := current_alpha()
	var rect := Rect2(Vector2.ZERO, size)
	var color := preload("res://src/core/danger_palette.gd").adapt(ALERT_COLOR)   # mode daltonien (audit point 37)
	for i in BANDS:
		var k := 1.0 - float(i) / BANDS
		var r := rect.grow(-BAND_WIDTH * (i + 0.5))
		draw_rect(r, Color(color, a * k * k), false, BAND_WIDTH)
