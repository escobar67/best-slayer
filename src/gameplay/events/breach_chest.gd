extends Area3D
## Coffre de la Faille Instable (GDD Événements aléatoires, R2, F3) : posé par l'EventDirector à l'ouverture de la
## Faille, il s'ouvre au simple contact d'un héros (pas de touche : on rafle en courant, 25 s chrono). La décision et
## les gains appartiennent au directeur (`open_chest`, serveur). Visuel : coffret de bois sombre cerclé de fer, dont
## l'or déborde (or = récompense, art bible), posé sur un éclat violet de Faille qui pulse ; il flotte un peu.
##
##   var chest := BreachChest.new(); chest.director = events; chest.position = pos; arena.add_child(chest)

const GameData := preload("res://src/core/game_data.gd")
const GOLD := Color("#ffc93c")
const WOOD := Color(0.2, 0.14, 0.1)
const IRON := Color(0.22, 0.22, 0.25)

## Directeur qui a posé le coffre (seul à décider).
var director: Node

var _body: Node3D


func _ready() -> void:
	add_to_group("breach_chest")
	collision_layer = 0
	collision_mask = 2   # le héros
	monitoring = true
	var shape := CollisionShape3D.new()
	var s := CylinderShape3D.new()
	s.radius = 1.1
	s.height = 2.4
	shape.shape = s
	shape.position.y = 1.0
	add_child(shape)
	_build()
	body_entered.connect(_on_body)


func _on_body(body: Node3D) -> void:
	if director != null and body.is_in_group("player"):
		director.call("open_chest", self, body)


func _build() -> void:
	var rift: Dictionary = GameData.get_domain("arena_waves").get("rift", {})
	var tint := Color(str(rift.get("color", "#a45cff")))
	# Éclat de Faille au sol : disque violet additif qui pulse (lisible de loin, sans tacher l'arène)
	var shard := MeshInstance3D.new()
	var disc := QuadMesh.new()
	disc.size = Vector2(1.6, 1.6)
	disc.orientation = PlaneMesh.FACE_Y
	shard.mesh = disc
	shard.position.y = 0.03
	var glow := GradientTexture2D.new()
	glow.fill = GradientTexture2D.FILL_RADIAL
	glow.fill_from = Vector2(0.5, 0.5)
	glow.fill_to = Vector2(0.5, 0.0)
	var grad := Gradient.new()
	grad.set_color(0, Color(tint, 0.9))
	grad.set_color(1, Color(tint, 0.0))
	glow.gradient = grad
	var shard_mat := StandardMaterial3D.new()
	shard_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	shard_mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	shard_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	shard_mat.albedo_texture = glow
	shard.material_override = shard_mat
	shard.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(shard)
	var pulse := shard.create_tween().set_loops()
	pulse.tween_property(shard, "scale", Vector3(1.25, 1.0, 1.25), 0.7).from(Vector3.ONE)
	pulse.tween_property(shard, "scale", Vector3.ONE, 0.7)
	# Coffret qui flotte au-dessus de l'éclat
	_body = Node3D.new()
	_body.position.y = 0.45
	add_child(_body)
	_box(Vector3(0.8, 0.42, 0.5), Vector3(0.0, 0.21, 0.0), WOOD, 0.0)
	for x: float in [-0.3, 0.3]:
		_box(Vector3(0.06, 0.44, 0.52), Vector3(x, 0.21, 0.0), IRON, 0.6)   # cerclages
	var lid := _box(Vector3(0.8, 0.12, 0.5), Vector3(0.0, 0.5, -0.2), WOOD, 0.0)
	lid.rotation_degrees.x = -55.0
	var gold := _box(Vector3(0.7, 0.08, 0.4), Vector3(0.0, 0.44, 0.0), GOLD, 0.8)
	var gold_mat := gold.material_override as StandardMaterial3D
	gold_mat.emission_enabled = true
	gold_mat.emission = GOLD
	gold_mat.emission_energy_multiplier = 1.8
	gold_mat.roughness = 0.3
	var light := OmniLight3D.new()
	light.light_color = GOLD
	light.light_energy = 1.2
	light.omni_range = 2.5
	light.position.y = 0.8
	light.shadow_enabled = false
	_body.add_child(light)
	var bob := _body.create_tween().set_loops()
	bob.set_trans(Tween.TRANS_SINE)
	bob.tween_property(_body, "position:y", 0.6, 0.9).from(0.45)
	bob.tween_property(_body, "position:y", 0.45, 0.9)
	var spin := _body.create_tween().set_loops()
	spin.tween_property(_body, "rotation:y", TAU, 5.0).from(0.0)


func _box(size: Vector3, pos: Vector3, color: Color, metallic: float) -> MeshInstance3D:
	var mesh := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	mesh.mesh = box
	mesh.position = pos
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.metallic = metallic
	mat.roughness = 0.8 if metallic < 0.5 else 0.5
	mesh.material_override = mat
	_body.add_child(mesh)
	return mesh
