extends StaticBody3D
## Mannequin d'entraînement du hub : encaisse tout via Combat.apply, ne meurt jamais, affiche dernier coup et DPS glissant.

const LaunchModel := preload("res://src/core/launch_model.gd")
const Station := preload("res://src/levels/hub/hub_station.gd")
## Hauteur de l'ancre du texte au-dessus du sol.
const LABEL_HEIGHT := 2.6
## Écart minimal (px à 1080p) entre le texte du mannequin et le nom d'une station (audit AAA 2026-12-09 constat 18).
const LABEL_GAP_PX := 10.0
const WINDOW := 5.0
signal struck(packet: RefCounted)

var _events: Array = []
var _label: Label3D
var _last := 0
var _last_move := ""
var _flash := 0.0
var _target_material: StandardMaterial3D
## Stations du hub (lues une fois) et rectangles de leurs noms à l'écran, réutilisés à chaque image.
var _stations: Array[Node] = []
var _station_rects: Array = []


func _ready() -> void:
	collision_layer = 4
	collision_mask = 0
	add_to_group("training_dummy")
	var shape := CollisionShape3D.new()
	var cap := CapsuleShape3D.new()
	cap.radius = 0.5
	cap.height = 1.9
	shape.shape = cap
	shape.position.y = 0.95
	add_child(shape)
	_build_visual()
	_label = Label3D.new()
	_label.position.y = LABEL_HEIGHT
	process_priority = 10   # après les stations : leurs noms sont déjà placés quand on s'écarte d'eux
	_label.font_size = 64   # audit 2026-12-04 point 20 : 48 trop petit à distance de caméra
	_label.outline_size = 12
	_label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	_label.no_depth_test = true
	add_child(_label)
	_refresh()


func combat_profile() -> Dictionary:
	return {"armor": 0.0, "resist": {}, "invulnerable": false, "dead": false, "team": "enemy"}


func damage_number_anchor() -> Vector3:
	return global_position + Vector3(0.0, 3.4, 0.0)


func on_damage(final: int, packet: RefCounted) -> void:
	_last = final
	_last_move = _move_name(packet)
	_events.append([_now(), float(final)])
	_flash = 0.12
	_refresh()
	struck.emit(packet)


func dps() -> float:
	return LaunchModel.rolling_dps(_events, _now(), WINDOW)


func _now() -> float:
	return Time.get_ticks_msec() / 1000.0


func _process(delta: float) -> void:
	var now := _now()
	_events = _events.filter(func(e: Array) -> bool: return now - float(e[0]) <= WINDOW)
	_flash = maxf(_flash - delta, 0.0)
	_target_material.albedo_color = Color(1.0, 0.91, 0.62) if _flash > 0.0 else Color(0.75, 0.53, 0.27)
	_refresh()
	_clear_station_labels()


## Audit AAA 2026-12-09 constat 18 : le texte du mannequin écrivait par-dessus le nom du guide de combat. On le monte
## à l'écran (même profondeur) juste assez pour passer au-dessus des noms de station qu'il touche.
func _clear_station_labels() -> void:
	_label.position = Vector3(0.0, LABEL_HEIGHT, 0.0)
	var cam := get_viewport().get_camera_3d() if is_inside_tree() else null
	if cam == null or cam.is_position_behind(_label.global_position):
		return
	if _stations.is_empty():
		_stations = get_tree().get_nodes_in_group("hub_station")   # une fois : les stations ne changent pas
	_station_rects.resize(_stations.size())
	for i in _stations.size():
		var st: Node = _stations[i]
		_station_rects[i] = st.label_rect_on_screen() if is_instance_valid(st) else Rect2()
	var view_h := get_viewport().get_visible_rect().size.y
	var rect := Station.label_screen_rect(_label, cam)
	var lift := Station.lift_to_clear(rect, _station_rects, LABEL_GAP_PX * view_h / 1080.0)
	if lift <= 0.0:
		return
	var depth := -(cam.global_transform.affine_inverse() * _label.global_position).z
	_label.global_position = cam.project_position(rect.get_center() - Vector2(0.0, lift), depth)


func _refresh() -> void:
	var detail := "  ·  " + _last_move if not _last_move.is_empty() else ""
	_label.text = tr("MANNEQUIN\nDernier coup : %d%s\nDPS (%d s) : %.0f") % [_last, detail, int(WINDOW), dps()]


func _move_name(packet: RefCounted) -> String:
	if packet.recall_charged:
		return tr("Percée de rappel") if packet.tag == "dash_attack" else tr("Tranche de rappel")
	match packet.combo_link:
		"dash": return tr("Reprise de percée")
		"plunge": return tr("Finisher de plongée")
		"charge": return tr("move.charge_finisher")
	match packet.tag:
		"finisher": return tr("Finisher")
		"dash_attack": return tr("Percée")
		"plunge": return tr("Plongée")
		"blade": return tr("Lame boomerang")
		"remparts": return tr("Remparts")
		"remparts_charges": return tr("Remparts chargés")
		"breche_belier": return tr("Bélier")
		"citadelle": return tr("Séisme de Faille")
		"braise": return tr("Sceau de braise")
		"detonation_braise": return tr("Détonation")
		"flammeche": return tr("move.flammeche")
		"tesson": return tr("move.tesson")
		"couronne": return tr("move.couronne")
		"retour_marque": return tr("Retour sur cible marquée")
		"appui": return tr("Appui de l’ultime")
		"echo": return tr("Écho retardé")
		"lame_montante": return tr("move.lame_montante")
		"estoc_charge": return tr("move.estoc_charge")
		"moulinet": return tr("move.moulinet")
		"faille_ligne": return tr("move.faille_ligne")
		"poussee": return tr("move.poussee")
		"eventail": return tr("move.eventail")
		"envol_braise": return tr("move.envol_braise")
		"pique": return tr("move.pique")
		"elan": return tr("move.elan")
		"elan_echo": return tr("move.elan_echo")
		"talon_echo": return tr("move.talon_echo")
	return ""


func _build_visual() -> void:
	var wood := StandardMaterial3D.new()
	wood.albedo_color = Color(0.28, 0.16, 0.09)
	wood.roughness = 0.92
	var iron := StandardMaterial3D.new()
	iron.albedo_color = Color(0.16, 0.18, 0.20)
	iron.metallic = 0.45
	_target_material = StandardMaterial3D.new()
	_target_material.albedo_color = Color(0.75, 0.53, 0.27)
	_target_material.roughness = 0.68
	_disc(0.53, 0.16, Vector3(0, 0.08, 0), iron)
	_disc(0.11, 1.35, Vector3(0, 0.76, 0), wood)
	_disc(0.20, 0.36, Vector3(0, 1.75, 0), wood)
	_disc(0.49, 0.20, Vector3(0, 1.12, 0), wood, PI * 0.5)
	_disc(0.38, 0.05, Vector3(0, 1.12, 0.12), iron, PI * 0.5)
	_disc(0.29, 0.04, Vector3(0, 1.12, 0.15), _target_material, PI * 0.5)
	_disc(0.13, 0.04, Vector3(0, 1.12, 0.18), iron, PI * 0.5)
	_disc(0.29, 0.04, Vector3(0, 1.12, -0.15), _target_material, PI * 0.5)


func _disc(radius: float, height: float, at: Vector3, material: Material, pitch := 0.0) -> void:
	var mesh := CylinderMesh.new()
	mesh.top_radius = radius
	mesh.bottom_radius = radius
	mesh.height = height
	mesh.radial_segments = 12
	var part := MeshInstance3D.new()
	part.mesh = mesh
	part.position = at
	part.rotation.x = pitch
	part.material_override = material
	add_child(part)
