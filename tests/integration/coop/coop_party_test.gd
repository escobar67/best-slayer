extends GdUnitTestSuite
## Plan multijoueur E03a : plusieurs héros dans UNE partie sur un PC, sans réseau. Le directeur de vagues crée les
## héros de MatchSettings.players avant l'inscription de MatchServer.start ; seul le héros local lit le clavier et
## possède la caméra courante, même s'il n'occupe pas l'emplacement 1.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const WaveManagerScript := preload("res://src/gameplay/waves/wave_manager.gd")
const GameData := preload("res://src/core/game_data.gd")
const LootPickup := preload("res://src/gameplay/economy/loot_pickup.gd")
const Rng := preload("res://src/core/rng.gd")

var fixture: RefCounted
var arena: Node
var server: Node


func before_test() -> void:
	fixture = Fixture.new()


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _start_arena(players: Array, team_mode: String) -> void:
	fixture.call("begin", players, team_mode)
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, players.size())


func _slots() -> Array:
	var out: Array = []
	for h: Node in server.call("heroes"):
		out.append(int(server.call("slot_of_hero", h)))
	out.sort()
	return out


func test_two_hero_match_registers_slots_one_and_two() -> void:
	# Arrange / Act
	await _start_arena(Fixture.party(1, 1, false), "coop")
	# Assert
	assert_int((server.call("heroes") as Array).size()).is_equal(2)
	assert_array(_slots()).is_equal([1, 2])
	assert_str(str(server.get("team_mode"))).is_equal("coop")
	var second: Node = server.call("hero_in_slot", 2)
	assert_str(str(second.get("hero_id"))).is_equal("breche")
	assert_bool(bool(second.get("is_local"))).is_false()
	assert_object(second.get_node_or_null("LocalInput")).is_null()


func test_local_hero_in_slot_two_keeps_the_current_camera() -> void:
	# Arrange / Act : le héros local (nœud Player) est en emplacement 2, l'autre héros en emplacement 1
	await _start_arena(Fixture.party(2, 1, false), "coop")
	var local: Node = arena.get_node("Player")
	# Assert
	assert_int(int(server.call("slot_of_hero", local))).is_equal(2)
	assert_object(server.call("hero_in_slot", 1)).is_not_same(local)
	assert_object(get_viewport().get_camera_3d()).is_same(local.get("camera"))
	assert_object(Feedback.local_hero()).is_same(local)
	assert_int(Feedback.local_slot()).is_equal(2)


func test_loot_owner_follows_slot_not_registration_order() -> void:
	# Arrange : le héros local, inscrit le premier, occupe l'emplacement 2 ; l'autre héros l'emplacement 1
	await _start_arena(Fixture.party(2, 1, false), "coop")
	var local: Node = arena.get_node("Player")
	# Act : un lot d'or pour l'emplacement 2
	var made: Array = LootPickup.spawn(arena, Vector3(0.0, 0.5, 6.0), {"gold": 5}, server, 2)
	# Assert : il appartient au héros de l'emplacement 2 (le local), pas au 2e inscrit
	assert_int(made.size()).is_greater(0)
	assert_object(made[0].call("_owner_hero")).is_same(local)


func test_party_heroes_spawn_at_least_two_meters_apart() -> void:
	# Arrange / Act
	await _start_arena(Fixture.party(1, 3, false), "coop")
	var heroes: Array = server.call("heroes")
	# Assert
	assert_int(heroes.size()).is_equal(4)
	for i in heroes.size():
		for j in range(i + 1, heroes.size()):
			var a: Vector3 = (heroes[i] as Node3D).global_position
			var b: Vector3 = (heroes[j] as Node3D).global_position
			assert_float(Vector2(a.x - b.x, a.z - b.z).length()).is_greater_equal(2.0)


func test_coop_spawn_points_are_spaced_from_data_radius() -> void:
	# Arrange
	var radius := float(GameData.get_domain("arena_waves").get("coop_hero_spawn_radius", 0.0))
	# Act
	var points: Array[Vector3] = WaveManagerScript.coop_spawn_points(Vector3.ZERO, 3, radius)
	points.append(Vector3.ZERO)
	# Assert
	assert_float(radius).is_greater_equal(2.0)
	for i in points.size():
		for j in range(i + 1, points.size()):
			assert_float(points[i].distance_to(points[j])).is_greater_equal(2.0)


func test_remote_hero_entering_first_does_not_keep_the_camera() -> void:
	# Arrange : un héros distant entre dans l'arbre AVANT le héros local (ordre de connexion quelconque)
	var root: Node3D = auto_free(Node3D.new())
	add_child(root)
	var remote := (load(Fixture.PLAYER_SCENE) as PackedScene).instantiate()
	remote.set("is_local", false)
	root.add_child(remote)
	var local := (load(Fixture.PLAYER_SCENE) as PackedScene).instantiate()
	# Act
	root.add_child(local)
	await get_tree().process_frame
	# Assert
	assert_object(get_viewport().get_camera_3d()).is_same(local.get("camera"))
	assert_object(remote.get_node_or_null("LocalInput")).is_null()
	assert_object(local.get_node_or_null("LocalInput")).is_not_null()


func test_solo_match_without_players_keeps_a_single_hero() -> void:
	# Arrange / Act : liste vide = solo classique
	await _start_arena([], "solo")
	await get_tree().physics_frame
	# Assert
	assert_int((server.call("heroes") as Array).size()).is_equal(1)
	assert_str(str(server.get("team_mode"))).is_equal("solo")
	assert_object(server.call("hero_in_slot", 1)).is_same(arena.get_node("Player"))


func test_invalid_player_lists_fall_back_to_solo() -> void:
	# Arrange
	var local := {"slot": 1, "hero_id": "fantassin", "is_local": true, "bot": false}
	var bot := {"slot": 2, "hero_id": "breche", "is_local": false, "bot": true}
	var cases := {
		"emplacement en double": [local, {"slot": 1, "hero_id": "breche", "is_local": false, "bot": true}],
		"emplacement hors bornes": [local, {"slot": 5, "hero_id": "breche", "is_local": false, "bot": true}],
		"deux locaux": [local, {"slot": 2, "hero_id": "breche", "is_local": true, "bot": false}],
		"cinq joueurs": [local, bot, {"slot": 3}, {"slot": 4}, {"slot": 4}],
		"pas un dictionnaire": [local, 2],
	}
	# Act / Assert
	for label: String in cases:
		assert_array(WaveManagerScript.normalize_players(cases[label])).override_failure_message(label).is_empty()
	assert_array(WaveManagerScript.normalize_players([local, bot])).has_size(2)


func test_coop_match_with_one_hero_cannot_be_suspended() -> void:
	# Arrange / Act : partie coop dont un seul héros est présent (le mode décide, pas le nombre de héros)
	await _start_arena(Fixture.party(1, 0, false), "coop")
	await get_tree().physics_frame
	var director: Node = arena.get_node("WaveManager")
	# Assert
	assert_int((server.call("heroes") as Array).size()).is_equal(1)
	assert_str(str(server.get("team_mode"))).is_equal("coop")
	assert_bool(bool(director.call("can_suspend"))).is_false()


func test_resume_ignores_the_player_list() -> void:
	# Arrange : une reprise de partie suspendue ne décrit qu'un solo (GDD Profil R13)
	var players := Fixture.party(1, 1, false)
	# Act / Assert
	assert_array(WaveManagerScript.party_for(players, {"difficulty": "normal"})).is_empty()
	assert_array(WaveManagerScript.party_for(players, {})).has_size(2)


func test_party_hero_is_moved_out_of_an_obstacle() -> void:
	# Arrange : un bloc posé exactement sur le premier point de l'anneau (3 m à l'est du héros local)
	var players := Fixture.party(1, 1, false)
	fixture.call("begin", players, "coop")
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	var block := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(2.0, 2.0, 2.0)
	shape.shape = box
	block.add_child(shape)
	block.position = Vector3(3.0, 1.0, 0.0)
	arena.add_child(block)
	# Act
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 2)
	var hero := server.call("hero_in_slot", 2) as Node3D
	var probe := hero.get_node("CollisionShape3D") as CollisionShape3D
	# Assert : hors du bloc et au sol (pas hissé dessus), et à ≥ 2 m du héros local
	assert_float(hero.global_position.y).is_less(1.0)
	var on_block := absf(hero.global_position.x - 3.0) < 1.5 and absf(hero.global_position.z) < 1.5
	assert_bool(on_block).is_false()
	assert_bool(WaveManagerScript.spawn_point_free(hero.get_world_3d().direct_space_state, hero.global_position,
		probe.shape, probe.position)).is_true()
	var local := arena.get_node("Player") as Node3D
	assert_float(Vector2(hero.global_position.x - local.global_position.x,
		hero.global_position.z - local.global_position.z).length()).is_greater_equal(2.0)


func test_fonderie_hero_markers_are_free_spawn_points() -> void:
	# Arrange : la Fonderie (scène de test du premier biome) et ses repères d'apparition Hero1 à Hero4
	var scene := load("res://src/levels/fonderie/fonderie_test.tscn") as PackedScene
	var fonderie := scene.instantiate() as Node3D
	fonderie.set("spawn_tank", false)
	add_child(fonderie)
	await get_tree().physics_frame
	await get_tree().physics_frame
	var space := fonderie.get_world_3d().direct_space_state
	var probe := fonderie.get_node("Player/CollisionShape3D") as CollisionShape3D
	# Act / Assert : chaque repère est libre ; un socle (PlinthA) ne l'est pas
	for i in range(1, 5):
		var marker := fonderie.get_node("Markers/HeroSpawns/Hero%d" % i) as Node3D
		assert_bool(WaveManagerScript.spawn_point_free(space, marker.global_position, probe.shape, probe.position)) \
			.override_failure_message("Hero%d" % i).is_true()
	var plinth := fonderie.get_node("Geometry/PlinthA") as Node3D
	assert_bool(WaveManagerScript.spawn_point_free(space, Vector3(plinth.global_position.x, 0.0, plinth.global_position.z),
		probe.shape, probe.position)).is_false()
	fonderie.queue_free()
	await get_tree().process_frame


func test_restarting_the_match_connects_hero_death_once() -> void:
	# Arrange
	await _start_arena([], "solo")
	var hero: Node = arena.get_node("Player")
	var catcher := Fixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	# Act : start() rappelé sur les mêmes héros
	server.call("start", "complete", GameData.get_domain("arena_waves"), Fixture.SEED, "solo")
	OS.remove_logger(catcher)
	# Assert : aucune erreur « signal déjà connecté », une seule connexion
	assert_array(catcher.errors).is_empty()
	var count := 0
	for c: Dictionary in hero.get_signal_connection_list("died"):
		if (c["callable"] as Callable).get_object() == server:
			count += 1
	assert_int(count).is_equal(1)


func test_ui_of_a_new_arena_ignores_the_previous_arena_hero() -> void:
	# Arrange : une arène précédente encore dans l'arbre (libération demandée, pas encore faite)
	fixture.call("begin", [], "solo")
	var old := (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(old)
	await get_tree().physics_frame
	old.queue_free()
	# Act : la nouvelle arène se prépare dans la même image
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	var new_player: Node = arena.get_node("Player")
	# Assert
	assert_object(arena.get_node("LevelUpUI").get("_player")).is_same(new_player)
	assert_object(arena.get_node("HUD").get("_player")).is_same(new_player)
	await get_tree().process_frame
