extends StaticBody3D
## Mannequin d'entraînement du hub : encaisse tout via Combat.apply, ne meurt jamais, affiche dernier coup et DPS glissant.

const LaunchModel := preload("res://src/core/launch_model.gd")
const WINDOW := 5.0
signal struck(packet: RefCounted)

var _events: Array = []
var _label: Label3D
var _last := 0
var _last_move := ""
var _flash := 0.0
var _target_material: StandardMaterial3D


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
	_label.position.y = 2.6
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


func _refresh() -> void:
	var detail := "  ·  " + _last_move if not _last_move.is_empty() else ""
	_label.text = "MANNEQUIN\nDernier coup : %d%s\nDPS (%d s) : %.0f" % [_last, detail, int(WINDOW), dps()]


func _move_name(packet: RefCounted) -> String:
	if packet.recall_charged:
		return "Percée de rappel" if packet.tag == "dash_attack" else "Tranche de rappel"
	match packet.combo_link:
		"dash": return "Reprise de percée"
		"plunge": return "Finisher de plongée"
		"charge": return tr("move.charge_finisher")
	match packet.tag:
		"finisher": return "Finisher"
		"dash_attack": return "Percée"
		"plunge": return "Plongée"
		"blade": return "Lame boomerang"
		"remparts": return "Remparts"
		"remparts_charges": return "Remparts chargés"
		"breche_belier": return "Bélier"
		"citadelle": return "Séisme de Faille"
		"braise": return "Sceau de braise"
		"detonation_braise": return "Détonation"
		"flammeche": return tr("move.flammeche")
		"tesson": return tr("move.tesson")
		"couronne": return tr("move.couronne")
		"retour_marque": return "Retour sur cible marquée"
		"appui": return "Appui de l’ultime"
		"echo": return "Écho retardé"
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
