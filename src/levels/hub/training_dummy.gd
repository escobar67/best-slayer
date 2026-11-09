extends StaticBody3D
## Mannequin d'entraînement du hub : encaisse tout via Combat.apply, ne meurt jamais, affiche dernier coup et DPS glissant.

const LaunchModel := preload("res://src/core/launch_model.gd")
const WINDOW := 5.0

var _events: Array = []
var _label: Label3D
var _last := 0
var _flash := 0.0
var _mesh: MeshInstance3D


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
	_mesh = MeshInstance3D.new()
	var m := CapsuleMesh.new()
	m.radius = 0.5
	m.height = 1.9
	_mesh.mesh = m
	_mesh.position.y = 0.95
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.75, 0.55, 0.3)
	_mesh.material_override = mat
	add_child(_mesh)
	_label = Label3D.new()
	_label.position.y = 2.6
	_label.font_size = 48
	_label.outline_size = 12
	_label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	_label.no_depth_test = true
	add_child(_label)
	_refresh()


func combat_profile() -> Dictionary:
	return {"armor": 0.0, "resist": {}, "invulnerable": false, "dead": false, "team": "enemy"}


func damage_number_anchor() -> Vector3:
	return global_position + Vector3(0.0, 3.4, 0.0)


func on_damage(final: int, _packet: RefCounted) -> void:
	_last = final
	_events.append([_now(), float(final)])
	_flash = 0.12
	_refresh()


func dps() -> float:
	return LaunchModel.rolling_dps(_events, _now(), WINDOW)


func _now() -> float:
	return Time.get_ticks_msec() / 1000.0


func _process(delta: float) -> void:
	var now := _now()
	_events = _events.filter(func(e: Array) -> bool: return now - float(e[0]) <= WINDOW)
	_flash = maxf(_flash - delta, 0.0)
	(_mesh.material_override as StandardMaterial3D).albedo_color = Color(1, 0.9, 0.6) if _flash > 0.0 else Color(0.75, 0.55, 0.3)
	_refresh()


func _refresh() -> void:
	_label.text = "MANNEQUIN\nDernier coup : %d\nDPS (%d s) : %.0f" % [_last, int(WINDOW), dps()]
