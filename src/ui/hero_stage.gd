extends SubViewportContainer
## Scène 3D d'un héros en pied (écrans de sélection) : modèle du jeu en pose de repos, socle à sa couleur, léger
## balancement ; glisser le tourne. Monde 3D à part, fond transparent : le héros se détache sur l'illustration.
## Affichage seulement. Même rendu que l'aperçu de l'écran de lancement du menu (`main_menu.gd`).
##
## Exemple : `stage.show_hero("severe")`

const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const CapeVivante := preload("res://src/gameplay/player/cape_vivante.gd")
const TripoSwap := preload("res://src/gameplay/player/tripo_swap.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const ObsidianShard := preload("res://src/vfx/obsidian_shard.gd")
const RosterAnimator := preload("res://src/gameplay/player/roster_animator.gd")
const SWORD_MODEL := preload("res://assets/models/weapons/wpn_epee_fantassin.glb")
const DEFAULT_MODEL := preload("res://assets/models/characters/chr_fantassin_anim.glb")

## Héros affiché ("" tant qu'aucun).
var hero_id := ""

var _stage: Node3D
var _model: Node3D
var _rim: OmniLight3D
var _ring: ShaderMaterial
var _yaw := 0.0
var _angle := 0.0
var _drag_yaw := 0.0
var _dragging := false


func _ready() -> void:
	stretch = true
	mouse_filter = Control.MOUSE_FILTER_STOP
	var viewport := SubViewport.new()
	viewport.own_world_3d = true
	viewport.transparent_bg = true
	viewport.msaa_3d = Viewport.MSAA_4X
	viewport.render_target_update_mode = SubViewport.UPDATE_WHEN_VISIBLE
	add_child(viewport)
	_stage = Node3D.new()
	viewport.add_child(_stage)
	var environment := WorldEnvironment.new()
	environment.environment = Environment.new()
	environment.environment.background_mode = Environment.BG_CLEAR_COLOR
	environment.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.environment.ambient_light_color = Color(0.72, 0.76, 0.9)
	environment.environment.ambient_light_energy = 0.55
	_stage.add_child(environment)
	var key := DirectionalLight3D.new()
	key.rotation_degrees = Vector3(-34, 152, 0)
	key.light_energy = 1.3
	_stage.add_child(key)
	var fill := DirectionalLight3D.new()
	fill.rotation_degrees = Vector3(-12, -150, 0)
	fill.light_color = Color(0.6, 0.7, 1.0)
	fill.light_energy = 0.35
	_stage.add_child(fill)
	_rim = OmniLight3D.new()
	_rim.position = Vector3(0, 1.3, 1.8)
	_rim.omni_range = 4.0
	_rim.light_energy = 0.9
	_stage.add_child(_rim)
	var ring := MeshInstance3D.new()   # flaque de lumière au sol, sans aucun cercle (2026-12-10)
	var quad := QuadMesh.new()
	quad.size = Vector2(2.7, 2.7)
	quad.orientation = PlaneMesh.FACE_Y
	ring.mesh = quad
	ring.position.y = 0.01
	_ring = ShaderMaterial.new()
	_ring.shader = load("res://assets/shaders/fx_light_pool.gdshader")
	ring.material_override = _ring
	_stage.add_child(ring)
	var camera := Camera3D.new()
	camera.position = Vector3(0, 1.12, -5.3)
	camera.fov = 30.0
	_stage.add_child(camera)
	camera.look_at(Vector3(0, 0.95, 0))
	camera.current = true
	gui_input.connect(_on_gui_input)


## Montre le héros `id` (inconnu : le Fantassin) ; sans effet s'il est déjà affiché.
func show_hero(id: String) -> void:
	var wanted := Roster.valid_id(id)
	if wanted == hero_id and is_instance_valid(_model):
		return
	hero_id = wanted
	if is_instance_valid(_model):
		_model.free()
	_model = make_model(hero_id)
	_stage.add_child(_model)
	_yaw = PI if hero_id == "fantassin" else 0.0
	_angle = 0.0
	_drag_yaw = 0.0
	_model.rotation.y = _yaw
	var color: Color = Roster.COLORS.get(hero_id, Color.WHITE)
	_rim.light_color = color.lerp(Color.WHITE, 0.5)
	_ring.set_shader_parameter("color", Color(0.93, 0.9, 0.85).lerp(color, 0.25))


## Modèle du héros `id` tel que les écrans de sélection le montrent : éclats d'obsidienne de Sévère, épée du Fantassin,
## pose de repos (lancée à l'entrée dans l'arbre). Hors de tout arbre ; à l'appelant de l'ajouter. Face au −Z local, sauf
## le Fantassin (+Z). Exemple : `var m := HeroStage.make_model("severe"); world.add_child(m)`
static func make_model(id: String) -> Node3D:
	var hero := Roster.valid_id(id)
	var scene: PackedScene = Roster.MODELS.get(hero, TripoSwap.scene(DEFAULT_MODEL))
	var model := scene.instantiate() as Node3D
	model.scale *= Roster.model_scale(hero)
	if hero == "severe":   # mêmes éclats d'obsidienne qu'en jeu, à la place des cornes du modèle
		var pieces := model.find_children("Fragment*", "MeshInstance3D", true, false)
		for i in pieces.size():
			(pieces[i] as MeshInstance3D).mesh = ObsidianShard.build(i, Roster.data("severe").get("crescent_shape", {}))
	if hero == "fantassin":
		_fit_sword(model)
	model.ready.connect(func() -> void: _play_rest_pose(model, hero), CONNECT_ONE_SHOT)
	return model


## Impulsion du plateau (choix validé) : l'anneau s'illumine puis revient.
func pulse() -> void:
	var tween := create_tween()
	tween.tween_method(func(v: float) -> void: _ring.set_shader_parameter("energy", v), 3.2, 1.4, 0.6)


func _process(delta: float) -> void:
	if is_instance_valid(_model) and is_visible_in_tree():
		if not _dragging:
			_angle += delta
		_model.rotation.y = _yaw + _drag_yaw + sin(_angle) * 0.35


## Pose de repos du jeu (`roster_animator.gd` > PROFILES > idle) ; sinon le premier clip « idle » du modèle.
static func _play_rest_pose(model: Node3D, id: String) -> void:
	var profile: Dictionary = RosterAnimator.PROFILES.get(id, {})
	var playback := model.get_node_or_null("Rig/RosterMotion") as AnimationPlayer
	if playback == null and model.has_node("Rig"):
		playback = model.get_node("Rig").find_child("AnimationPlayer", true, false) as AnimationPlayer
	if playback != null and profile.has("idle") and playback.has_animation(profile["idle"]):
		playback.get_animation(profile["idle"]).loop_mode = Animation.LOOP_LINEAR
		playback.play(profile["idle"])
		return
	if id == "fantassin":   # posture de repos du jeu (idle ancré, `hero_animator.gd > install_posture`)
		var fp := model.find_child("AnimationPlayer", true, false) as AnimationPlayer
		var clip := HeroAnimator.install_posture(fp)
		CapeVivante.install(model, Roster.data("fantassin").get("cape", {}))   # cape à ressorts, comme en jeu
		if fp != null and fp.has_animation(clip):
			fp.play(clip)
			return
	for player: AnimationPlayer in model.find_children("*", "AnimationPlayer", true, false):
		for anim_name: StringName in player.get_animation_list():
			if str(anim_name).to_lower().contains("idle"):
				player.get_animation(anim_name).loop_mode = Animation.LOOP_LINEAR
				player.play(anim_name)
				return


## Épée du Fantassin comme en jeu : lame d'énergie fine à l'échelle de `fantassin.json` > `weapon.scale`.
static func _fit_sword(model: Node) -> void:
	if bool(Roster.data("fantassin").get("weapon", {}).get("model_blade", false)):
		return   # épée du modèle v22 gardée, comme en jeu (`player.gd > _fit_sword`)
	var size: Array = Roster.data("fantassin").get("weapon", {}).get("scale", [1.0, 1.0, 1.0])
	var source := SWORD_MODEL.instantiate()
	var blade := source.find_child("Epee", true, false) as MeshInstance3D
	if blade == null and source is MeshInstance3D:
		blade = source as MeshInstance3D
	if blade != null:
		for mi: MeshInstance3D in model.find_children("Epee*", "MeshInstance3D", true, false):
			mi.mesh = blade.mesh
			mi.scale = Vector3(float(size[0]), float(size[1]), float(size[2]))
			for surface in mi.get_surface_override_material_count():
				mi.set_surface_override_material(surface, null)
	source.free()


## Glisser sur le héros le fait tourner ; relâché, il reprend son balancement autour de ce nouvel angle.
func _on_gui_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and (event as InputEventMouseButton).button_index == MOUSE_BUTTON_LEFT:
		_dragging = (event as InputEventMouseButton).pressed
	elif event is InputEventMouseMotion and _dragging:
		_drag_yaw += (event as InputEventMouseMotion).relative.x * 0.012
