extends Node3D
## Gemme d'expérience lâchée par un ennemi (GDD XP & niveaux R2, R3). Attirée par le héros VIVANT le plus proche quand
## il entre dans son rayon de ramassage (plan multijoueur E03c) ; ce héros la ramasse et ses coéquipiers proches
## reçoivent leur part (`_distribute`, F4). Sans héros vivant (solo, pendant la réapparition), le héros le plus proche
## garde l'attraction, comme avant. Vitesses d'attraction : progression.json (`gem_magnet_accel`, `gem_magnet_max_speed`).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")

var value := 1
var magnetized := false

## Héros candidats (groupe « player » avec un rayon de ramassage), relus UNE fois par tick physique pour toutes les
## gemmes (revue G1 : plus d'appel à `get_nodes_in_group` par gemme et par tick). Nombre de relectures : `cache_refreshes`.
static var _cache_frame := -1
static var _cache_heroes: Array = []
static var _cache_any_alive := false
static var cache_refreshes := 0

var _player: Node3D
var _speed := 0.0
var _time := 0.0
var _mesh: MeshInstance3D
## Attraction (m/s² et m/s), lues une fois dans progression.json.
var _magnet_accel := 45.0
var _magnet_max_speed := 32.0


func _ready() -> void:
	add_to_group("xp_gem")
	_player = _nearest_hero()
	var prog: Dictionary = GameData.get_domain("progression")
	_magnet_accel = float(prog.get("gem_magnet_accel", _magnet_accel))
	_magnet_max_speed = float(prog.get("gem_magnet_max_speed", _magnet_max_speed))
	_time = Rng.cosmetic().randf() * TAU
	_mesh = MeshInstance3D.new()
	var gem := SphereMesh.new()
	gem.radial_segments = 4
	gem.rings = 2
	gem.radius = 0.16 + 0.03 * mini(value, 8)
	gem.height = gem.radius * 2.6
	_mesh.mesh = gem
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(1.0, 0.45, 0.9) if value >= 5 else Color(0.3, 0.9, 1.0)
	_mesh.material_override = mat
	_mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_mesh)


func _physics_process(delta: float) -> void:
	_time += delta
	_mesh.rotation.y += 3.0 * delta
	if not magnetized or not is_instance_valid(_player) or (_is_dead(_player) and _any_alive()):
		_player = _nearest_hero()   # cible recalculée tant que la gemme n'est pas attirée (ou si son héros est tombé)
	if not is_instance_valid(_player):
		return
	var target := _player.global_position + Vector3(0.0, 0.9, 0.0)
	if not magnetized and global_position.distance_to(target) < float(_player.call("get_pickup_radius")):
		magnetized = true
	if magnetized:
		_speed = minf(_speed + _magnet_accel * delta, _magnet_max_speed)
		global_position = global_position.move_toward(target, _speed * delta)
		if global_position.distance_to(target) < 0.6:
			if _is_local(_player):
				Audio.play("gem")
			_distribute(_player)
			queue_free()
	else:
		_mesh.position.y = sin(_time * 3.0) * 0.15


## Héros vivant le plus proche de la gemme (distance au sol) ; sans héros vivant, le plus proche tout court (le solo
## garde ainsi son unique héros, mort ou vif). À distance égale, le premier du groupe « player ». Null sans héros.
func _nearest_hero() -> Node3D:
	var heroes := _heroes_now(get_tree())
	if heroes.size() == 1:
		return heroes[0] as Node3D if is_instance_valid(heroes[0]) else null   # solo : chemin direct
	var best: Node3D = null
	var best_d := INF
	var best_alive := false
	for h: Variant in heroes:
		if not is_instance_valid(h):
			continue
		var hero := h as Node3D
		var alive := not _is_dead(hero)
		var d := Vector2(hero.global_position.x - global_position.x, hero.global_position.z - global_position.z).length()
		if (alive and not best_alive) or (alive == best_alive and d < best_d):
			best = hero
			best_d = d
			best_alive = alive
	return best


## Héros candidats du tick physique courant (cache partagé par toutes les gemmes, rempli au premier appel du tick).
static func _heroes_now(tree: SceneTree) -> Array:
	var frame := Engine.get_physics_frames()
	if frame != _cache_frame:
		_cache_frame = frame
		cache_refreshes += 1
		_cache_heroes.clear()
		_cache_any_alive = false
		for h in tree.get_nodes_in_group("player"):
			if h is Node3D and h.has_method("get_pickup_radius"):
				_cache_heroes.append(h)
				_cache_any_alive = _cache_any_alive or not _is_dead(h)
	return _cache_heroes


static func _is_dead(hero: Node) -> bool:
	return bool(hero.get("_dead"))


func _any_alive() -> bool:
	_heroes_now(get_tree())
	return _cache_any_alive


## Le son de ramassage est une présentation locale : seulement quand c'est le héros de ce poste qui ramasse.
static func _is_local(hero: Node) -> bool:
	var local: Variant = hero.get("is_local")
	return local == null or bool(local)


## Serveur seul (ADR-0006) : le ramasseur et ses coéquipiers vivants à moins de `xp_share_distance` reçoivent la valeur complète.
func _distribute(picker: Node3D) -> void:
	if not Rng.is_authority():
		return
	var heroes: Array = get_tree().get_nodes_in_group("player")
	var positions: Array = []
	var alive: Array = []
	var picker_index := 0
	for i in heroes.size():
		var h: Node3D = heroes[i]
		positions.append(h.global_position)
		alive.append(not bool(h.get("_dead")))
		if h == picker:
			picker_index = i
	var dist := float(GameData.get_domain("progression").get("xp_share_distance", 15.0))
	for i in XpMath.share_recipients(picker_index, positions, alive, dist):
		heroes[i].call("add_xp", value)
