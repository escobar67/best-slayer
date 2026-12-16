extends GdUnitTestSuite
## Malédictions et cadeau empoisonné du Débordement (GDD multijoueur-pvp.md D5, 2026-12-15) : Chair lourde (saut et dash
## ×0,8 sur l'équipe visée, puis levée), refus d'une malédiction déjà en cours, Brouillard qui fait tomber la Nuit néon
## chez le joueur maudit, cadeau posé chez l'adversaire, ouvert seulement par l'équipe visée, qui explose s'il est ignoré.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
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


func _start() -> Node:
	arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	arena.set("pvp_clock_offset_s", 100.0)   # envois ouverts à 1:30
	add_child(arena)
	var server: Node = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 4)
	await get_tree().physics_frame
	var director: Node = arena.get_node("DebordementDirector")
	director.set("auto_send_teams", [] as Array[String])
	return director


func _ticks(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


func _team(director: Node, team: String) -> Array:
	return (director.get("server").call("heroes") as Array).filter(func(h: Node) -> bool: return str(h.get("pvp_team")) == team)


func _expire(director: Node, team: String, kind: String) -> void:
	((director.get("curses") as Dictionary)[team][kind] as Dictionary)["until"] = float(director.call("clock")) - 1.0


func test_heavy_flesh_slows_jump_and_dash_of_the_target_then_lifts() -> void:
	var director: Node = await _start()
	((director.get("state") as RefCounted).get("rancune") as Dictionary)["rouge"] = 200.0
	var r: Dictionary = director.call("request_send", "rouge", "curse_heavy")
	assert_bool(bool(r["ok"])).is_true()
	await _ticks(2)
	for h: Node in _team(director, "bleu"):
		assert_float(float(h.call("stat", "dash_speed_mult"))).is_equal_approx(0.8, 0.001)
		assert_float(float(h.call("stat", "jump_velocity_mult"))).is_equal_approx(0.8, 0.001)
		assert_object(h.get_node_or_null("Body/HeavyCurseFx")).is_not_null()
	for h: Node in _team(director, "rouge"):
		assert_float(float(h.call("stat", "dash_speed_mult"))).is_equal_approx(1.0, 0.001)
	# Une 2e Chair lourde sur une équipe déjà maudite est refusée
	director.set("_last_send", {"rouge": -INF, "bleu": -INF})
	var again: Dictionary = director.call("request_send", "rouge", "curse_heavy")
	assert_str(str(again.get("reason", ""))).is_equal("active")
	_expire(director, "bleu", "curse_heavy")
	await _ticks(3)
	assert_bool(bool(director.call("curse_active", "bleu", "curse_heavy"))).is_false()
	for h: Node in _team(director, "bleu"):
		assert_float(float(h.call("stat", "dash_speed_mult"))).is_equal_approx(1.0, 0.001)
	await _ticks(2)
	for h: Node in _team(director, "bleu"):
		assert_object(h.get_node_or_null("Body/HeavyCurseFx")).is_null()
	assert_array(catcher.errors).is_empty()


func test_fog_brings_neon_night_to_the_cursed_local_player_only() -> void:
	var director: Node = await _start()
	var nights := get_tree().get_nodes_in_group("neon_night")
	assert_int(nights.size()).is_greater(0)
	var state: RefCounted = director.get("state")
	(state.get("rancune") as Dictionary)["rouge"] = 200.0
	(state.get("rancune") as Dictionary)["bleu"] = 200.0
	# Le joueur local est rouge : maudire les bleus ne change pas son écran
	assert_bool(bool(director.call("request_send", "rouge", "curse_fog")["ok"])).is_true()
	assert_bool(bool(nights[0].get("active"))).is_false()
	assert_bool(bool(director.call("request_send", "bleu", "curse_fog")["ok"])).is_true()
	assert_bool(bool(nights[0].get("active"))).is_true()
	_expire(director, "rouge", "curse_fog")
	await _ticks(3)
	assert_bool(bool(nights[0].get("active"))).is_false()
	assert_array(catcher.errors).is_empty()


func test_gift_lands_in_the_target_half_and_only_the_target_opens_it() -> void:
	var director: Node = await _start()
	((director.get("state") as RefCounted).get("rancune") as Dictionary)["bleu"] = 200.0
	assert_bool(bool(director.call("request_send", "bleu", "gift")["ok"])).is_true()
	var gifts: Array = director.call("gifts")
	assert_int(gifts.size()).is_equal(1)
	var gift: Node3D = gifts[0]
	assert_str(Rules.zone_of(gift.global_position, director.get("layout"))).is_equal("rouge")
	var blue: Node = _team(director, "bleu")[0]
	assert_dict(director.call("open_gift", gift, blue)).is_empty()
	var red: Node = _team(director, "rouge")[0]
	var server: Node = director.get("server")
	var slot := int(server.call("slot_of_hero", red))
	var gold_before := int((server.call("wallet", slot) as RefCounted).call("amount", "gold"))
	var sent_before := get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool: return e.has_meta("pvp_sent_by")).size()
	var outcome: Dictionary = director.call("open_gift", gift, red)
	assert_bool(outcome.has("gold") or outcome.has("petards")).is_true()
	assert_int((director.call("gifts") as Array).size()).is_equal(0)
	if outcome.has("gold"):
		assert_int(int((server.call("wallet", slot) as RefCounted).call("amount", "gold"))).is_equal(gold_before + int(outcome["gold"]))
	else:
		await _ticks(200)
		var sent := get_tree().get_nodes_in_group("enemy").filter(func(e: Node) -> bool: return str(e.get_meta("pvp_sent_by", "")) == "bleu")
		assert_int(sent.size()).is_greater_equal(sent_before + 1)
	assert_array(catcher.errors).is_empty()


func test_ignored_gift_explodes_and_hurts_only_the_target_team() -> void:
	var director: Node = await _start()
	((director.get("state") as RefCounted).get("rancune") as Dictionary)["bleu"] = 200.0
	director.call("request_send", "bleu", "gift")
	var gift: Node3D = (director.call("gifts") as Array)[0]
	var red: Node3D = _team(director, "rouge")[0]
	red.global_position = gift.global_position + Vector3(1.6, 0.0, 0.0)
	# un héros bleu (invasion) à côté : épargné
	var blue: Node3D = _team(director, "bleu")[0]
	blue.global_position = gift.global_position + Vector3(-1.6, 0.0, 0.0)
	var hp_red := float(red.get("health"))
	var hp_blue := float(blue.get("health"))
	var resolved := []
	director.connect("gift_resolved", func(team: String, _o: Dictionary, exploded: bool) -> void: resolved.append([team, exploded]))
	((director.get("_gifts") as Array)[0] as Dictionary)["until"] = float(director.call("clock")) - 0.1
	await _ticks(2)
	assert_array(resolved).is_equal([["rouge", true]])
	assert_float(float(red.get("health"))).is_less(hp_red)
	assert_float(float(blue.get("health"))).is_equal(hp_blue)
	assert_array(catcher.errors).is_empty()


func test_match_end_lifts_curses_and_removes_gifts() -> void:
	var director: Node = await _start()
	var state: RefCounted = director.get("state")
	(state.get("rancune") as Dictionary)["bleu"] = 500.0
	director.call("request_send", "bleu", "curse_heavy")
	director.set("_last_send", {"rouge": -INF, "bleu": -INF})
	director.call("request_send", "bleu", "curse_fog")
	director.set("_last_send", {"rouge": -INF, "bleu": -INF})
	director.call("request_send", "bleu", "gift")
	var nights := get_tree().get_nodes_in_group("neon_night")
	assert_bool(bool(nights[0].get("active"))).is_true()
	director.call("_finish", "bleu", "test")
	await _ticks(2)
	assert_int((director.call("gifts") as Array).size()).is_equal(0)
	assert_bool(bool(nights[0].get("active"))).is_false()
	for h: Node in _team(director, "rouge"):
		assert_float(float(h.call("stat", "dash_speed_mult"))).is_equal_approx(1.0, 0.001)
