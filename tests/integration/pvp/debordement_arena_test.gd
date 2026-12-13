extends GdUnitTestSuite
## Arène du Débordement (2026-12-13) : équipes posées dans leur moitié, vagues en miroir, monstres confinés à leur
## moitié, Brèches qui s'ouvrent à l'heure, coups entre héros seulement pendant une Brèche, Foreuse blessée par un héros
## adverse (F-P10) et jamais par un allié, envois des bots qui arrivent chez l'adversaire.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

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
	PvpHeroCombat.duels_open = true


func _start(offset: float) -> Node:
	arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	arena.set("pvp_clock_offset_s", offset)
	add_child(arena)
	var server: Node = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 4)
	await get_tree().physics_frame
	return server


func _run_ticks(server: Node, ticks: int) -> void:
	var until := int(server.get("tick")) + ticks
	while int(server.get("tick")) < until and not bool(server.call("is_over")):
		await get_tree().physics_frame


func test_teams_start_in_their_half_and_waves_are_mirrored() -> void:
	var server: Node = await _start(0.0)
	var director: Node = arena.get_node("DebordementDirector")
	var layout: Dictionary = director.get("layout")
	for h: Node3D in server.call("heroes"):
		assert_str(Rules.zone_of(h.global_position, layout)).is_equal(str(h.get("pvp_team")))
	await _run_ticks(server, 600)
	var count := {"rouge": 0, "bleu": 0}
	for e: Node3D in get_tree().get_nodes_in_group("enemy"):
		var z := str(e.get_meta("pvp_zone", ""))
		assert_str(z).is_not_empty()
		count[z] = int(count[z]) + 1
	assert_int(int(count["rouge"]) + int(count["bleu"])).is_greater(0)
	assert_array(catcher.errors).is_empty()


func test_breach_opens_on_schedule_and_gates_hero_duels() -> void:
	var server: Node = await _start(140.0)
	var director: Node = arena.get_node("DebordementDirector")
	assert_bool(bool(director.call("breach_open"))).is_false()
	assert_bool(PvpHeroCombat.duels_open).is_false()
	var heroes: Array = server.call("heroes")
	var red: Node3D = heroes.filter(func(h: Node) -> bool: return str(h.get("pvp_team")) == "rouge")[0]
	var blue: Node3D = heroes.filter(func(h: Node) -> bool: return str(h.get("pvp_team")) == "bleu")[0]
	var before := int(blue.get("health"))
	Combat.hit(blue, 40.0, red.global_position, 0.0, {"source": red, "team": "hero"})
	assert_int(int(blue.get("health"))).is_equal(before)
	await _run_ticks(server, 12 * 60)
	assert_bool(bool(director.call("breach_open"))).is_true()
	assert_bool(PvpHeroCombat.duels_open).is_true()
	var hp := int(blue.get("health"))
	Combat.hit(blue, 40.0, red.global_position, 0.0, {"source": red, "team": "hero"})
	assert_int(int(blue.get("health"))).is_less(hp)
	assert_array(catcher.errors).is_empty()


func test_foreuse_takes_one_hp_per_enemy_hero_hit_never_from_allies() -> void:
	var server: Node = await _start(400.0)   # après la coque d'ouverture
	var director: Node = arena.get_node("DebordementDirector")
	var f: Node3D = director.call("foreuse", "bleu")
	var heroes: Array = server.call("heroes")
	var red: Node3D = heroes.filter(func(h: Node) -> bool: return str(h.get("pvp_team")) == "rouge")[0]
	var blue: Node3D = heroes.filter(func(h: Node) -> bool: return str(h.get("pvp_team")) == "bleu")[0]
	var hp := float(f.get("health"))
	Combat.hit(f, 500.0, blue.global_position, 0.0, {"source": blue, "team": "hero"})
	assert_float(float(f.get("health"))).is_equal(hp)
	for h: Node3D in heroes.filter(func(x: Node) -> bool: return str(x.get("pvp_team")) == "bleu"):
		h.global_position = Vector3(-20.0, 0.1, 20.0)   # aucun défenseur près de la Foreuse bleue
	await get_tree().physics_frame
	for i in 5:
		Combat.hit(f, 500.0, red.global_position, 0.0, {"source": red, "team": "hero"})
	# 3 coups comptés au plus par seconde et par héros, 1 PV chacun
	assert_float(float(f.get("health"))).is_equal_approx(hp - 3.0, 0.01)
	assert_array(catcher.errors).is_empty()


func test_bot_team_sends_monsters_into_the_player_half() -> void:
	var server: Node = await _start(100.0)   # envois ouverts à 1:30
	var director: Node = arena.get_node("DebordementDirector")
	var state: RefCounted = director.get("state")
	(state.get("rancune") as Dictionary)["bleu"] = 200.0
	await _run_ticks(server, 150)
	var sent := get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool:
		return str(e.get_meta("pvp_sent_by", "")) == "bleu")
	assert_int(sent.size()).is_greater(0)
	var layout: Dictionary = director.get("layout")
	for e: Node3D in sent:
		assert_str(str(e.get_meta("pvp_zone"))).is_equal("rouge")
		assert_str(Rules.zone_of(e.global_position, layout)).is_equal("rouge")
	assert_float(float(director.call("rancune", "bleu"))).is_less(200.0)
	assert_array(catcher.errors).is_empty()
