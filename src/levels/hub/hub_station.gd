extends Area3D
## Station du hub : zone d'interaction avec invite « [F] … ». Émet `used` quand le héros interagit à portée.

signal used(station_id: String)

var station_id := ""
var title := ""
var radius := 2.2
var color := Color(1.0, 0.7, 0.25)
var _label: Label3D
var _inside := false


func _ready() -> void:
	collision_layer = 0
	collision_mask = 2   # le héros
	monitoring = true
	var shape := CollisionShape3D.new()
	var s := CylinderShape3D.new()
	s.radius = radius
	s.height = 3.0
	shape.shape = s
	shape.position.y = 1.5
	add_child(shape)
	var post := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = Vector3(1.2, 1.4, 1.2)
	post.mesh = box
	post.position.y = 0.7
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color.darkened(0.55)
	mat.emission_enabled = true
	mat.emission = color
	mat.emission_energy_multiplier = 0.6
	post.material_override = mat
	add_child(post)
	_label = Label3D.new()
	_label.text = title
	_label.position.y = 2.2
	_label.font_size = 56
	_label.outline_size = 14
	_label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	_label.no_depth_test = true
	add_child(_label)
	body_entered.connect(func(b: Node3D) -> void: _set_inside(b, true))
	body_exited.connect(func(b: Node3D) -> void: _set_inside(b, false))


func _set_inside(body: Node3D, value: bool) -> void:
	if body.is_in_group("player"):
		_inside = value
		_label.text = ("[%s]  %s" % [Settings.binding_label("interact", "kb"), title]) if value else title


func is_hero_inside() -> bool:
	return _inside


func _unhandled_input(event: InputEvent) -> void:
	if _inside and event.is_action_pressed("interact") and not get_tree().paused:
		used.emit(station_id)
		get_viewport().set_input_as_handled()
