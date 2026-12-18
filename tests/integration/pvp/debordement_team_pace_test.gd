extends GdUnitTestSuite
## Débordement au rythme des équipes (choix de Juan David du 2026-12-18) : une moitié vidée reçoit sa vague suivante
## après la courte pause, sans attendre l'autre ; les deux équipes reçoivent la même vague.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

## Attente maximale du début de la vague 1 (ticks : prép. 5 s + marge).
const START_TICKS := 600
## Ticks de la pause après le ménage, plus une marge.
const MARGIN_TICKS := 30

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


func _pacer() -> RefCounted:
	arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await Fixture.wait_heroes(get_tree(), arena.get_node("MatchServer"), 4)
	var wm: Node = arena.get_node("DebordementDirector").get("wave_manager")
	for i in START_TICKS:
		await get_tree().physics_frame
		if wm.get("pacer") != null and int((wm.get("pacer").get("wave") as Dictionary)["rouge"]) >= 1:
			break
	return wm.get("pacer")


func _clear_half(zone: String) -> void:
	var p: RefCounted = arena.get_node("DebordementDirector").get("wave_manager").get("pacer")
	(p.get("queue") as Dictionary)[zone] = []
	for e: Node in get_tree().get_nodes_in_group("enemy"):
		if str(e.get_meta("pvp_zone", "")) == zone:
			e.free()


func _types(list: Array) -> Array:
	return list.map(func(e: Dictionary) -> String: return "%s/%s/%s" % [e["type"], e["elite"], e.get("affix", "")])


func test_a_cleared_half_moves_on_without_the_other() -> void:
	var p: RefCounted = await _pacer()
	assert_object(p).override_failure_message("le Débordement n'a pas de rythme par équipe").is_not_null()
	var wave: Dictionary = p.get("wave")
	assert_int(int(wave["rouge"])).is_equal(1)
	assert_int(int(wave["bleu"])).is_equal(1)
	var ticks := int(ceil(float(p.call("early_break")) * Engine.physics_ticks_per_second)) + MARGIN_TICKS
	for i in ticks:
		_clear_half("rouge")
		await get_tree().physics_frame
		if int(wave["rouge"]) >= 2:
			break
	assert_int(int(wave["rouge"])).override_failure_message("la moitié vidée attend encore l'horloge").is_equal(2)
	assert_int(int(wave["bleu"])).is_equal(1)


func test_both_teams_receive_the_same_wave() -> void:
	var p: RefCounted = await _pacer()
	p.call("_next", "rouge")
	var drawn: Array = (p.get("_drawn") as Array)[1]["queue"]
	p.call("_next", "bleu")
	assert_array(_types((p.get("queue") as Dictionary)["bleu"])).is_equal(_types(drawn))
	assert_int((p.get("_drawn") as Array).size()).is_equal(2)   # tirée une seule fois
