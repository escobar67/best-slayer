extends GdUnitTestSuite
## Arène des Manches de la Faille (GDD multijoueur-pvp.md D7) en partie locale 2v2 (toi + 3 bots) : boutique → intro →
## combat, départs face à face, coups entre héros seulement en combat, élimination = manche gagnée et retour de tous les
## héros à la boutique, relèvement d'un allié une fois par manche, Gardien qui sort de la Faille et donne son bonus,
## dégâts hors de la Faille, interface du mode présente. Les durées sont raccourcies sur le directeur pour l'essai.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const Director := preload("res://src/gameplay/pvp/manches_director.gd")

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


func _start() -> Array:
	arena = (load("res://src/levels/pvp/manches_arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	var server: Node = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 4)
	await get_tree().physics_frame
	var director: Node = arena.get_node("ManchesDirector")
	var c: Dictionary = (director.get("cfg") as Dictionary).duplicate(true)
	c["shop_s"] = 0.3
	c["shop_min_s"] = 0.3
	c["intro_s"] = 0.3
	c["outro_s"] = 0.3
	director.set("cfg", c)
	return [server, director]


func _until(director: Node, phase: int, max_frames := 600) -> void:
	var n := 0
	while int(director.get("phase")) != phase and n < max_frames:
		await get_tree().physics_frame
		n += 1


func _team(server: Node, team: String) -> Array:
	return (server.call("heroes") as Array).filter(func(h: Node) -> bool: return str(h.get("pvp_team")) == team)


func _kill(hero: Node3D) -> void:
	Combat.hit(hero, float(hero.get("max_health")) * 10.0, Vector3.ZERO, 0.0, {"team": "enemy", "type": "faille", "soft": true})


func test_round_flow_from_shop_to_fight_and_duels_only_in_fight() -> void:
	var pair: Array = await _start()
	var server: Node = pair[0]
	var director: Node = pair[1]
	assert_object(arena.get_node_or_null("ManchesHud")).is_not_null()
	assert_bool(PvpHeroCombat.duels_open).is_false()
	await _until(director, Director.Phase.INTRO)
	for h: Node3D in _team(server, "rouge"):
		assert_float(h.global_position.x).is_less(-10.0)
	for h: Node3D in _team(server, "bleu"):
		assert_float(h.global_position.x).is_greater(10.0)
	assert_bool(PvpHeroCombat.duels_open).is_false()
	await _until(director, Director.Phase.FIGHT)
	assert_bool(PvpHeroCombat.duels_open).is_true()
	assert_bool(server.get("level_offers")).is_false()
	assert_array(catcher.errors).is_empty()


func test_elimination_wins_the_round_and_everyone_comes_back() -> void:
	var pair: Array = await _start()
	var server: Node = pair[0]
	var director: Node = pair[1]
	await _until(director, Director.Phase.FIGHT)
	for h: Node3D in _team(server, "bleu"):
		_kill(h)
	await _until(director, Director.Phase.OUTRO, 60)
	assert_int(int((director.get("score") as Dictionary)["rouge"])).is_equal(1)
	assert_str(str((director.get("last_round") as Dictionary)["reason"])).is_equal("elimination")
	await _until(director, Director.Phase.INTRO)
	for h: Node3D in server.call("heroes"):
		assert_bool(bool(h.get("_dead"))).is_false()
		assert_float(float(h.get("health"))).is_equal(float(h.get("max_health")))
	assert_int(int(director.get("round_index"))).is_equal(2)
	assert_array(catcher.errors).is_empty()


func test_a_fallen_ally_can_be_revived_once_per_round() -> void:
	var pair: Array = await _start()
	var server: Node = pair[0]
	var director: Node = pair[1]
	await _until(director, Director.Phase.FIGHT)
	var reds := _team(server, "rouge")
	var fallen: Node3D = reds[1]
	var rescuer: Node3D = reds[0]
	_kill(fallen)
	await get_tree().physics_frame
	await get_tree().physics_frame
	var downs: Dictionary = server.get("_downs")
	var slot := int(server.call("slot_of_hero", fallen))
	assert_bool(downs.has(slot)).is_true()
	assert_bool(((downs[slot] as Dictionary)["revive"] as Dictionary).is_empty()).is_false()
	# le sauveteur se tient sur la stèle le temps du relèvement
	var frames := int((float(((director.get("cfg") as Dictionary)["revive"] as Dictionary)["channel_s"]) + 0.5) * 60.0)
	for i in frames:
		rescuer.global_position = (downs[slot] as Dictionary)["pos"]
		await get_tree().physics_frame
		if not bool(fallen.get("_dead")):
			break
	assert_bool(bool(fallen.get("_dead"))).is_false()
	assert_int(int((director.get("revives_used") as Dictionary)["rouge"])).is_equal(1)
	# deuxième chute dans la même manche : plus de stèle
	_kill(fallen)
	await get_tree().physics_frame
	await get_tree().physics_frame
	var again: Dictionary = (server.get("_downs") as Dictionary).get(slot, {})
	assert_bool((again.get("revive", {}) as Dictionary).is_empty()).is_true()
	assert_array(catcher.errors).is_empty()


func test_gardien_leaves_the_rift_and_its_slayer_team_gets_the_bonus() -> void:
	var pair: Array = await _start()
	var server: Node = pair[0]
	var director: Node = pair[1]
	var c: Dictionary = director.get("cfg")
	(c["gardien"] as Dictionary)["at_s"] = 0.2
	(c["gardien"] as Dictionary)["decisive_only"] = false   # le Gardien ne sort qu'en manche décisive : forcé ici
	await _until(director, Director.Phase.FIGHT)
	var n := 0
	while not is_instance_valid(director.get("gardien")) and n < 120:
		await get_tree().physics_frame
		n += 1
	var g: Node3D = director.get("gardien")
	assert_object(g).is_not_null()
	assert_float(Vector2(g.global_position.x, g.global_position.z).length()).is_greater(8.0)
	assert_float(absf(g.global_position.x)).is_less(absf(g.global_position.z))
	var red: Node3D = _team(server, "rouge")[0]
	var before := float(red.call("stat", "damage_mult"))
	Combat.hit(g, 1.0e6, red.global_position, 0.0, {"team": "player", "source": red})
	await get_tree().physics_frame
	await get_tree().physics_frame
	assert_str(str(director.get("gardien_team"))).is_equal("rouge")
	assert_float(float(red.call("stat", "damage_mult"))).is_greater(before)
	assert_array(catcher.errors).is_empty()


func test_standing_outside_the_rift_hurts() -> void:
	var pair: Array = await _start()
	var server: Node = pair[0]
	var director: Node = pair[1]
	await _until(director, Director.Phase.FIGHT)
	var blue: Node3D = _team(server, "bleu")[0]
	var hp := float(blue.get("health"))
	var outside := float(director.get("rift_radius")) + 2.0   # juste derrière le rideau, quel que soit le rayon réglé
	for i in 40:
		blue.global_position = Vector3(outside, 0.1, 0.0)
		await get_tree().physics_frame
	assert_float(float(blue.get("health"))).is_less(hp)
	assert_array(catcher.errors).is_empty()


## Revue AAA 2026-12-21 : même rareté imposée aux quatre joueurs pendant la préparation, une seule relance par match.
func test_shop_shares_one_rarity_and_one_reroll() -> void:
	var pair := await _start()
	var server: Node = pair[0]
	await _until(pair[1], Director.Phase.INTRO)
	var rank := int(server.get("pvp_offer_rank"))
	assert_int(rank).is_greater_equal(0)
	assert_int(int(server.get("rerolls").call("remaining", 1, false))).is_equal(1)


## Analyse du 2026-12-21 : hors manche décisive, le Gardien reste dans la Faille.
func test_gardien_stays_in_the_rift_outside_the_decisive_round() -> void:
	var pair: Array = await _start()
	var director: Node = pair[1]
	var c: Dictionary = director.get("cfg")
	(c["gardien"] as Dictionary)["at_s"] = 0.2
	await _until(director, Director.Phase.FIGHT)
	for i in 40:
		await get_tree().physics_frame
	assert_bool(is_instance_valid(director.get("gardien"))).is_false()
