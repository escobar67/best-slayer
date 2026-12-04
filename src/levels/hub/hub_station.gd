extends Area3D
## Station du hub : zone d'interaction avec invite « [F] … ». Émet `used` quand le héros interagit à portée.

signal used(station_id: String)

const GameData := preload("res://src/core/game_data.gd")
## Hauteur du nom de la station au-dessus du sol.
const LABEL_HEIGHT := 2.2
## Marge par défaut (px à 1080p) si `hud.json > hub_station_label` manque (jamais utilisée avec les données du jeu).
const DEFAULT_LABEL_MARGIN_PX := 24.0

var station_id := ""
var title := ""
var radius := 2.2
var color := Color(1.0, 0.7, 0.25)
## Vrai : borne lumineuse (cube) au centre. Faux : le décor fournit le meuble de la station, on ne pose qu'un
## cercle discret au sol pour montrer la zone d'interaction (hub refait le 2026-11-15).
var show_post := true
var _label: Label3D
var _inside := false
var _label_margin_px := DEFAULT_LABEL_MARGIN_PX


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
	if show_post:
		add_child(_post())
	else:
		add_child(_ground_ring())
	_label = Label3D.new()
	_label.text = title
	_label.position.y = LABEL_HEIGHT
	_label.font_size = 56
	_label.outline_size = 14
	_label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	_label.no_depth_test = true
	add_child(_label)
	var cfg: Dictionary = GameData.get_domain("hud").get("hub_station_label", {})
	_label_margin_px = float(cfg.get("margin_px", DEFAULT_LABEL_MARGIN_PX))
	body_entered.connect(func(b: Node3D) -> void: _set_inside(b, true))
	body_exited.connect(func(b: Node3D) -> void: _set_inside(b, false))


## Borne lumineuse de la station (cube à la couleur de la station).
func _post() -> MeshInstance3D:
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
	return post


## Cercle au sol à la couleur de la station (zone d'interaction), à peine plus petit que la zone réelle.
func _ground_ring() -> MeshInstance3D:
	var ring := MeshInstance3D.new()
	ring.name = "Cercle"
	var torus := TorusMesh.new()
	torus.inner_radius = radius * 0.62
	torus.outer_radius = radius * 0.66
	torus.rings = 48
	torus.ring_segments = 4
	ring.mesh = torus
	ring.scale = Vector3(1.0, 0.15, 1.0)
	ring.position.y = 0.02
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.albedo_color = Color(color, 0.55)
	ring.material_override = mat
	ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return ring


func _process(_delta: float) -> void:
	keep_label_on_screen()


## Audit point 61 : garde le nom entièrement à l'écran. Le nom est ancré au-dessus de la station ; si son rectangle
## projeté sort de la zone visible (moins la marge), il est glissé vers l'intérieur à la même profondeur, sans changer
## sa taille. Station hors champ (ancre hors de l'image ou derrière la caméra) : le nom reste à son ancre.
func keep_label_on_screen() -> void:
	if _label == null:
		return
	_label.position = Vector3(0.0, LABEL_HEIGHT, 0.0)
	var cam := get_viewport().get_camera_3d()
	if cam == null:
		return
	var anchor := _label.global_position
	if cam.is_position_behind(anchor):
		return
	var view := get_viewport().get_visible_rect()
	var center := cam.unproject_position(anchor)
	if not view.has_point(center):
		return   # station hors champ : son nom n'a pas à être ramené à l'écran
	var box := _label.get_aabb()
	var right := cam.global_basis.x * box.size.x * 0.5
	var up := cam.global_basis.y * box.size.y * 0.5
	var half := Vector2(absf(cam.unproject_position(anchor + right).x - center.x),
		absf(cam.unproject_position(anchor + up).y - center.y))
	var margin := _label_margin_px * view.size.y / 1080.0
	var target := clamp_label_center(center, half, view, margin)
	if target.is_equal_approx(center):
		return
	var depth := -(cam.global_transform.affine_inverse() * anchor).z
	_label.global_position = cam.project_position(target, depth)


## Calcul pur (testable) : centre d'un rectangle de demi-taille `half` déplacé au plus court pour tenir dans `view`
## à `margin` pixels des bords. Plus large que la zone utile : centré sur cet axe.
static func clamp_label_center(center: Vector2, half: Vector2, view: Rect2, margin: float) -> Vector2:
	var lo := view.position + half + Vector2(margin, margin)
	var hi := view.end - half - Vector2(margin, margin)
	var mid := view.get_center()
	return Vector2(clampf(center.x, lo.x, hi.x) if lo.x <= hi.x else mid.x,
		clampf(center.y, lo.y, hi.y) if lo.y <= hi.y else mid.y)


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
