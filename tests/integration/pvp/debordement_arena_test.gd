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

## Images de physique laissées à un bot pour finir une esquive avant un coup d'essai.
const INVULNERABLE_WAIT_FRAMES := 120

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
	# Le bot bleu peut être en pleine esquive (invulnérable) à cet instant précis : on attend la fin de l'esquive
	# (PVP-LOT3 : la nouvelle collision de la Foreuse a décalé les trajets des bots, le coup tombait sur une esquive)
	for i in INVULNERABLE_WAIT_FRAMES:
		if not bool((blue.call("combat_profile") as Dictionary).get("invulnerable", false)):
			break
		await get_tree().physics_frame
	var hp := int(blue.get("health"))
	Combat.hit(blue, 40.0, red.global_position, 0.0, {"source": red, "team": "hero"})
	assert_int(int(blue.get("health"))).is_less(hp)
	assert_array(catcher.errors).is_empty()


func test_foreuse_takes_one_hp_per_enemy_hero_hit_never_from_allies() -> void:
	var server: Node = await _start(520.0)   # après la coque d'ouverture, en pleine Brèche (8:30 à 9:15)
	var director: Node = arena.get_node("DebordementDirector")
	await _run_ticks(server, 2)   # le directeur ouvre les Brèches : seule fenêtre où la Foreuse se frappe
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
	# `hits_per_s` coups comptés au plus par seconde et par héros, `hero_hit_loss` PV chacun (F-P10)
	var fcfg: Dictionary = (director.get("deb") as Dictionary)["foreuse"]
	assert_int(int(fcfg["hits_per_s"])).is_less(5)
	assert_float(float(f.get("health"))).is_equal_approx(hp - float(fcfg["hits_per_s"]) * float(fcfg["hero_hit_loss"]), 0.01)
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


func test_centre_boss_rises_at_11_30_and_rewards_the_team_with_most_damage() -> void:
	var server: Node = await _start(686.0)
	var director: Node = arena.get_node("DebordementDirector")
	var cb: Node = director.get("centre_boss")
	await _run_ticks(server, 6 * 60)
	assert_bool(bool(director.call("breach_open"))).is_true()
	assert_bool(bool(cb.call("alive"))).is_true()
	var boss: Node3D = cb.get("boss")
	assert_str(str(boss.get_meta("pvp_zone"))).is_equal("centre")
	assert_float(Vector2(boss.global_position.x, boss.global_position.z).length()).is_less(2.0)
	var heroes: Array = server.call("heroes")
	var red: Node3D = heroes.filter(func(h: Node) -> bool: return str(h.get("pvp_team")) == "rouge")[0]
	var blue: Node3D = heroes.filter(func(h: Node) -> bool: return str(h.get("pvp_team")) == "bleu")[0]
	var f: Node = director.call("foreuse", "bleu")
	f.call("lose", 200.0, 900.0)
	var f_before := float(f.get("health"))
	var r_before := float(director.call("rancune", "bleu"))
	# L'entrée du boss attend qu'un héros descende dans la fosse
	red.global_position = Vector3(-4.0, 0.1, 0.0)
	blue.global_position = Vector3(4.0, 0.1, 0.0)
	await _run_ticks(server, int(float(boss.get("boss").get("intro_time", 2.0)) * 60.0) + 30)
	Combat.hit(boss, 100.0, red.global_position, 0.0, {"source": red, "team": "hero"})
	var guard := 0
	while bool(cb.call("alive")) and guard < 30 * 60:   # paliers de phase : le boss se relève avant de reprendre des coups
		if guard % 6 == 0:
			blue.global_position = Vector3(4.0, 0.1, 0.0)
			Combat.hit(boss, 1500.0, blue.global_position, 0.0, {"source": blue, "team": "hero"})
		guard += 1
		await get_tree().physics_frame
	assert_bool(bool(cb.call("alive"))).is_false()
	assert_float(float(director.call("rancune", "bleu"))).is_greater(r_before + 30.0)
	assert_float(float(f.get("health"))).is_greater(f_before)
	assert_array(catcher.errors).is_empty()


func test_centre_boss_withdraws_when_the_breaches_close() -> void:
	var server: Node = await _start(730.0)   # Brèche de 11:30 ouverte, fermeture à 12:15
	var director: Node = arena.get_node("DebordementDirector")
	var cb: Node = director.get("centre_boss")
	await _run_ticks(server, 30)
	assert_bool(bool(cb.call("alive"))).is_true()
	await _run_ticks(server, 8 * 60)
	assert_bool(bool(director.call("breach_open"))).is_false()
	assert_bool(bool(cb.call("alive"))).is_false()
	assert_float(float(director.call("rancune", "rouge")) + 0.0).is_less(1000.0)
	assert_array(catcher.errors).is_empty()
