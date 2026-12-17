extends GdUnitTestSuite
## Story PVP-LOT3 : dans la vraie arène du Débordement, le directeur pousse la pression de chaque moitié (monstres
## vivants pondérés / seuil) à sa Foreuse, dont la carotte monte ; les règles et les signaux de la Foreuse ne changent pas.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

const CLOCK := 100.0
const FRAMES := 30

var arena: Node
var fixture: RefCounted


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", [], "solo")


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")
	PvpHeroCombat.reset_match_state()


func test_director_pushes_half_pressure_to_each_foreuse() -> void:
	# Arrange
	arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	arena.set("pvp_clock_offset_s", CLOCK)
	add_child(arena)
	await Fixture.wait_heroes(get_tree(), arena.get_node("MatchServer"), 4)
	var director: Node = arena.get_node("DebordementDirector")
	# Act
	for i in FRAMES:
		await get_tree().process_frame
	# Assert
	for team: String in ["rouge", "bleu"]:
		var f: Node = director.call("foreuse", team)
		var expected := float(director.call("pressure", team))
		assert_object(f.get("look")).is_not_null()
		assert_float(float(f.get("pressure"))).is_equal_approx(expected, 0.2)
		assert_float(float(director.call("pressure", team))).is_equal_approx(
			float(director.call("weighted_alive", team)) / float(director.call("overflow_threshold_now")), 0.0001)
		assert_bool(f.has_signal("health_changed") and f.has_signal("hit_by_hero") and f.has_signal("destroyed")).is_true()
