extends Control
## Flèches des portes de vague hors écran (GDD Vagues & apparitions R9b, 2026-12-02) : pendant l'annonce et la vague,
## une double flèche au bord de l'écran pointe vers chaque porte ouverte (groupe `wave_gate`, `wave_gate_marker.gd`)
## qui n'est pas visible. Forme différente des flèches de danger (`hud_danger.gd`, un seul triangle) : un chevron
## double, doublon de forme du code couleur. Pulsée pendant l'annonce, fixe pendant la vague. Affichage seulement.

const HudModel := preload("res://src/ui/hud_model.gd")

const MARGIN := 64.0
const SIZE := 20.0
## Bandes de l'écran gardées libres : bandeau de vague en haut, barre de vie et compétences en bas (px à 720 p,
## mis à l'échelle de la hauteur de l'écran).
const TOP_BAND := 110.0
const BOTTOM_BAND := 200.0

var _arrows: Array = []   # [{pos, angle, color, announcing}]
var _time := 0.0


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE


func _process(delta: float) -> void:
	_time += delta
	_arrows.clear()
	var cam := get_viewport().get_camera_3d()
	if cam == null or get_tree().paused:
		queue_redraw()
		return
	var size := get_viewport_rect().size
	for n in get_tree().get_nodes_in_group(&"wave_gate"):
		var gate := n as Node3D
		if gate == null or not gate.is_inside_tree():
			continue
		var at := gate.global_position + Vector3.UP * 2.0   # milieu de l'arche
		var behind := cam.is_position_behind(at)
		var sp := cam.unproject_position(at)
		if not HudModel.is_offscreen(sp, size, behind):
			continue
		var e := radar_arrow(cam.global_transform, at, size)
		_arrows.append({"pos": e["pos"], "angle": e["angle"], "color": gate.get("color"),
			"announcing": bool(gate.get("announcing"))})
	queue_redraw()


## Flèche « radar » vers `target` hors écran : direction au sol vue de la caméra (devant = haut de l'écran, derrière =
## bas), posée sur l'ellipse du bord de l'écran, hors des bandes du HUD. Une porte pile derrière donne une flèche vers le
## bas au-dessus de la barre de vie (la flèche de bord d'écran, elle, tombait sous la barre).
## Exemple : caméra à l'origine regardant -Z, cible en (0, 0, 20) → flèche en bas au centre, angle PI / 2.
static func radar_arrow(cam_xf: Transform3D, target: Vector3, size: Vector2) -> Dictionary:
	# repère de la caméra ramené au sol (le tangage de la caméra ne compte pas)
	var right := Vector3(cam_xf.basis.x.x, 0.0, cam_xf.basis.x.z).normalized()
	var fwd := Vector3(-cam_xf.basis.z.x, 0.0, -cam_xf.basis.z.z).normalized()
	var d := target - cam_xf.origin
	var dir := Vector2(d.dot(right), -d.dot(fwd))
	if dir.length() < 0.001:
		dir = Vector2.DOWN
	dir = dir.normalized()
	var k := size.y / 720.0
	var c := size * 0.5
	var pos := c + Vector2(dir.x * (c.x - MARGIN * k), dir.y * (c.y - MARGIN * k))
	pos.y = clampf(pos.y, TOP_BAND * k, size.y - BOTTOM_BAND * k)
	return {"pos": pos, "angle": dir.angle()}


func _draw() -> void:
	var u := get_viewport_rect().size.y / 720.0
	for a in _arrows:
		var col: Color = a["color"]
		col.a = (0.7 + 0.3 * sin(_time * 7.0)) if a["announcing"] else 0.6
		var p: Vector2 = a["pos"]
		var ang: float = a["angle"]
		var fwd := Vector2.from_angle(ang)
		# deux chevrons emboîtés, pointe vers la porte, avec un liseré sombre pour se lire sur un décor clair
		for k in 2:
			var tip := p + fwd * (SIZE - k * SIZE * 0.75) * u
			var l := tip + Vector2.from_angle(ang + 2.4) * SIZE * u
			var r := tip + Vector2.from_angle(ang - 2.4) * SIZE * u
			draw_polyline(PackedVector2Array([l, tip, r]), Color(0.0, 0.0, 0.0, col.a * 0.6), 9.0 * u, true)
			draw_polyline(PackedVector2Array([l, tip, r]), col, 5.0 * u, true)
