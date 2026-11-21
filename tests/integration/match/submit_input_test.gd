extends GdUnitTestSuite
## Plan multijoueur E02a : ordre des ticks et point d'entrée `MatchServer.submit_input(slot, frame)`.
## - MatchServer avance son horloge avant les héros, quel que soit l'ordre des nœuds ;
## - une trame envoyée par submit_input est appliquée au tick suivant, sans tampon (solo et héros de l'hôte) ;
## - sans nouvelle trame, le héros répète la dernière direction mais jamais ses fronts montants (dash, saut).

const F := preload("res://src/gameplay/player/input_frame.gd")
const Rng := preload("res://src/core/rng.gd")

var arena: Node
var server: Node
var player: CharacterBody3D


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	server = arena.get_node("MatchServer")
	player = arena.get_node("Player") as CharacterBody3D
	player.set("is_local", false)
	player.set("_local_input", null)  # piloté seulement par submit_input


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_server_ticks_before_heroes_whatever_the_node_order() -> void:
	# Arrange : dans arena.tscn, Player est AVANT MatchServer dans l'arbre ; on enregistre le tick vu par le héros
	assert_int(player.get_index()).is_less(server.get_index())
	var seen: Array[int] = []
	var probe := Node.new()
	probe.process_physics_priority = int(player.process_physics_priority)
	var src := GDScript.new()
	src.source_code = "extends Node\nvar server: Node\nvar seen: Array[int]\nfunc _physics_process(_d: float) -> void:\n\tseen.append(int(server.tick))\n"
	src.reload()
	probe.set_script(src)
	probe.set("server", server)
	probe.set("seen", seen)
	arena.add_child(probe)
	arena.move_child(probe, 0)  # tout premier nœud de l'arène
	# Act
	var before: int = server.tick
	await get_tree().physics_frame
	# Assert : au premier tick observé, le serveur a déjà avancé
	assert_array(seen).is_not_empty()
	assert_int(seen[0]).is_equal(before + 1)
	assert_int(server.process_physics_priority).is_less(player.process_physics_priority)


func test_submit_input_applies_frame_on_next_tick_without_buffer() -> void:
	# Arrange
	var yaw := 0.7
	# Act
	var ok: bool = server.submit_input(1, F.make(0, Vector2(0.0, -1.0), yaw, F.ATTACK))
	var expected_tick: int = server.tick + 1
	await get_tree().physics_frame
	# Assert : appliquée au tick même où le serveur la range (délai 0 en solo)
	assert_bool(ok).is_true()
	var applied: RefCounted = player.get("last_frame")
	assert_int(applied.tick).is_equal(expected_tick)
	assert_bool(applied.has(F.ATTACK)).is_true()
	assert_float(applied.yaw).is_equal(yaw)


func test_submit_input_rejects_unknown_slot() -> void:
	assert_bool(server.submit_input(4, F.make(0, Vector2.ZERO, 0.0, 0))).is_false()


func test_missing_frame_repeats_last_direction_without_edges() -> void:
	# Arrange : une trame qui avance et dashe
	server.submit_input(1, F.make(0, Vector2(0.0, -1.0), 0.0, F.DASH, F.ATTACK))
	await get_tree().physics_frame
	# Act : aucune trame au tick suivant (paquet perdu)
	await get_tree().physics_frame
	# Assert : même direction et boutons tenus, aucun nouveau dash
	var repeated: RefCounted = player.get("last_frame")
	assert_vector(repeated.move).is_equal(Vector2(0.0, -1.0))
	assert_bool(repeated.is_held(F.ATTACK)).is_true()
	assert_bool(repeated.has(F.DASH)).is_false()
