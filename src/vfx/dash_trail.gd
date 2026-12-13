extends Node3D
## Traînée du dash du Fantassin (bible §5 : énergie turquoise qui le consume).
## - Images rémanentes : squelette figé, maillage partagé et déformation sur le GPU.
## - Sillon au sol turquoise qui s'éteint.
## - Quelques étincelles d'énergie et d'acier arrachées au départ.
## Présentation seulement, aucun effet sur la simulation. Enfant du joueur ; travaille en coordonnées monde.

const GHOST_SHADER := preload("res://assets/shaders/hero_ghost.gdshader")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const Fx := preload("res://src/core/fx.gd")
const GHOST_COUNT := 8
const ENERGY := Color(0.25, 0.95, 0.85)
## Étincelles pâles (acier chauffé par l'énergie) mêlées aux étincelles turquoise
const PALE := Color(0.8, 1.0, 1.0)

@export var ghost_every_ticks := 3
@export var ghost_life := 0.4
@export var streak_life := 0.45
## Lisibilité (feuille de route M1, mesure du 2026-12-02 : le dash couvrait 77 % du Fantassin) : une image rémanente
## et le sillon au sol s'effacent à moins de `near_fade_to` m du héros (invisibles sous `near_fade_from` m).
@export var near_fade_from := 0.9
@export var near_fade_to := 2.0
## Faux : aucune image rémanente ni sillon (héros qui a son propre dash, ex. Sévère en rendu AAA, 2026-11-24).
var active := true

var _player: Node3D
var _model: Node3D
var _energy := ENERGY
var _tick := 0
var _burst := 0
var _ghosts: Array[Dictionary] = []
var _next_ghost := 0
var _prepared_model: Node3D
var _fx: Array = []   # [node, age, life, kind]


func _ready() -> void:
	_player = get_parent() as Node3D
	_model = _player.get_node_or_null("Body/Model") as Node3D
	top_level = true
	global_transform = Transform3D.IDENTITY
	_prepare_ghosts.call_deferred()
	if _player.has_signal("dashed"):
		_player.connect("dashed", _on_dashed)


func set_model(model: Node3D, energy: Color) -> void:
	_model = model
	_energy = energy
	for ghost in _ghosts:
		ghost.material.set_shader_parameter("energy", energy)
	_prepare_ghosts.call_deferred()


func _on_dashed(direction: Vector3) -> void:
	# Planches animées (audit AAA 2026-12-09, constat 16), tous les héros : poussière soulevée et fumée derrière les
	# pieds, volutes à la couleur d'énergie du héros ; sous les hanches (flipbooks > hero_cover), jamais sur le héros
	Fx.flipbook(_player.get_parent(), "dash", _player.global_position, direction, _energy)
	if not active:
		return
	_tick = 0
	_spawn_ghost()
	# Dash AAA du Fantassin (2026-11-24) : lance d'énergie dans l'axe, fumée et étincelles en particules
	if str(_player.get("hero_id")) == "fantassin" and FantassinFx.enabled(_player) and FantassinFx.dash_burst(
			_player.get_parent(), _player.global_position, direction,
			float(_player.get("dash_speed")) * float(_player.get("dash_ticks")) / float(Engine.physics_ticks_per_second)):
		return
	_spawn_sparks(direction)


func _physics_process(_delta: float) -> void:
	if not active:
		return
	var dashing: bool = _player.get("is_dashing") == true or int(_player.get("_strike_ticks_left")) > 0
	if dashing:
		_tick += 1
		if _tick % ghost_every_ticks == 0:
			_spawn_ghost()
		_spawn_streak_segment()


func _process(delta: float) -> void:
	for ghost in _ghosts:
		if ghost.warming or not ghost.root.visible:
			continue
		ghost.age = float(ghost.age) + delta
		var progress := clampf(float(ghost.age) / ghost_life, 0.0, 1.0)
		ghost.material.set_shader_parameter("alpha", (1.0 - progress) * 0.7 * _near_fade(ghost.root))
		ghost.root.scale = ghost.base_scale * (1.0 + progress * 0.06)
		if progress >= 1.0:
			ghost.root.hide()
	for i in range(_fx.size() - 1, -1, -1):
		var e: Array = _fx[i]
		e[1] += delta
		var t: float = clampf(e[1] / e[2], 0.0, 1.0)
		var n: Node3D = e[0]
		match e[3]:
			"streak":
				var m := (n as MeshInstance3D).material_override as StandardMaterial3D
				m.albedo_color.a = (1.0 - t) * 0.55 * _near_fade(n)
				n.scale.x = 1.0 - t * 0.7
			"spark":
				n.position += (n.get_meta("v") as Vector3) * delta
				n.set_meta("v", (n.get_meta("v") as Vector3) + Vector3.DOWN * 18.0 * delta)
				n.scale = Vector3.ONE * (1.0 - t)
		if t >= 1.0:
			n.queue_free()
			_fx.remove_at(i)


func _prepare_ghosts() -> void:
	if not is_instance_valid(_model) or _prepared_model == _model:
		return
	for ghost in _ghosts:
		ghost.root.queue_free()
	_ghosts.clear()
	_prepared_model = _model
	var sources := _model.find_children("*", "MeshInstance3D", true, false)
	for i in GHOST_COUNT:
		var holder := Node3D.new()
		add_child(holder)
		holder.global_transform = _model.global_transform
		var material := ShaderMaterial.new()
		material.shader = GHOST_SHADER
		material.set_shader_parameter("energy", _energy)
		material.set_shader_parameter("alpha", 0.0)
		var ghost := {"root": holder, "material": material, "meshes": [], "skeletons": {},
			"age": ghost_life, "base_scale": holder.scale, "warming": true}
		for node in sources:
			var source := node as MeshInstance3D
			if source.mesh == null:
				continue
			var mesh := MeshInstance3D.new()
			mesh.mesh = source.mesh
			mesh.material_override = material
			mesh.lod_bias = 0.08
			mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			holder.add_child(mesh)
			mesh.global_transform = source.global_transform
			var skeleton := source.get_node_or_null(source.skeleton) as Skeleton3D if source.skin != null else null
			if skeleton != null:
				if not ghost.skeletons.has(skeleton):
					var frozen := Skeleton3D.new()
					holder.add_child(frozen)
					frozen.global_transform = skeleton.global_transform
					for bone in skeleton.get_bone_count():
						frozen.add_bone(skeleton.get_bone_name(bone))
						frozen.set_bone_parent(bone, skeleton.get_bone_parent(bone))
						frozen.set_bone_rest(bone, skeleton.get_bone_rest(bone))
					ghost.skeletons[skeleton] = frozen
				mesh.skin = source.skin
				mesh.skeleton = mesh.get_path_to(ghost.skeletons[skeleton])
			ghost.meshes.append({"source": source, "mesh": mesh})
		_ghosts.append(ghost)
	var prepared_model := _prepared_model
	if DisplayServer.get_name() != "headless":
		await RenderingServer.frame_post_draw
	if prepared_model != _prepared_model:
		return
	for ghost in _ghosts:
		if ghost.warming:
			ghost.warming = false
			ghost.root.hide()


func _spawn_ghost() -> void:
	if not is_instance_valid(_model) or _prepared_model != _model or _ghosts.is_empty():
		return
	var ghost := _ghosts[_next_ghost]
	_next_ghost = (_next_ghost + 1) % _ghosts.size()
	ghost.root.global_transform = _model.global_transform
	ghost.base_scale = ghost.root.scale
	ghost.root.show()
	ghost.warming = false
	ghost.age = 0.0
	# Né sur le héros : invisible dès sa première image (l'effacement par la distance ne vaut pas qu'aux suivantes)
	ghost.material.set_shader_parameter("alpha", 0.7 * _near_fade(ghost.root))
	for pair: Dictionary in ghost.meshes:
		var source: MeshInstance3D = pair.source
		var mesh: MeshInstance3D = pair.mesh
		mesh.visible = source.is_visible_in_tree()
		mesh.global_transform = source.global_transform
	for source: Skeleton3D in ghost.skeletons:
		var frozen: Skeleton3D = ghost.skeletons[source]
		frozen.global_transform = source.global_transform
		for bone in source.get_bone_count():
			frozen.set_bone_pose_position(bone, source.get_bone_pose_position(bone))
			frozen.set_bone_pose_rotation(bone, source.get_bone_pose_rotation(bone))
			frozen.set_bone_pose_scale(bone, source.get_bone_pose_scale(bone))


func _spawn_streak_segment() -> void:
	var seg := MeshInstance3D.new()
	var q := QuadMesh.new()
	q.size = Vector2(0.22, 1.1)
	q.orientation = PlaneMesh.FACE_Y
	seg.mesh = q
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	m.albedo_color = Color(_energy, 0.8)
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	seg.material_override = m
	seg.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(seg)
	var p := _player.global_position
	seg.global_position = Vector3(p.x, p.y + 0.06, p.z)
	var dir: Vector3 = _player.get("_dash_direction") if _player.get("_dash_direction") != null else Vector3.FORWARD
	seg.global_rotation.y = atan2(dir.x, dir.z)
	m.albedo_color.a = 0.8 * _near_fade(seg)
	_fx.append([seg, 0.0, streak_life, "streak"])


func _spawn_sparks(direction: Vector3) -> void:
	# Cosmétique : variation pseudo-aléatoire par hachage, sans toucher aux flux seedés de la simulation (ADR-0007)
	_burst += 1
	for i in 7:
		var s := MeshInstance3D.new()
		var b := BoxMesh.new()
		b.size = Vector3(0.05, 0.05, 0.14)
		s.mesh = b
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.albedo_color = PALE if i % 3 else ENERGY
		s.material_override = m
		add_child(s)
		s.global_position = _player.global_position + Vector3(0, 0.3 + _h(i, 1) * 0.8, 0)
		var v := -direction * lerpf(2.0, 5.0, _h(i, 2)) + Vector3(lerpf(-2.0, 2.0, _h(i, 3)), lerpf(1.5, 4.0, _h(i, 4)), lerpf(-2.0, 2.0, _h(i, 5)))
		s.set_meta("v", v)
		_fx.append([s, 0.0, 0.35 + _h(i, 6) * 0.2, "spark"])


func _h(i: int, k: int) -> float:
	return fposmod(sin(float(_burst * 131 + i * 17 + k * 7)) * 43758.5453, 1.0)


## Facteur d'opacité (0..1) d'une image rémanente selon sa distance au sol au héros : elle ne le recouvre pas.
func _near_fade(ghost_root: Node3D) -> float:
	if _player == null or not is_instance_valid(_player):
		return 1.0
	return near_fade(ghost_root.global_position, _player.global_position, near_fade_from, near_fade_to)


## Exemple : near_fade(Vector3(0.3, 0, 0), Vector3.ZERO, 0.6, 1.4) → 0.0 ; à 2 m → 1.0
static func near_fade(ghost: Vector3, hero: Vector3, from_m: float, to_m: float) -> float:
	var d := Vector2(ghost.x - hero.x, ghost.z - hero.z).length()
	return smoothstep(from_m, maxf(to_m, from_m + 0.01), d)

