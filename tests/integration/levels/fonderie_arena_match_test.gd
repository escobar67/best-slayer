extends GdUnitTestSuite
## La carte « La Fonderie » se joue en vraie partie (2026-12-03) : la scène de partie hérite de l'arène, déclare sa
## carte, remplace le décor de la Cour par la cour industrielle (muret, socles, remparts), passe ses réglages aux vagues
## et ramène un ennemi coincé derrière le muret.

const SCENE := "res://src/levels/fonderie/fonderie_arena.tscn"

var arena: Node3D


func before_test() -> void:
	MatchSettings.mutators = "off"
	arena = (load(SCENE) as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame


func after_test() -> void:
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_scene_declares_the_fonderie_map() -> void:
	var waves := arena.get_node("WaveManager")
	assert_str(str(waves.call("map_id"))).is_equal("fonderie")
	assert_float(float((waves.get("cfg") as Dictionary)["arena_half_size"])).is_equal(22.5)
	assert_float(float(waves.call("boss_arena_edge"))).is_equal(24.0)


func test_fonderie_terrain_replaces_the_court() -> void:
	assert_object(arena.get_node("Terrain").get_script()).is_equal(load("res://src/levels/fonderie/fonderie_terrain.gd"))
	assert_object(arena.get_node("ArenaLook").get_script()).is_equal(load("res://src/levels/fonderie/fonderie_look.gd"))
	assert_int(get_tree().get_nodes_in_group("fonderie_wall").size()).is_equal(4)
	assert_int(get_tree().get_nodes_in_group("fonderie_plinth").size()).is_equal(2)
	assert_bool((arena.get_node("WallN/Mesh") as Node3D).visible).is_false()
	assert_bool((arena.get_node("Floor/Mesh") as Node3D).visible).is_false()
	assert_object(arena.get_node_or_null("Cour")).is_null()   # pas de relief de la Cour


func test_decor_dresses_the_periphery() -> void:
	var decor := arena.get_node("Terrain/Decor")
	assert_object(decor.get_node_or_null("Generated")).is_not_null()
	assert_int(decor.get_node("Generated").get_child_count()).is_greater(4)


func test_hero_starts_south_on_the_flagstones() -> void:
	var p := (arena.get_node("Player") as Node3D).global_position
	assert_float(p.z).is_greater(5.0)
	assert_float(absf(p.x)).is_less(1.0)


func test_wall_blocks_a_ray_at_the_edge_of_the_court() -> void:
	var space := (arena as Node3D).get_world_3d().direct_space_state
	var q := PhysicsRayQueryParameters3D.create(Vector3(20, 1, 0), Vector3(28, 1, 0))
	var hit := space.intersect_ray(q)
	assert_bool(hit.is_empty()).is_false()
	assert_float((hit["position"] as Vector3).x).is_equal_approx(24.0, 0.05)


func test_safe_respawn_point_stays_inside_the_wall() -> void:
	var p: Vector3 = arena.get_node("MatchServer").call("safe_point")
	assert_float(maxf(absf(p.x), absf(p.z))).is_less(24.0)


## Un ennemi poussé derrière le muret est ramené dans la cour après `escape_delay` secondes, sans perdre sa vie.
func test_enemy_stuck_behind_the_wall_is_brought_back_in_the_court() -> void:
	var waves := arena.get_node("WaveManager")
	var cfg: Dictionary = waves.get("cfg")
	waves.call("_spawn_enemy", {"type": "faucheur", "elite": false, "affix": ""}, Vector3(0, 0, -15))
	var enemy: Node3D = waves.get_children().filter(func(n: Node) -> bool: return n.is_in_group("enemy")).back()
	enemy.global_position = Vector3(27.0, 0.3, 0.0)   # dans une alcôve, derrière le muret est
	var frames := ceili((float(cfg["escape_delay"]) + 0.5) * Engine.physics_ticks_per_second)
	for i in frames:
		await get_tree().physics_frame
	assert_bool(is_instance_valid(enemy)).is_true()
	assert_float(absf(enemy.global_position.x)).is_less_equal(float(cfg["arena_half_size"]) + 0.01)


## Bug du 2026-12-04 (Juan David : « l'ennemi était bloqué dans le mur et glitchait », Faucheur derrière le
## garde-corps) : une mêlée de Faucheurs plaquée au muret est repoussée fort (80 m/s) ; à 1 m d'épaisseur, la collision
## était traversée (ennemis sortis à 29,5 m, dans l'alcôve). Le filet de sécurité des vagues est coupé ici : c'est le
## muret lui-même qui doit tenir.
func test_wall_holds_a_crowd_knocked_hard_against_it() -> void:
	var waves := arena.get_node("WaveManager")
	waves.set_physics_process(false)
	(arena.get_node("Player") as Node3D).global_position = Vector3(10.0, 0.1, 0.0)
	var enemies: Array[Node3D] = []
	for i in 12:
		waves.call("_spawn_enemy", {"type": "faucheur", "elite": false, "affix": ""},
			Vector3(21.0 + (i % 3) * 0.6, 0.0, -3.0 + i * 0.5))
	for n: Node in waves.get_children():
		if n.is_in_group("enemy"):
			enemies.append(n as Node3D)
	assert_int(enemies.size()).is_equal(12)
	var worst := 0.0
	for t in 300:
		if t % 20 == 0:
			for e in enemies:
				if is_instance_valid(e):
					e.set("_knockback", Vector3(80.0, 0.0, 0.0))
		await get_tree().physics_frame
		for e in enemies:
			if is_instance_valid(e):
				worst = maxf(worst, e.global_position.x)
	# face intérieure du muret à 24 m : un centre d'ennemi n'y entre pas de plus de deux rayons (0,9 m)
	assert_float(worst).override_failure_message("ennemi passé dans le muret : x = %.2f" % worst).is_less(24.0 + 0.9)
	for e in enemies:
		assert_bool(is_instance_valid(e) and not bool(e.get("is_dead"))).is_true()


## Budget de performance : en partie, les petites boîtes du décor sont fusionnées par matériau (des centaines d'appels de
## dessin en moins) ; les ogives faites à la main ne sont pas fusionnées (elles disparaissaient : capture du 2026-12-03).
func test_decor_boxes_are_merged_and_the_gothic_arches_kept() -> void:
	var generated := arena.get_node("Terrain/Decor/Generated")
	var meshes := generated.find_children("*", "MeshInstance3D", true, false)
	# sauf les pièces marquées `no_merge` (fond et voûte de la porte de forge : la fusion perd les UV du dégradé)
	var primitives := meshes.filter(func(n: Node) -> bool: return (n as MeshInstance3D).mesh is PrimitiveMesh \
		and not n.has_meta(&"no_merge"))
	var arches := meshes.filter(func(n: Node) -> bool: return (n as MeshInstance3D).mesh is ArrayMesh \
		and not n.is_in_group("fonderie_merged"))
	assert_int(primitives.size()).is_equal(0)
	assert_int(arches.size()).is_greater_equal(4 * 6)   # au moins une ogive par travée, 6 travées par côté
	assert_int(meshes.size()).is_less(200)


## Relecture du 2026-12-03 : deux points de la grille de réapparition (`safe_point`) tombaient dans les socles. Avec
## `respawn_probe`, ils sont écartés. Scénario : un allié vivant se tient près du socle ouest ; sans le test du décor, le
## point le plus proche de lui est (-9,75 ; 0), dans le socle.
func test_respawn_never_lands_inside_a_plinth() -> void:
	var server := arena.get_node("MatchServer")
	assert_bool(bool(server.call("_respawn_point_free", Vector3(-9.75, 0.1, 0.0)))).is_false()
	assert_bool(bool(server.call("_respawn_point_free", Vector3(9.75, 0.1, -9.75)))).is_false()
	assert_bool(bool(server.call("_respawn_point_free", Vector3(0.0, 0.1, 0.0)))).is_true()
	(arena.get_node("Player") as Node3D).global_position = Vector3(-14.0, 0.1, 0.5)
	await get_tree().physics_frame
	var p: Vector3 = server.call("safe_point")
	for body: Node in get_tree().get_nodes_in_group("fonderie_plinth"):
		var c := (body as Node3D).global_position
		assert_float(Vector2(p.x - c.x, p.z - c.z).length()).override_failure_message(str(p)).is_greater(3.2)
