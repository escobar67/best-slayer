extends Node3D
## Gestionnaire de partie : enchaîne les vagues, gère victoire et défaite.
## Un cercle rouge annonce chaque apparition (on n'est jamais pris par surprise).
## La composition des vagues se règle dans data/arena_waves.json.

const GameData := preload("res://src/core/game_data.gd")

signal wave_started(wave: int, total: int)
signal wave_cleared(wave: int)
signal kills_changed(kills: int)
signal enemy_killed(enemy: Node3D)
signal victory(time: float, kills: int)
signal defeat(wave: int, kills: int)

@export var melee_scene: PackedScene
@export var ranged_scene: PackedScene
@export var max_alive := 6
@export var spawn_interval := 0.7
@export var break_time := 3.0
@export var first_wave_delay := 2.0
@export var spawn_radius_min := 9.0
@export var spawn_radius_max := 22.0
@export var min_distance_to_player := 8.0
@export var health_growth_per_wave := 0.12

## Composition des vagues (remplacée par data/arena_waves.json s'il existe)
var waves: Array = [
	{"melee": 4, "ranged": 0, "elite": 0},
	{"melee": 6, "ranged": 1, "elite": 0},
	{"melee": 6, "ranged": 3, "elite": 0},
	{"melee": 8, "ranged": 4, "elite": 0},
	{"melee": 6, "ranged": 4, "elite": 1},
]

var current_wave := 0
var kills := 0
var elapsed := 0.0
var game_over := false

var _queue: Array[String] = []
var _spawn_timer := 0.0
var _break_timer := 0.0
var _pending_spawns := 0
var _player: Node3D


func _ready() -> void:
	_load_data()
	_break_timer = first_wave_delay
	_player = get_tree().get_first_node_in_group("player") as Node3D
	if _player:
		_player.connect("died", _on_player_died)


func _process(delta: float) -> void:
	if game_over:
		return
	elapsed += delta
	if _break_timer > 0.0:
		_break_timer -= delta
		if _break_timer <= 0.0:
			_start_next_wave()
		return

	_spawn_timer -= delta
	var alive := get_tree().get_nodes_in_group("enemy").size()
	if not _queue.is_empty():
		if _spawn_timer <= 0.0 and alive + _pending_spawns < max_alive:
			_spawn_timer = spawn_interval
			_spawn_with_marker(_queue.pop_front())
	elif _pending_spawns == 0 and alive == 0:
		wave_cleared.emit(current_wave)
		for gem in get_tree().get_nodes_in_group("xp_gem"):
			gem.set("magnetized", true)  # fin de vague : toute l'XP vient à toi
		if current_wave >= waves.size():
			_win()
		else:
			_break_timer = break_time


func _start_next_wave() -> void:
	current_wave += 1
	var composition: Dictionary = waves[current_wave - 1]
	_queue.clear()
	for i in int(composition.get("melee", 0)):
		_queue.append("melee")
	for i in int(composition.get("ranged", 0)):
		_queue.append("ranged")
	_queue.shuffle()
	for i in int(composition.get("elite", 0)):
		_queue.append("elite")  # les élites arrivent en dernier
	wave_started.emit(current_wave, waves.size())


func _spawn_with_marker(kind: String) -> void:
	var pos := _pick_spawn_position()
	_pending_spawns += 1
	var marker := MeshInstance3D.new()
	var disc := CylinderMesh.new()
	disc.top_radius = 0.9
	disc.bottom_radius = 0.9
	disc.height = 0.04
	marker.mesh = disc
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(1.0, 0.2, 0.1, 0.6) if kind != "ranged" else Color(0.4, 1.0, 0.3, 0.6)
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	marker.material_override = mat
	marker.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(marker)
	marker.position = pos + Vector3(0.0, 0.03, 0.0)
	marker.scale = Vector3(0.1, 1.0, 0.1)
	var size := 1.8 if kind == "elite" else 1.0
	var tween := marker.create_tween()
	tween.tween_property(marker, "scale", Vector3(size, 1.0, size), 0.6)
	tween.tween_callback(func() -> void:
		marker.queue_free()
		_pending_spawns -= 1
		_spawn_enemy(kind, pos))


func _spawn_enemy(kind: String, pos: Vector3) -> void:
	if game_over:
		return
	var scene := ranged_scene if kind == "ranged" else melee_scene
	var enemy := scene.instantiate() as Node3D
	enemy.set("health_multiplier", 1.0 + health_growth_per_wave * (current_wave - 1))
	enemy.set("is_elite", kind == "elite")
	enemy.position = pos + Vector3(0.0, 0.3, 0.0)
	add_child(enemy)
	enemy.connect("died", _on_enemy_died)


func _pick_spawn_position() -> Vector3:
	var space := get_world_3d().direct_space_state
	var best := Vector3.ZERO
	for attempt in 25:
		var angle := randf() * TAU
		var radius := randf_range(spawn_radius_min, spawn_radius_max)
		var pos := Vector3(cos(angle) * radius, 0.0, sin(angle) * radius)
		best = pos
		if is_instance_valid(_player) and pos.distance_to(_player.global_position) < min_distance_to_player:
			continue
		var query := PhysicsPointQueryParameters3D.new()
		query.position = pos + Vector3(0.0, 1.0, 0.0)
		query.collision_mask = 1
		if space.intersect_point(query, 1).is_empty():
			return pos
	return best


func _on_enemy_died(enemy: Node3D) -> void:
	kills += 1
	kills_changed.emit(kills)
	enemy_killed.emit(enemy)


func _on_player_died() -> void:
	if game_over:
		return
	game_over = true
	defeat.emit(current_wave, kills)


func _win() -> void:
	game_over = true
	victory.emit(elapsed, kills)


func _load_data() -> void:
	var data := GameData.load_json("res://assets/data/arena_waves.json")
	if data.is_empty():
		return
	waves = data.get("waves", waves)
	health_growth_per_wave = float(data.get("health_growth_per_wave", health_growth_per_wave))
	max_alive = int(data.get("max_alive", max_alive))
	spawn_interval = float(data.get("spawn_interval", spawn_interval))
	break_time = float(data.get("break_time", break_time))
	first_wave_delay = float(data.get("first_wave_delay", first_wave_delay))
