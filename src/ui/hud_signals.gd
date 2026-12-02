extends Control
## Signal de coop (idée retenue par Juan David le 2026-12-02 : « se coordonner en ligne sans micro, en un clic ») :
## un appui sur « Signal » (clic molette, G ou croix bas, `settings_model.gd > team_signal`) marque ce que vise le
## centre de l'écran (`TeamSignalRules.pick`) : un ennemi (« attaquez-le » : pointe vers le bas au-dessus de sa
## tête, qui le suit), un objet (autel, marchand, portail, stèle d'un allié, butin : losange), ou le sol (ralliement :
## fanion planté sur le point visé). Couleur du joueur qui marque (GDD Multijoueur PVE L5), contour sombre ; rien au
## sol (L4 : les formes au sol sont aux télégraphes ennemis). Hors de l'écran : pastille au bord avec le même
## pictogramme et un chevron (même placement que les portes, `hud_gates.gd > radar_arrow`). Un signal par joueur, le
## nouveau remplace l'ancien ; il s'efface après `lifetime_s` ou à la mort de l'ennemi marqué.
##
## En ligne : un invité demande à l'hôte (`NetSession.send_signal`), qui filtre et renvoie à tous les autres ; le
## sien s'affiche tout de suite chez lui. Affichage seulement : aucun état de partie, aucun hasard.
## Réglages : `assets/data/hud.json > team_signal`. Groupe `team_signals` (NetSession y livre les signaux reçus).

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/match/team_signal_rules.gd")
const PlayerColors := preload("res://src/core/player_colors.gd")
const HudModel := preload("res://src/ui/hud_model.gd")
const HudGates := preload("res://src/ui/hud_gates.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")

const GROUP := &"team_signals"
const ACTION := &"team_signal"
const OBJECT_GROUPS: Array[StringName] = [&"event_poi", &"revive_marker", &"loot_pickup"]
const ENEMY_GROUPS: Array[StringName] = [&"enemy", &"boss"]

var cfg := {}
## {emplacement: {"kind", "pos": Vector3, "node": Node3D ou null, "born": s (horloge de l'affichage), "color"}}
var signals := {}
var _waves_cfg := {}
var _last_ms := {}
var _time := 0.0
## Signaux à dessiner à cette image : [{"kind", "screen", "ground", "off", "angle", "color", "alpha", "pop", "dist"}]
var _draws: Array = []


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	cfg = (GameData.get_domain("hud").get("team_signal", {}) as Dictionary)
	_waves_cfg = GameData.get_domain("arena_waves")
	add_to_group(GROUP)


func _unhandled_input(event: InputEvent) -> void:
	if not bool(cfg.get("enabled", true)) or not InputMap.has_action(ACTION):
		return
	if event.is_action_pressed(ACTION, false, true) and not get_tree().paused:
		if aim_and_send():
			get_viewport().set_input_as_handled()


## Héros local : vise depuis la caméra de jeu et pose son signal (renvoie faux si rien n'est parti : pas de caméra,
## héros absent, ou appui trop rapproché du précédent).
func aim_and_send() -> bool:
	var hero := _local_hero()
	var cam := get_viewport().get_camera_3d()
	if hero == null or cam == null:
		return false
	var size := get_viewport_rect().size
	var center := size * 0.5
	var k := size.y / 720.0
	var candidates := _candidates(cam, size)
	var from := cam.project_ray_origin(center)
	var dir := cam.project_ray_normal(center)
	var target := Rules.pick(center, k, candidates, _ground(hero, from, dir), cfg)
	var node: Node3D = null
	var pos: Vector3 = target["pos"]
	if int(target["index"]) >= 0:
		node = (candidates[int(target["index"])] as Dictionary)["node"]
		pos = node.global_position
	var slot := _slot_of(hero)
	if not Rules.allow(_last_ms, slot, Time.get_ticks_msec(), cfg):
		return false
	place(slot, str(target["kind"]), pos, node)
	var session := get_tree().get_first_node_in_group(&"net_session")
	if session != null and bool(session.call("is_online")):
		session.call("send_signal", slot, str(target["kind"]), pos, int(session.call("ref_of_node", node)))
	return true


## Signal reçu d'un autre joueur (NetSession) : `ref` désigne l'ennemi ou l'objet marqué (0 : aucun, ou introuvable
## ici : le signal reste à `pos`).
func receive(slot: int, kind: String, pos: Vector3, ref: int) -> void:
	var node: Node3D = null
	var session := get_tree().get_first_node_in_group(&"net_session")
	if ref != 0 and session != null:
		node = session.call("node_of_ref", ref) as Node3D
	place(slot, kind, pos, node)


## Pose (ou remplace) le signal du joueur `slot`, avec son tintement.
func place(slot: int, kind: String, pos: Vector3, node: Node3D) -> void:
	signals[slot] = {"kind": kind, "pos": pos, "node": node, "born": _time,
		"color": PlayerColors.of(slot, _waves_cfg)}
	if is_inside_tree() and DisplayServer.get_name() != "headless":
		Audio.play(str(cfg.get("sound", "team_signal")))


func _process(delta: float) -> void:
	_time += delta
	_draws.clear()
	var cam := get_viewport().get_camera_3d()
	var life := float(cfg.get("lifetime_s", 5.0))
	var fade := float(cfg.get("fade_s", 0.6))
	for slot: int in signals.keys():
		var s: Dictionary = signals[slot]
		var age := _time - float(s["born"])
		var node: Variant = s["node"]
		if node != null and (not is_instance_valid(node) or _dead(node)):
			signals.erase(slot)   # ennemi mort ou objet ramassé : le signal a fait son travail
			continue
		if age >= life:
			signals.erase(slot)
			continue
		if cam == null or get_tree().paused:
			continue
		var anchor := _anchor(s)
		var size := get_viewport_rect().size
		var behind := cam.is_position_behind(anchor)
		var sp := cam.unproject_position(anchor)
		var off := HudModel.is_offscreen(sp, size, behind)
		var d := {"kind": s["kind"], "slot": slot, "screen": sp, "off": off, "color": s["color"],
			"alpha": clampf((life - age) / maxf(fade, 0.01), 0.0, 1.0),
			"pop": 1.0 + float(cfg.get("pop", 0.6)) * maxf(0.0, 1.0 - age / float(cfg.get("pop_s", 0.25))),
			"dist": cam.global_position.distance_to(anchor)}
		if s["kind"] == "rally":
			var foot: Vector3 = s["pos"]
			d["ground"] = cam.unproject_position(foot) if not cam.is_position_behind(foot) else sp
		elif s["kind"] == "enemy" and s["node"] is Node3D and not off:
			# Cadre en coins autour du corps marqué (des pieds au haut de la barre de vie) : « celui-là »
			var feet := (s["node"] as Node3D).global_position
			if not cam.is_position_behind(feet):
				d["feet"] = cam.unproject_position(feet)
		if off:
			var e := HudGates.radar_arrow(cam.global_transform, anchor, size)
			# Un cran plus près du centre que les portes de vague (même ellipse) : les pastilles ne se chevauchent pas
			var inset := float(cfg.get("edge_inset_px", 60.0)) * size.y / 720.0
			d["screen"] = (e["pos"] as Vector2) + ((size * 0.5) - (e["pos"] as Vector2)).normalized() * inset
			d["angle"] = e["angle"]
		_draws.append(d)
	queue_redraw()


## Point 3D où se dessine le signal : au-dessus de la tête de l'ennemi (sa barre de vie), au-dessus de l'objet, ou
## en haut du fanion de ralliement.
func _anchor(s: Dictionary) -> Vector3:
	var node: Variant = s["node"]
	if node is Node3D and is_instance_valid(node):
		var n := node as Node3D
		var bar := n.get_node_or_null(^"HealthBar3D") as Node3D
		if bar != null:
			return bar.global_position + Vector3.UP * float(cfg.get("above_bar_m", 0.55))
		var h := float(cfg.get("boss_height_m", 5.0)) if n.is_in_group(&"boss") \
			else float(cfg.get("object_height_m", 2.2))
		return n.global_position + Vector3.UP * h
	return (s["pos"] as Vector3) + Vector3.UP * float(cfg.get("rally_height_m", 2.4))


func _draw() -> void:
	var u := get_viewport_rect().size.y / 720.0
	var font := UiTheme.number_font()
	for d: Dictionary in _draws:
		var col: Color = d["color"]
		var a := float(d["alpha"])
		var p: Vector2 = d["screen"]
		var r := float(cfg.get("glyph_px", 15.0)) * u * float(d["pop"])
		var dark := Color(0.04, 0.04, 0.06, 0.9 * a)
		if bool(d["off"]):
			var ring := float(cfg.get("edge_radius_px", 24.0)) * u
			draw_circle(p, ring, Color(0.0, 0.0, 0.0, 0.55 * a))
			draw_arc(p, ring, 0.0, TAU, 40, Color(col, a), 3.0 * u, true)
			var fwd := Vector2.from_angle(float(d["angle"]))
			var tip := p + fwd * (ring + 14.0 * u)
			var tri := PackedVector2Array([tip, tip + Vector2.from_angle(float(d["angle"]) + 2.5) * 17.0 * u,
				tip + Vector2.from_angle(float(d["angle"]) - 2.5) * 17.0 * u])
			draw_polyline(tri + PackedVector2Array([tip]), dark, 4.0 * u, true)
			draw_colored_polygon(tri, Color(col, a))
			if str(d["kind"]) == "enemy":
				_brackets(Rect2(p - Vector2.ONE * ring * 0.5, Vector2.ONE * ring), col, a, u)
			else:
				_glyph(str(d["kind"]), p, ring * 0.55, col, a, u)
			continue
		if d.has("feet"):
			var feet: Vector2 = d["feet"]
			var h := maxf(feet.y - p.y - r * 1.6, 12.0 * u)
			var w := h * float(cfg.get("bracket_aspect", 0.8))
			_brackets(Rect2(Vector2(feet.x - w * 0.5, feet.y - h), Vector2(w, h)), col, a, u)
		if str(d["kind"]) == "rally" and d.has("ground"):
			var g: Vector2 = d["ground"]
			draw_line(g, p, dark, 6.0 * u, true)   # hampe : le fanion est planté sur le point visé
			draw_line(g, p, Color(col, a), 3.0 * u, true)
		draw_circle(p, r * 1.55, Color(0.0, 0.0, 0.0, 0.42 * a))   # halo sombre : lu sur le ciel clair comme sur la nuit
		_glyph(str(d["kind"]), p, r, col, a, u)
		if font != null:
			# Qui l'a posé (J1 à J4) et à quelle distance : la couleur seule ne suffit pas (J1 et J3 proches de nuit)
			var txt := tr("hud.signal.who") % int(d["slot"])
			if float(d["dist"]) >= float(cfg.get("show_distance_from_m", 8.0)):
				txt = tr("hud.signal.label") % [int(d["slot"]), int(round(float(d["dist"])))]
			var fs := int(round(float(cfg.get("distance_font_px", 17.0)) * u))
			var at := p + Vector2(r * 1.7, fs * 0.35)   # à droite du pictogramme : jamais sur la cible
			draw_string_outline(font, at, txt, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, int(round(6.0 * u)), dark)
			draw_string(font, at, txt, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(col, a))


## Cadre en quatre coins (ennemi marqué), trait sombre dessous.
func _brackets(box: Rect2, col: Color, a: float, u: float) -> void:
	var arm := minf(box.size.x, box.size.y) * 0.3
	var dark := Color(0.04, 0.04, 0.06, 0.85 * a)
	for c: Vector2 in [Vector2(0, 0), Vector2(1, 0), Vector2(1, 1), Vector2(0, 1)]:
		var corner := box.position + box.size * c
		var sx := 1.0 if c.x == 0.0 else -1.0
		var sy := 1.0 if c.y == 0.0 else -1.0
		var pts := PackedVector2Array([corner + Vector2(0, sy * arm), corner, corner + Vector2(sx * arm, 0)])
		draw_polyline(pts, dark, 6.5 * u, true)
		draw_polyline(pts, Color(col, a), 3.0 * u, true)


## Pictogramme d'un genre de signal, centré en `p`, de rayon `r` : pointe vers le bas, asymétrique (ennemi), losange
## évidé (objet), fanion (ralliement). Forme pleine, contour sombre (relecture DA du curseur, 2026-12-02).
func _glyph(kind: String, p: Vector2, r: float, col: Color, a: float, u: float) -> void:
	var fill := Color(col, a)
	var dark := Color(0.04, 0.04, 0.06, 0.9 * a)
	var pts: PackedVector2Array
	match kind:
		"enemy":
			pts = PackedVector2Array([p + Vector2(0.0, r * 1.25), p + Vector2(-r, -r * 0.75), p + Vector2(-r * 0.15, -r * 0.35),
				p + Vector2(r * 0.85, -r * 0.95)])
		"object":
			pts = PackedVector2Array([p + Vector2(0.0, -r * 1.15), p + Vector2(r, 0.0), p + Vector2(0.0, r * 1.15),
				p + Vector2(-r, 0.0)])
		_:
			pts = PackedVector2Array([p + Vector2(-r * 0.55, -r * 1.1), p + Vector2(r * 1.05, -r * 0.55),
				p + Vector2(-r * 0.55, r * 0.05)])
	if kind == "rally":
		# hampe du fanion, aussi dans la pastille du bord (sinon il se lit comme un bouton « lecture »)
		var top := p + Vector2(-r * 0.55, -r * 1.1)
		var foot := p + Vector2(-r * 0.55, r * 1.25)
		draw_line(top, foot, dark, maxf(5.0 * u, 3.0), true)
		draw_line(top, foot, fill, maxf(2.0 * u, 1.5), true)
	draw_polyline(pts + PackedVector2Array([pts[0]]), dark, maxf(5.0 * u, 3.0), true)   # contour sombre ≈ 2,5 px
	draw_colored_polygon(pts, fill)
	if kind == "object":
		var inner := PackedVector2Array()
		for q in pts:
			inner.append(p + (q - p) * 0.42)
		draw_colored_polygon(inner, dark)


## Cibles possibles à l'écran : ennemis vivants et objets devant la caméra, avec leur position à l'écran et leur
## distance.
func _candidates(cam: Camera3D, size: Vector2) -> Array:
	var out: Array = []
	var seen := {}
	for kind in ["enemy", "object"]:
		for g in (ENEMY_GROUPS if kind == "enemy" else OBJECT_GROUPS):
			for n in get_tree().get_nodes_in_group(g):
				var n3 := n as Node3D
				if n3 == null or seen.has(n3) or not n3.is_inside_tree() or _dead(n3) or not n3.visible:
					continue
				seen[n3] = true
				var at := _anchor({"node": n3, "pos": n3.global_position})
				var mid := n3.global_position.lerp(at, 0.5)   # milieu du corps : on vise l'ennemi, pas sa barre
				if cam.is_position_behind(mid):
					continue
				var sp := cam.unproject_position(mid)
				if HudModel.is_offscreen(sp, size, false):
					continue
				out.append({"kind": kind, "screen": sp, "dist": cam.global_position.distance_to(mid), "node": n3})
	return out


## Point du sol visé par le centre de l'écran : décor touché (couche 1), sinon plan des pieds du héros.
func _ground(hero: Node3D, from: Vector3, dir: Vector3) -> Vector3:
	var max_range := float(cfg.get("max_range_m", 45.0))
	var q := PhysicsRayQueryParameters3D.create(from, from + dir * max_range, 1, [(hero as CollisionObject3D).get_rid()] \
		if hero is CollisionObject3D else [])
	var hit := hero.get_world_3d().direct_space_state.intersect_ray(q)
	if not hit.is_empty():
		return hit["position"]
	return Rules.ground_on_plane(from, dir, hero.global_position.y, max_range)


func _local_hero() -> Node3D:
	var h: Node3D = Feedback.local_hero_near(self)
	return h if h != null and h.is_inside_tree() else null


static func _slot_of(hero: Node) -> int:
	var s: Variant = hero.get("slot")
	return int(s) if s != null and int(s) > 0 else 1


static func _dead(n: Variant) -> bool:
	if not is_instance_valid(n):
		return true
	for key in ["is_dead", "_dead", "_collected"]:
		var v: Variant = (n as Object).get(key)
		if v != null and v is bool and bool(v):
			return true
	return false
