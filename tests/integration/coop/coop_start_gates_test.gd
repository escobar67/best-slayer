extends GdUnitTestSuite
## Audit du 2026-12-04, point 75 (GDD Vagues & apparitions R9b ; ADR-0007 hasard à graine) : en coop, le directeur de
## vagues attend quelques images (héros à créer puis à poser) avant `MatchServer.start`. Pendant cette attente, la
## préparation tirait déjà les portes de la vague 1 dans `Rng.stream("spawns")` : erreur de script si aucune partie
## n'était semée, ou portes tirées avec la graine de la partie PRÉCÉDENTE (celle du hub). Les portes de la vague 1 ne
## doivent dépendre que de la graine de la partie, et aucun tirage ne doit avoir lieu avant elle.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")

var fixture: RefCounted
var arena: Node
var catcher: Fixture.ErrorCatcher


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", Fixture.party(1, 1, true), "coop")
	catcher = Fixture.ErrorCatcher.new()
	OS.add_logger(catcher)


func after_test() -> void:
	OS.remove_logger(catcher)
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


## Lance l'arène en coop à 2 héros après avoir laissé `Rng` dans l'état donné (graine `stale` d'une partie précédente,
## 0 : aucune partie). Relève, image par image, si des portes ont été tirées alors que la partie n'était pas encore
## démarrée (`MatchServer.master_seed` encore à 0), et renvoie les portes de la vague 1 une fois la partie démarrée.
func _first_gates(stale: int, early: Array) -> Array:
	if stale != 0:
		Rng.begin_match(stale)
	else:
		Rng.end_match()
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	var wm := arena.get_node("WaveManager")
	for i in 12:
		await get_tree().physics_frame
		var server: Node = wm.get("server")
		if server != null and int(server.get("master_seed")) == 0 and not (wm.get("_next_gate_ids") as Array).is_empty():
			early.append(i)
	return (wm.get("_next_gate_ids") as Array).duplicate()


func test_no_gate_drawn_before_the_match_seed_after_the_hub() -> void:
	# Arrange / Act : le hasard porte encore la graine de présentation du hub (retour du hub vers une coop locale)
	var early: Array = []
	var gates := await _first_gates(20261108, early)
	# Assert : aucune porte tirée avant `MatchServer.start`, portes de la vague 1 tirées ensuite
	assert_array(early).is_empty()
	assert_array(gates).is_not_empty()
	assert_array(catcher.errors).is_empty()


func test_no_draw_before_the_match_is_seeded() -> void:
	# Arrange / Act : aucune partie semée avant le chargement (lancement direct, audit coop)
	var early: Array = []
	var gates := await _first_gates(0, early)
	# Assert : pas d'erreur « Rng.stream : aucune partie en cours » ni d'appel sur un flux nul
	assert_array(catcher.errors).is_empty()
	assert_array(gates).is_not_empty()
