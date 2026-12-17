extends Area3D
## Point d'intérêt d'un événement (GDD Événements aléatoires, R2, R3) : Autel du Pacte, Marchand Louche. Posé par
## l'EventDirector. Colonne de lumière dorée visible de loin (or = récompense, art bible), invite « [F] … » au
## contact. Affichage et entrée seulement : la décision appartient au directeur, qui valide côté serveur.
##
## Plusieurs héros (plan multijoueur E06b ; GDD Événements, règle 7 et R-F5) : le point d'intérêt retient TOUS les héros
## présents. Interagir n'est plus lu au clavier : c'est le bit `InputFrame.INTERACT` de la trame d'un héros présent qui
## déclenche, pour CE héros (donc son emplacement). Lu après les héros, au même tick (`PHYSICS_PRIORITY`), une seule fois
## par trame, par emplacement croissant : deux appuis au même tick sur la Faille → le plus petit emplacement l'ouvre
## (déterministe, quel que soit l'ordre d'arrivée dans la zone). L'invite affichée est celle du héros local.

const UI_FONTS := preload("res://src/core/ui_fonts.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
## Après les héros (priorité 0) : la trame lue est celle du tick en cours, quel que soit l'ordre des nœuds.
const PHYSICS_PRIORITY := 10
const BEACON_SHADER := preload("res://assets/shaders/fx_beacon.gdshader")
const LIGHT_POOL_SHADER := preload("res://assets/shaders/fx_light_pool.gdshader")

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
## Héros présents dans la zone, triés par emplacement croissant (tenu à jour à l'entrée et à la sortie).
var _heroes: Array[Node3D] = []
## Dernière trame lue par héros (identifiant d'instance → trame) : une même trame n'est jamais lue deux fois.
var _seen := {}


func _enter_tree() -> void:
	process_physics_priority = PHYSICS_PRIORITY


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
	_build_beacon(gold)
	_label = Label3D.new()
	_label.position.y = 3.5 if prompt_method == "rift_prompt" else 2.4
	_label.font_size = 52
	# Libellé sobre (refonte de l'interface du 2026-12-14) : Source Sans demi-gras espacé, contour fin et sombre
	_label.font = UI_FONTS.tech()
	_label.outline_size = 8
	_label.outline_modulate = Color(0.0, 0.0, 0.0, 0.7)
	_label.modulate = gold
	_label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	_label.no_depth_test = true
	_label.render_priority = 127
	_label.outline_render_priority = 126
	add_child(_label)
	body_entered.connect(func(b: Node3D) -> void: _set_hero(b, true))
	body_exited.connect(func(b: Node3D) -> void: _set_hero(b, false))
	refresh_prompt()


## Faisceau de balise (refonte AAA) : cœur + halo en shader, flaque de lumière au pied (plus d'anneau de sol,
## 2026-12-10), étincelles qui montent. Visuel seulement.
func _build_beacon(tint: Color) -> void:
	var beam := MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = 0.5
	cyl.bottom_radius = 0.9
	cyl.height = 16.0
	cyl.radial_segments = 24
	cyl.rings = 1
	beam.mesh = cyl
	beam.position.y = 8.0
	var beam_mat := ShaderMaterial.new()
	beam_mat.shader = BEACON_SHADER
	beam_mat.set_shader_parameter("color", tint)
	beam.material_override = beam_mat
	beam.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(beam)
	var ring := MeshInstance3D.new()
	var quad := QuadMesh.new()
	quad.size = Vector2(5.4, 5.4)
	quad.orientation = PlaneMesh.FACE_Y
	ring.mesh = quad
	ring.position.y = 0.04
	var ring_mat := ShaderMaterial.new()
	ring_mat.shader = LIGHT_POOL_SHADER
	ring_mat.set_shader_parameter("color", tint)
	ring.material_override = ring_mat
	ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(ring)
	# Étincelles : petites étoiles qui montent le long du faisceau (hasard du moteur de particules, cosmétique)
	var sparks := CPUParticles3D.new()
	sparks.amount = 28
	sparks.lifetime = 3.2
	sparks.preprocess = 3.2
	sparks.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	sparks.emission_sphere_radius = 0.7
	sparks.direction = Vector3.UP
	sparks.spread = 6.0
	sparks.gravity = Vector3.ZERO
	sparks.initial_velocity_min = 1.4
	sparks.initial_velocity_max = 2.6
	sparks.scale_amount_min = 0.5
	sparks.scale_amount_max = 1.0
	var spark_mesh := QuadMesh.new()
	spark_mesh.size = Vector2(0.16, 0.16)
	var spark_mat := StandardMaterial3D.new()
	spark_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	spark_mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	spark_mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	spark_mat.albedo_color = tint.lerp(Color.WHITE, 0.5)
	spark_mat.vertex_color_use_as_albedo = true
	var dot := GradientTexture2D.new()
	dot.fill = GradientTexture2D.FILL_RADIAL
	dot.fill_from = Vector2(0.5, 0.5)
	dot.fill_to = Vector2(0.5, 0.0)
	dot.width = 32
	dot.height = 32
	var dot_grad := Gradient.new()
	dot_grad.set_color(0, Color.WHITE)
	dot_grad.set_color(1, Color(1, 1, 1, 0))
	dot.gradient = dot_grad
	spark_mat.albedo_texture = dot
	spark_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	spark_mesh.material = spark_mat
	sparks.mesh = spark_mesh
	var fade := Gradient.new()
	fade.set_color(0, Color(1, 1, 1, 0.0))
	fade.add_point(0.15, Color(1, 1, 1, 1.0))
	fade.set_color(1, Color(1, 1, 1, 0.0))
	sparks.color_ramp = fade
	sparks.position.y = 0.3
	sparks.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(sparks)


## Héros LOCAL à portée (null sinon) : l'invite et le Forgeron (`forge_shop.gd`) ne regardent que lui.
func hero_inside() -> Node3D:
	for i in _heroes.size():
		var h: Variant = _heroes[i]
		if not is_instance_valid(h):
			continue
		var local: Variant = (h as Node).get("is_local")
		if local == null or bool(local):
			return h as Node3D
	return null


## Tous les héros présents (encore valides), par emplacement croissant (copie : lecture hors boucle de jeu).
func heroes_inside() -> Array[Node3D]:
	var out: Array[Node3D] = []
	for h: Variant in _heroes:
		if is_instance_valid(h):
			out.append(h as Node3D)
	return out


## Vrai si `hero` se tient dans la zone.
func has_hero(hero: Node) -> bool:
	return is_instance_valid(hero) and _heroes.has(hero)


## Recalcule l'invite (coût du prochain pacte ou raison du refus) pour le héros local à portée.
func refresh_prompt() -> void:
	if _label == null:
		return
	var shown := tr(title)
	var local := hero_inside()
	if local == null or director == null:
		_label.text = shown
		return
	var text := str(director.call(prompt_method, local))
	_label.text = "%s\n%s" % [shown, text]


func _set_hero(body: Node3D, inside: bool) -> void:
	if not body.is_in_group("player"):
		return
	if inside and not _heroes.has(body):
		# Insertion à sa place (emplacement croissant ; 0 = hors partie, en dernier)
		var at := _heroes.size()
		for i in _heroes.size():
			if is_instance_valid(_heroes[i]) and _slot_key(body) < _slot_key(_heroes[i]):
				at = i
				break
		_heroes.insert(at, body)
	elif not inside:
		_heroes.erase(body)
		_seen.erase(body.get_instance_id())
	refresh_prompt()


## Clé de tri d'un héros : son emplacement, les héros sans emplacement (hors partie) en dernier.
static func _slot_key(hero: Node) -> int:
	var own: Variant = hero.get("slot")
	return int(own) if own != null and int(own) >= 1 else 1 << 20


## Interagir (E06b) : pour chaque héros présent dont la trame du tick porte `INTERACT`, la demande part au directeur
## AVEC CE HÉROS, par emplacement croissant. Héros libérés retirés au passage. Aucune allocation par tick.
func _physics_process(_delta: float) -> void:
	if director == null or _heroes.is_empty():
		return
	var acted := false
	var i := 0
	while i < _heroes.size():
		var h: Variant = _heroes[i]
		if not is_instance_valid(h):
			_heroes.remove_at(i)
			continue
		i += 1
		var frame: RefCounted = (h as Node).get("last_frame")
		var id := (h as Node).get_instance_id()
		if frame == null or _seen.get(id) == frame:
			continue
		_seen[id] = frame
		if int(frame.get("buttons")) & InputFrame.INTERACT != 0:
			director.call(interact_method, h)
			acted = true
	if acted:
		refresh_prompt()
