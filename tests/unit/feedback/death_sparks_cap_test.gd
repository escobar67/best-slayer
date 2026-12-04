extends GdUnitTestSuite
## Audit point 49 (2026-12-04) : les gerbes de mort passent par le réservoir GPU FxBursts (plus un nœud ImpactSparks
## par mort) ; Fx.pillar, Fx.beam et Fx.nova comptent au plafond d'effets comme les autres.

const FeedbackService := preload("res://src/core/feedback_service.gd")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const Fx := preload("res://src/core/fx.gd")
const GameData := preload("res://src/core/game_data.gd")

const DEATHS := 30

var _saved_cap := -1


## Ennemi minimal : les champs lus par FeedbackService._on_killed.
class Victim extends Node3D:
	var is_elite := false
	var _base_color := Color(0.8, 0.3, 0.2)
	var _visual_scale := 1.0


## Budget de lisibilité saturé : refuse tout effet et compte les demandes.
class RefusingBudget extends RefCounted:
	var calls := 0

	func register(_priority: int, _now_s: float, _duration_s: float) -> float:
		calls += 1
		return 0.0

	func update(_now_s: float) -> int:
		return 2


func before_test() -> void:
	_saved_cap = Fx._cap


func after_test() -> void:
	Fx._cap = _saved_cap


func _arena() -> Node3D:
	var arena: Node3D = auto_free(Node3D.new())
	get_tree().root.add_child(arena)
	return arena


func _spark_nodes(root: Node) -> int:
	var n := 0
	for c in root.find_children("*", "MeshInstance3D", true, false):
		if c.get_script() == ImpactSparks:
			n += 1
	return n


func test_thirty_simultaneous_deaths_create_no_cpu_spark_nodes() -> void:
	var arena := _arena()
	var fb: Node = auto_free(FeedbackService.new())
	fb.cfg = GameData.get_domain("feedback")
	for i in DEATHS:
		var v := Victim.new()
		arena.add_child(v)
		v.global_position = Vector3(float(i), 0.0, 0.0)
		fb.call("_on_killed", v, null)
	assert_int(_spark_nodes(arena)).is_equal(0)
	# Le réservoir GPU reste borné (au plus POOL_MAX émetteurs par type, ici étincelles seules)
	assert_int(FxBursts.pool_size(arena)).is_less_equal(FxBursts.POOL_MAX * FxBursts.PRESETS.size())


func test_pillar_counts_in_fx_budget_and_stops_at_cap() -> void:
	var arena := _arena()
	var before := Fx.alive_count()
	Fx._cap = before + 100
	Fx.pillar(arena, Vector3.ZERO, Color.WHITE)
	assert_int(Fx.alive_count()).is_equal(before + 1)
	Fx._cap = Fx.alive_count()
	var children := arena.get_child_count()
	Fx.pillar(arena, Vector3.ZERO, Color.WHITE)
	assert_int(arena.get_child_count()).is_equal(children)


func test_beam_and_nova_count_in_fx_budget_and_stop_at_cap() -> void:
	var arena := _arena()
	var before := Fx.alive_count()
	Fx._cap = before + 100
	Fx.beam(arena, Vector3.ZERO, Vector3(3, 0, 0), Color.WHITE)
	assert_int(Fx.alive_count()).is_equal(before + 1)
	Fx.nova(arena, Vector3.ZERO, 3.0, Color.WHITE, 7)
	assert_int(Fx.alive_count()).is_greater(before + 1)
	assert_int(Fx.alive_count()).is_less_equal(before + 8)
	Fx._cap = Fx.alive_count()
	var children := arena.get_child_count()
	Fx.nova(arena, Vector3.ZERO, 3.0, Color.WHITE, 7)
	Fx.beam(arena, Vector3.ZERO, Vector3(3, 0, 0), Color.WHITE)
	assert_int(arena.get_child_count()).is_equal(children)


func test_pillar_beam_and_nova_obey_the_readability_budget() -> void:
	var arena := _arena()
	var fb := get_tree().root.get_node_or_null("Feedback")
	assert_object(fb).is_not_null()
	var saved: RefCounted = fb.get("_readability")
	var refusing := RefusingBudget.new()
	fb.set("_readability", refusing)
	Fx._cap = Fx.alive_count() + 100
	Fx.pillar(arena, Vector3.ZERO, Color.WHITE)
	Fx.beam(arena, Vector3.ZERO, Vector3(3, 0, 0), Color.WHITE)
	Fx.nova(arena, Vector3.ZERO, 3.0, Color.WHITE, 7)
	fb.set("_readability", saved)
	assert_int(arena.get_child_count()).is_equal(0)
	# Une demande par effet : la nova passe une seule fois au budget, pas une fois par éclair
	assert_int(refusing.calls).is_equal(3)
