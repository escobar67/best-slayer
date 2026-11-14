extends GdUnitTestSuite
## Relief de l'arène dans la vraie scène (chantier « vraie arène » du 2026-11-14) : déterminisme, centre dégagé,
## points d'apparition au sol, héros et ennemi qui gravissent une estrade, ennemi qui contourne un socle.

const ArenaLayout := preload("res://src/levels/arena/arena_layout.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const SEED := 20261114

var arena: Node
var wm: Node3D
var terrain: Node3D
var player: CharacterBody3D


func before_test() -> void:
	MatchSettings.seed = SEED
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	wm = arena.get_node("WaveManager") as Node3D
	terrain = arena.get_node("Terrain") as Node3D
	player = arena.get_node("Player") as CharacterBody3D
	# le directeur de vagues ne fait rien apparaître pendant les essais
	wm.call("_enter", wm.Phase.BREAK)
	wm.set_physics_process(false)
	player.set("_hurt_ticks", 100000)


func after_test() -> void:
	MatchSettings.seed = 0
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _steps(n: int, move := Vector2.ZERO) -> void:
	for i in n:
		player.submit_frame(InputFrame.make(i, move, 0.0, 0))
		await get_tree().physics_frame


func test_layout_comes_from_the_match_seed() -> void:
	var expected := ArenaLayout.generate(ArenaLayout.arena_seed(SEED), terrain.get("cfg"))
	assert_str(ArenaLayout.signature(terrain.get("layout"))).is_equal(ArenaLayout.signature(expected))


func test_center_is_clear_of_any_collision() -> void:
	var r := float((terrain.get("cfg") as Dictionary)["center_clear_radius"])
	var query := PhysicsShapeQueryParameters3D.new()
	var cyl := CylinderShape3D.new()
	cyl.radius = r - 0.1
	cyl.height = 3.0
	query.shape = cyl
	query.transform.origin = Vector3(0, 1.6, 0)
	query.collision_mask = 1
	var hits := player.get_world_3d().direct_space_state.intersect_shape(query, 8)
	assert_array(hits).is_empty()


func test_spawn_positions_stand_on_the_court_floor() -> void:
	var space := player.get_world_3d().direct_space_state
	for i in 120:
		var p: Vector3 = wm.call("_pick_spawn_position")
		var hit := space.intersect_ray(PhysicsRayQueryParameters3D.create(p + Vector3.UP, p + Vector3.DOWN * 3.0, 1))
		assert_bool(hit.is_empty()).override_failure_message("apparition sans sol en %s" % p).is_false()
		assert_float((hit["position"] as Vector3).y).is_equal_approx(0.0, 0.16)


## Le héros marche vers une estrade et monte sur son plateau (pente ≤ 30°, aucune marche à sauter).
func test_hero_walks_up_a_dais() -> void:
	var tops: Array = terrain.call("dais_tops")
	assert_array(tops).is_not_empty()
	var top: Vector3 = tops[0]
	var dir := Vector3(top.x, 0, top.z).normalized()
	var f: Dictionary = terrain.call("features_of", "dais")[0]
	var start := Vector3(top.x, 0, top.z) - dir * (ArenaLayout.footprint(f) + 2.0)
	player.global_position = start + Vector3.UP * 0.1
	await _steps(10)
	for i in 160:
		var to := Vector3(top.x, 0, top.z) - Vector3(player.global_position.x, 0, player.global_position.z)
		if to.length() < 0.6:
			break
		var d := to.normalized()
		player.submit_frame(InputFrame.make(i, Vector2(d.x, d.z), 0.0, 0))
		await get_tree().physics_frame
	await _steps(15)
	assert_float(player.global_position.y).override_failure_message("héros à %s, sommet %s" % [player.global_position, top]) \
		.is_greater(top.y - 0.15)
	assert_bool(player.is_on_floor()).is_true()


## Un Faucheur rejoint le héros posté sur une estrade : il gravit la rampe.
func test_enemy_climbs_a_dais_to_reach_the_hero() -> void:
	var tops: Array = terrain.call("dais_tops")
	var top: Vector3 = tops[0]
	var f: Dictionary = terrain.call("features_of", "dais")[0]
	player.global_position = top + Vector3.UP * 0.3
	await _steps(20)
	var dir := Vector3(top.x, 0, top.z).normalized()
	wm.call("_spawn_enemy", {"type": "faucheur", "elite": false, "affix": ""},
		Vector3(top.x, 0, top.z) - dir * (ArenaLayout.footprint(f) + 2.5))
	var enemy := (get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool: return arena.is_ancestor_of(e)))[0] as Node3D
	var best_y := -INF
	var best_d := INF
	for i in 300:
		player.submit_frame(InputFrame.make(i, Vector2.ZERO, 0.0, 0))
		await get_tree().physics_frame
		if not is_instance_valid(enemy):
			break
		best_y = maxf(best_y, enemy.global_position.y)
		best_d = minf(best_d, Vector2(enemy.global_position.x - player.global_position.x,
			enemy.global_position.z - player.global_position.z).length())
	assert_float(best_d).override_failure_message("ennemi resté à %.2f m du héros" % best_d).is_less(2.5)
	assert_float(best_y).is_greater(top.y * 0.5)


## Un Faucheur placé derrière un socle, face à sa grande face, le contourne pour rejoindre le héros.
func test_enemy_goes_around_a_plinth() -> void:
	var plinths: Array = terrain.call("features_of", "plinth")
	assert_array(plinths).is_not_empty()
	var f: Dictionary = plinths[0]
	var p: Vector2 = f["pos"]
	var rot := float(f["rot"])
	var size: Vector3 = f["size"]
	# normale de la grande face : axe Z local du socle
	var n := Vector3(0, 0, 1).rotated(Vector3.UP, rot)
	var center := Vector3(p.x, 0, p.y)
	player.global_position = center + n * (size.z * 0.5 + 7.0) + Vector3.UP * 0.1
	await _steps(10)
	wm.call("_spawn_enemy", {"type": "faucheur", "elite": false, "affix": ""}, center - n * (size.z * 0.5 + 1.2))
	var enemy := (get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool: return arena.is_ancestor_of(e)))[0] as Node3D
	var best_d := INF
	for i in 360:
		player.submit_frame(InputFrame.make(i, Vector2.ZERO, 0.0, 0))
		await get_tree().physics_frame
		if not is_instance_valid(enemy):
			break
		best_d = minf(best_d, Vector2(enemy.global_position.x - player.global_position.x,
			enemy.global_position.z - player.global_position.z).length())
	assert_float(best_d).override_failure_message("ennemi bloqué derrière le socle (%.2f m du héros)" % best_d).is_less(2.5)


## Relecture du 2026-11-14 : un contournement armé ne doit pas dévier un bond ou une charge (axe du télégraphe).
func test_skirt_memory_is_dropped_outside_move_phase() -> void:
	player.global_position = Vector3(0, 0.1, 6)
	await _steps(5)
	wm.call("_spawn_enemy", {"type": "faucheur", "elite": false, "affix": ""}, Vector3(0, 0.1, -6))
	var enemy := (get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool: return arena.is_ancestor_of(e)))[0] as Node3D
	for i in 30:
		await get_tree().physics_frame
	# Arrange : contournement armé alors que l'ennemi prépare son attaque
	enemy.set("_skirt_normal", Vector3(0, 0, 1))
	enemy.set("_skirt_side", 1.0)
	enemy.set("_skirt_left", 20)
	enemy.call("set_phase", enemy.Phase.WINDUP)
	# Act
	await get_tree().physics_frame
	# Assert
	assert_int(int(enemy.get("_skirt_left"))).override_failure_message("contournement encore armé hors déplacement").is_equal(0)
