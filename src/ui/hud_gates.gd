extends Control
## Repères des portes de vague hors écran (GDD Vagues & apparitions R9b, 2026-12-02) : pendant l'annonce et la vague,
## une pastille au bord de l'écran (pictogramme d'arche et chevron vers la porte) signale chaque porte ouverte (groupe
## `wave_gate`, `wave_gate_marker.gd`) qui n'est pas visible. Forme différente des flèches de danger (`hud_danger.gd`,
## un triangle seul) : doublon de forme du code couleur. Pulsée à 1,5 Hz pendant l'annonce, fixe pendant la vague.
## Affichage seulement.

const HudModel := preload("res://src/ui/hud_model.gd")

## Distance du repère au bord de l'écran et rayon de sa pastille (px à 720 p, mis à l'échelle de la hauteur).
const MARGIN := 82.0   # pastille (28) + chevron (31) + marge : le chevron sortait de l'écran à 56
const RADIUS := 28.0
## Pulsation pendant l'annonce (Hz).
const PULSE_HZ := 1.5
## Au-delà de cette composante « vers le bas » de la direction, la porte est derrière : repère dans un coin bas.
const BEHIND := 0.6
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
		# Derrière la caméra (ou dans son plan), unproject_position n'a pas de sens et le moteur lève une erreur :
		# la porte est traitée comme hors écran.
		var sp := Vector2(-1.0, -1.0) if behind else cam.unproject_position(at)
		if not HudModel.is_offscreen(sp, size, behind):
			continue
		var e := radar_arrow(cam.global_transform, at, size)
		_arrows.append({"pos": e["pos"], "angle": e["angle"], "color": gate.get("color"),
			"announcing": bool(gate.get("announcing"))})
	queue_redraw()


## Repère « radar » vers `target` hors écran : direction au sol vue de la caméra (devant = haut de l'écran, derrière =
## bas), posé sur l'ellipse du bord de l'écran, hors des bandes du HUD. Une porte derrière le héros (direction plus
## basse que `BEHIND`) va dans le coin bas du côté du demi-tour le plus court, à droite si elle est pile derrière :
## au centre, le repère se confondait avec les icônes de compétences (relecture DA du 2026-12-02).
## Exemple : caméra à l'origine regardant -Z, cible en (0, 0, 20) → coin bas droit, angle PI / 2.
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
	if dir.y > BEHIND:
		pos.x = MARGIN * k if dir.x < -0.05 else size.x - MARGIN * k
	pos.y = clampf(pos.y, TOP_BAND * k, size.y - BOTTOM_BAND * k)
	return {"pos": pos, "angle": dir.angle()}


func _draw() -> void:
	var u := get_viewport_rect().size.y / 720.0
	var radius := RADIUS * u
	for a in _arrows:
		var col: Color = a["color"]
		var p: Vector2 = a["pos"]
		var ang: float = a["angle"]
		var fwd := Vector2.from_angle(ang)
		var pulse := 0.5 + 0.5 * sin(_time * TAU * PULSE_HZ) if a["announcing"] else 0.0
		col.a = 0.75 + 0.25 * pulse if a["announcing"] else 0.7
		# pastille sombre : le repère se lit sur le sol clair du Radôme comme sur la nuit de la Cour
		var ring := radius * (1.0 + 0.08 * pulse)
		draw_circle(p, ring, Color(0.0, 0.0, 0.0, 0.5))
		draw_arc(p, ring + 2.5 * u, 0.0, TAU, 40, Color(1.0, 1.0, 1.0, 0.3), 1.0 * u, true)   # liseré clair (nuit)
		draw_arc(p, ring, 0.0, TAU, 40, col, 3.0 * u, true)
		# pictogramme d'arche dans la pastille (doublon de forme : « une porte », pas « un ennemi »)
		var w := radius * 0.42
		var h := radius * 0.5
		var base := p + Vector2(0.0, h * 0.85)
		var arch := PackedVector2Array([base + Vector2(-w, 0.0), base + Vector2(-w, -h)])
		for i in range(1, 12):
			var t := PI + PI * i / 12.0
			arch.append(base + Vector2(0.0, -h) + Vector2(cos(t), sin(t)) * w)
		arch.append(base + Vector2(w, -h))
		arch.append(base + Vector2(w, 0.0))
		draw_polyline(arch, col, 3.5 * u, true)
		# chevron hors de la pastille, pointe vers la porte
		var tip := p + fwd * (radius + 16.0 * u)
		var l := tip + Vector2.from_angle(ang + 2.45) * 15.0 * u
		var r := tip + Vector2.from_angle(ang - 2.45) * 15.0 * u
		draw_polyline(PackedVector2Array([l, tip, r]), Color(0.0, 0.0, 0.0, 0.5), 9.0 * u, true)
		draw_polyline(PackedVector2Array([l, tip, r]), col, 5.0 * u, true)
