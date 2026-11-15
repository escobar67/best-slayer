extends Area3D
## Point d'intérêt d'un événement (GDD Événements aléatoires, R2, R3) : Autel du Pacte, Marchand Louche. Posé par
## l'EventDirector. Colonne de lumière dorée visible de loin (or = récompense, art bible), invite « [F] … » au
## contact. Affichage et entrée seulement : la décision appartient au directeur, qui valide côté serveur.

## Directeur qui a posé le point d'intérêt (seul à décider).
var director: Node
## Nom affiché au-dessus du point d'intérêt.
var title := "Autel du Pacte"
## Méthode du directeur qui renvoie l'invite pour le héros présent (coût, ou raison du refus).
var prompt_method := "altar_prompt"
## Méthode du directeur appelée avec le héros quand il appuie sur Interagir.
var interact_method := "request_pact"
## Couleur de la colonne et du nom (or = récompense ; violet = Faille).
var accent := Color("#ffc93c")
## Bloc de pierre au pied de la colonne (autel, étal) ; la Faille n'en a pas.
var pedestal := true

var _label: Label3D
var _hero: Node3D


func _ready() -> void:
	add_to_group("event_poi")
	collision_layer = 0
	collision_mask = 2   # le héros
	monitoring = true
	var shape := CollisionShape3D.new()
	var s := CylinderShape3D.new()
	s.radius = 2.2
	s.height = 3.0
	shape.shape = s
	shape.position.y = 1.5
	add_child(shape)
	var gold := accent
	var stone := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = Vector3(1.4, 1.0, 1.0)
	stone.mesh = box
	stone.position.y = 0.5
	var stone_mat := StandardMaterial3D.new()
	stone_mat.albedo_color = Color(0.16, 0.15, 0.17)
	stone_mat.roughness = 0.9
	stone.material_override = stone_mat
	stone.visible = pedestal
	add_child(stone)
	var column := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = 0.35
	cyl.bottom_radius = 0.55
	cyl.height = 14.0
	column.mesh = cyl
	column.position.y = 7.0
	var light_mat := StandardMaterial3D.new()
	light_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	light_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	light_mat.albedo_color = Color(gold, 0.28)
	light_mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	column.material_override = light_mat
	column.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(column)
	_label = Label3D.new()
	_label.position.y = 2.4
	_label.font_size = 52
	_label.outline_size = 14
	_label.modulate = gold
	_label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	_label.no_depth_test = true
	add_child(_label)
	body_entered.connect(func(b: Node3D) -> void: _set_hero(b, true))
	body_exited.connect(func(b: Node3D) -> void: _set_hero(b, false))
	refresh_prompt()


## Héros local à portée (null sinon).
func hero_inside() -> Node3D:
	return _hero if is_instance_valid(_hero) else null


## Recalcule l'invite (coût du prochain pacte ou raison du refus) pour le héros à portée.
func refresh_prompt() -> void:
	if _label == null:
		return
	var shown := tr(title)
	if hero_inside() == null or director == null:
		_label.text = shown
		return
	var text := str(director.call(prompt_method, _hero))
	_label.text = "%s\n%s" % [shown, text]


func _set_hero(body: Node3D, inside: bool) -> void:
	if not body.is_in_group("player"):
		return
	_hero = body if inside else null
	refresh_prompt()


func _unhandled_input(event: InputEvent) -> void:
	if hero_inside() == null or director == null or get_tree().paused:
		return
	if event.is_action_pressed("interact"):
		get_viewport().set_input_as_handled()
		director.call(interact_method, _hero)
		refresh_prompt()
