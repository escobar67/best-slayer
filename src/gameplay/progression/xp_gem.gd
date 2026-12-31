extends Node3D
## Gemme d'expérience lâchée par un ennemi (GDD XP & niveaux R2, R3). Attirée par le héros VIVANT le plus proche quand
## il entre dans son rayon de ramassage (plan multijoueur E03c) ; ce héros la ramasse et ses coéquipiers proches
## reçoivent leur part (`_distribute`, F4). Sans héros vivant (solo, pendant la réapparition), le héros le plus proche
## garde l'attraction, comme avant. Vitesses d'attraction : progression.json (`gem_magnet_accel`, `gem_magnet_max_speed`).

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")

const SHADER := preload("res://assets/shaders/fx_xp_gem.gdshader")
const RARE_FROM := 5   # valeur à partir de laquelle l'éclat est rose (Élites, gros ennemis)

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
## Aspect (feedback.json > xp_gem) : petit éclat au ras du sol, qui n'apparaît qu'une fois le corps tombé.
var _look := {}
var _size := 0.13
var _age := 0.0
var _lit := false
var _ground := 0.0    # hauteur de l'estrade sous la gemme (m), 0 sur la dalle
var _grown := false   # taille atteinte : plus rien à recalculer
static var _shard_mesh: ArrayMesh
static var _materials := {}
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
	_look = GameData.get_domain("feedback").get("xp_gem", {})
	_mesh = MeshInstance3D.new()
	_mesh.mesh = _shard()
	_mesh.material_override = _material(value >= RARE_FROM, false)
	_size = minf(float(_look.get("size_m", 0.13)) + float(_look.get("size_per_value_m", 0.012)) * value, float(_look.get("size_max_m", 0.24)))
	_mesh.scale = Vector3.ONE * 0.001
	_ground = ground_offset(self)
	_mesh.position.y = _ground + float(_look.get("rest_y_m", -0.3))
	_mesh.rotation.z = 0.3
	_mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_mesh)


func _physics_process(delta: float) -> void:
	_time += delta
	_age += delta
	_mesh.rotation.y += (9.0 if magnetized else 1.6) * delta
	_show_shard()
	if not magnetized or not is_instance_valid(_player) or (_is_dead(_player) and _any_alive()):
		_player = _nearest_hero()   # cible recalculée tant que la gemme n'est pas attirée (ou si son héros est tombé)
	if not is_instance_valid(_player):
		return
	var target := _player.global_position + Vector3(0.0, 0.9, 0.0)
	if not magnetized and global_position.distance_to(target) < float(_player.call("get_pickup_radius")):
		magnetized = true
	if magnetized:
		_mesh.position.y = lerpf(_mesh.position.y, 0.0, 1.0 - exp(-12.0 * delta))
		_speed = minf(_speed + _magnet_accel * delta, _magnet_max_speed)
		global_position = global_position.move_toward(target, _speed * delta)
		if global_position.distance_to(target) < 0.6:
			if _is_local(_player):
				Audio.play("gem")
			_distribute(_player)
			queue_free()
	else:
		_mesh.position.y = _ground + float(_look.get("rest_y_m", -0.3)) + sin(_time * 2.2) * float(_look.get("bob_m", 0.05))


## Taille affichée : l'éclat pousse après `reveal_delay_s` (le corps vient de tomber là), ou aussitôt s'il est attiré.
## Présentation seule : le ramassage ne dépend pas de l'âge.
func _show_shard() -> void:
	# `magnetized` est aussi posé de l'extérieur : en fin de vague, toute l'XP restante part vers les héros
	if magnetized and not _lit:
		_lit = true
		_grown = false
		_mesh.material_override = _material(value >= RARE_FROM, true)
	if _grown:
		return
	_grown = magnetized or _age > float(_look.get("reveal_delay_s", 0.9)) + float(_look.get("reveal_s", 0.35))
	var grow := 1.0 if magnetized else reveal(_age, float(_look.get("reveal_delay_s", 0.9)), float(_look.get("reveal_s", 0.35)))
	_mesh.scale = Vector3.ONE * maxf(_size * grow, 0.001)


## Hauteur du décor fixe sous `node` (m) : les butins naissent à une hauteur absolue et s'enterraient dans les estrades.
## Affichage seul : la position de jeu, transmise en réseau, ne change pas.
static func ground_offset(node: Node3D) -> float:
	var at := node.global_position
	var query := PhysicsRayQueryParameters3D.create(Vector3(at.x, 1.6, at.z), Vector3(at.x, 0.0, at.z), 1)
	var hit := node.get_world_3d().direct_space_state.intersect_ray(query)
	if hit.is_empty() or not hit["collider"] is StaticBody3D or (hit["normal"] as Vector3).y < 0.7:
		return 0.0
	return clampf((hit["position"] as Vector3).y, 0.0, 1.5)


## Part de sa taille à l'âge `age` : 0 jusqu'à `delay`, léger dépassement puis 1 après `time` s de plus. Pure.
##   reveal(0.5, 0.9, 0.35) == 0.0 ; reveal(2.0, 0.9, 0.35) == 1.0
static func reveal(age: float, delay: float, time: float) -> float:
	var k := clampf((age - delay) / maxf(time, 0.001), 0.0, 1.0)
	return k * k * (3.0 - 2.0 * k) + sin(k * PI) * 0.18 * k


## Éclat taillé, partagé par toutes les gemmes : bipyramide à six pans, ceinture haute, longue de 2,6 pour un rayon de 1.
static func _shard() -> ArrayMesh:
	if _shard_mesh != null:
		return _shard_mesh
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	st.set_smooth_group(-1)
	var ring := func(j: int, y: float) -> Vector3:
		var a := TAU * j / 6.0
		var r := 0.62 if j % 2 == 0 else 0.5
		return Vector3(cos(a) * r, y, sin(a) * r)
	for j in 6:
		var lo: Vector3 = ring.call(j, -0.1)
		var lo2: Vector3 = ring.call(j + 1, -0.1)
		var hi: Vector3 = ring.call(j, 0.45)
		var hi2: Vector3 = ring.call(j + 1, 0.45)
		for v: Vector3 in [Vector3(0, -1.5, 0), lo2, lo, lo, lo2, hi2, lo, hi2, hi, hi, hi2, Vector3(0, 1.1, 0)]:
			st.add_vertex(v)
	st.generate_normals()
	_shard_mesh = st.commit()
	return _shard_mesh


## Matière partagée : ordinaire ou rare, au repos ou attirée (quatre au plus pour toutes les gemmes).
static func _material(rare: bool, lit: bool) -> ShaderMaterial:
	var key := int(rare) * 2 + int(lit)
	if not _materials.has(key):
		var m := ShaderMaterial.new()
		m.shader = SHADER
		m.set_shader_parameter("tint", Color(1.0, 0.45, 0.9) if rare else Color(0.5, 0.78, 1.0))
		m.set_shader_parameter("lit", 1.0 if lit else 0.0)
		_materials[key] = m
	return _materials[key]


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
