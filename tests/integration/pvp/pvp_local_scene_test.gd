extends GdUnitTestSuite
## Scène « Débordement local » : 2v2 de bots autour du joueur, équipes de PvP posées, rien ne plante pendant une courte partie.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")

var arena: Node
var fixture: RefCounted
var catcher: Fixture.ErrorCatcher


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", [], "solo")
	catcher = Fixture.ErrorCatcher.new()
	OS.add_logger(catcher)


func after_test() -> void:
	OS.remove_logger(catcher)
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")
	HitQuery.pvp_active = false


func test_two_vs_two_scene_sets_teams_and_runs_ten_seconds() -> void:
	arena = (load("res://src/levels/arena/pvp_local_test.tscn") as PackedScene).instantiate()
	add_child(arena)
	var server: Node = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 4)
	var teams := {}
	for h: Node3D in server.call("heroes"):
		var t := str(h.get("pvp_team"))
		teams[t] = int(teams.get(t, 0)) + 1
	assert_int(int(teams.get("rouge", 0))).is_equal(2)
	assert_int(int(teams.get("bleu", 0))).is_equal(2)
	assert_str(str(server.get("team_mode"))).is_equal("pvp")
	while int(server.get("tick")) < 600 and not bool(server.call("is_over")):
		await get_tree().physics_frame
	assert_array(catcher.errors).is_empty()
