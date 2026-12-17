extends Area3D
## Station du hub : zone d'interaction avec invite « [F] … ». Émet `used` quand le héros interagit à portée.

const UI_FONTS := preload("res://src/core/ui_fonts.gd")
signal used(station_id: String)

const GameData := preload("res://src/core/game_data.gd")
const LIGHT_POOL_SHADER := preload("res://assets/shaders/fx_light_pool.gdshader")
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
	add_to_group("hub_station")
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
		add_child(_ground_glow())
	_label = Label3D.new()
	_label.text = title
	_label.position.y = LABEL_HEIGHT
	_label.font_size = 56
	# Libellé sobre (refonte de l'interface du 2026-12-14) : Source Sans demi-gras espacé, contour fin et sombre
	_label.font = UI_FONTS.tech()
	_label.outline_size = 8
	_label.outline_modulate = Color(0.0, 0.0, 0.0, 0.7)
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


## Lueur au sol à la couleur de la station (zone d'interaction) : une flaque de lumière douce, sans bord (2026-12-10,
## Juan David : plus aucun cercle plat au sol). Une vraie lumière (OmniLight3D) teinte aussi le sol et le héros qui
## s'approche ; la flaque dessinée (`fx_light_pool.gdshader`) la rend lisible même en qualité basse.
func _ground_glow() -> Node3D:
	var root := Node3D.new()
	root.name = "Lueur"
	var pool := MeshInstance3D.new()
	var quad := QuadMesh.new()
	quad.orientation = PlaneMesh.FACE_Y
	quad.size = Vector2.ONE * radius * 2.4
	pool.mesh = quad
	pool.position.y = 0.03
	var mat := ShaderMaterial.new()
	mat.shader = LIGHT_POOL_SHADER
	mat.set_shader_parameter("color", Color(color, 0.85))
	mat.set_shader_parameter("energy", 1.1)
	pool.material_override = mat
	pool.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	root.add_child(pool)
	var lamp := OmniLight3D.new()
	lamp.light_color = color
	lamp.light_energy = 1.2
	lamp.omni_range = radius * 1.6
	lamp.omni_attenuation = 1.6
	lamp.position.y = 1.1
	root.add_child(lamp)
	return root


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
		_label.visible = false
		return
	var view := get_viewport().get_visible_rect()
	var center := cam.unproject_position(anchor)
	# Audit AAA 2026-12-09 constat 18 : station hors champ, son nom est masqué (avant : un bout coupé au bord, « T »).
	_label.visible = view.has_point(center)
	if not _label.visible:
		return
	var half := label_screen_rect(_label, cam).size * 0.5
	var margin := _label_margin_px * view.size.y / 1080.0
	var target := clamp_label_center(center, half, view, margin)
	if target.is_equal_approx(center):
		return
	var depth := -(cam.global_transform.affine_inverse() * anchor).z
	_label.global_position = cam.project_position(target, depth)


## Rectangle à l'écran (pixels) du nom de la station ; vide quand il est masqué. Sert au mannequin pour ne pas
## écrire par-dessus (audit AAA 2026-12-09 constat 18).
func label_rect_on_screen() -> Rect2:
	var cam := get_viewport().get_camera_3d()
	if _label == null or cam == null or not _label.visible:
		return Rect2()
	return label_screen_rect(_label, cam)


## Rectangle à l'écran (pixels) d'un Label3D en panneau face caméra : centre projeté, demi-taille tirée de son AABB.
static func label_screen_rect(label: Label3D, cam: Camera3D) -> Rect2:
	var anchor := label.global_position
	var center := cam.unproject_position(anchor)
	var box := label.get_aabb()
	var right := cam.global_basis.x * box.size.x * 0.5
	var up := cam.global_basis.y * box.size.y * 0.5
	var half := Vector2(absf(cam.unproject_position(anchor + right).x - center.x),
		absf(cam.unproject_position(anchor + up).y - center.y))
	return Rect2(center - half, half * 2.0)


## Calcul pur (testable) : de combien de pixels monter `rect` pour qu'il ne touche aucun rectangle de `others`
## (écart `gap`). Les obstacles sont traités du plus bas au plus haut ; 0 quand rien ne se chevauche.
static func lift_to_clear(rect: Rect2, others: Array, gap: float) -> float:
	var sorted := others.filter(func(o: Rect2) -> bool: return o.has_area())
	sorted.sort_custom(func(a: Rect2, b: Rect2) -> bool: return a.end.y > b.end.y)
	var lift := 0.0
	for o: Rect2 in sorted:
		var moved := Rect2(rect.position - Vector2(0.0, lift), rect.size)
		if moved.grow(gap * 0.5).intersects(o.grow(gap * 0.5)):
			lift = rect.end.y - o.position.y + gap
	return lift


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
