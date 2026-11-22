extends GdUnitTestSuite
## Plan multijoueur E06b : en coop, abandonner fait quitter la partie au SEUL joueur qui abandonne (GDD Gestion de partie
## R11 ; GDD Multijoueur PVE, Edge Cases « un joueur part ») : il compte comme déconnecté, sa stèle et ses offres en
## réserve sont retirées, la partie continue pour les autres ; s'il était le dernier joueur connecté, c'est une défaite.
## Le solo garde « abandon = défaite » (tests/integration/match_server_test.gd, profile_match_stats_test.gd).
##
## Banc léger (comme coop_death_revive_test.gd) : un MatchServer en coop et 2 à 3 héros sur un sol plat, boucle du
## serveur avancée à la main.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")

const TPS := 60

var fixture: RefCounted
var root: Node3D
var server: Node
var heroes: Array[Node3D] = []


func before_test() -> void:
	fixture = Fixture.new()
	heroes.clear()


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	if is_instance_valid(root):
		root.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _start(count: int, team_mode := "coop") -> void:
	fixture.call("begin", Fixture.party(1, count - 1, false), team_mode)
	await _spawn(count, team_mode)


## Sol, `count` héros et un serveur démarré en `team_mode` (sans toucher aux réglages ni au profil isolé).
func _spawn(count: int, team_mode: String) -> void:
	heroes.clear()
	root = Node3D.new()
	add_child(root)
	var ground := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(80.0, 1.0, 80.0)
	shape.shape = box
	ground.add_child(shape)
	ground.position = Vector3(0.0, -0.5, 0.0)
	root.add_child(ground)
	for i in count:
		var h := (load(Fixture.PLAYER_SCENE) as PackedScene).instantiate() as Node3D
		h.set("is_local", i == 0)
		h.set("slot", i + 1)
		h.name = "Hero%d" % (i + 1)
		root.add_child(h)
		h.global_position = Vector3(4.0 * i, 0.1, 0.0)
		heroes.append(h)
	await get_tree().physics_frame
	server = MatchServerScript.new()
	server.name = "MatchServer"
	root.add_child(server)
	server.set_physics_process(false)
	var cfg := DifficultyRules.apply(GameData.get_domain("arena_waves"), "normal")
	server.call("start", "complete", cfg, Fixture.SEED, team_mode)


func _tick(n: int) -> void:
	for i in n:
		server.call("_physics_process", 1.0 / TPS)


func test_abandon_in_coop_lets_the_others_play_on() -> void:
	# Arrange : 3 héros ; le joueur 2 a une offre en réserve et il est à terre (stèle)
	await _start(3)
	server.call("reserve_offer", 2, true)
	heroes[1].call("_die")
	assert_int((server.call("downed") as Array).size()).is_equal(1)
	var left: Array = []
	server.connect("player_left", func(slot: int) -> void: left.append(slot))
	# Act
	server.call("abandon", 2)
	_tick(5)
	# Assert : la partie continue, sans lui
	assert_bool(bool(server.call("is_over"))).is_false()
	assert_bool(bool(server.call("has_left", 2))).is_true()
	assert_array(left).is_equal([2])
	assert_int((server.call("heroes") as Array).size()).is_equal(2)
	assert_object(server.call("hero_in_slot", 2)).is_null()
	assert_int((server.call("downed") as Array).size()).is_equal(0)
	assert_int(int(server.call("pending_offers", 2))).is_equal(0)
	assert_bool(bool(server.call("submit_input", 2, null))).is_false()
	await get_tree().process_frame   # stèle et héros libérés en fin d'image
	assert_object(root.get_node_or_null("ReviveMarker2")).is_null()
	assert_bool(is_instance_valid(heroes[1])).is_false()


func test_last_connected_player_abandoning_is_a_defeat() -> void:
	# Arrange
	await _start(2)
	server.call("abandon", 2)
	_tick(1)
	assert_bool(bool(server.call("is_over"))).is_false()
	# Act : le dernier joueur connecté abandonne à son tour
	server.call("abandon", 1)
	# Assert
	assert_bool(bool(server.call("is_over"))).is_true()
	assert_str(str(server.get("result"))).is_equal("abandoned")
	assert_bool(is_instance_valid(heroes[0])).is_true()   # gardé pour l'écran de fin


## Le joueur qui reste est à terre quand l'autre part : défaite d'équipe à la fin du tick (M2), le parti ne compte pas.
func test_remaining_downed_player_loses_when_the_other_leaves() -> void:
	# Arrange
	await _start(2)
	heroes[0].call("_die")
	# Act
	server.call("abandon", 2)
	_tick(1)
	# Assert
	assert_bool(bool(server.call("is_over"))).is_true()
	assert_str(str(server.get("defeat_reason"))).is_equal("team_wiped")


## Abandon sans emplacement (tout le monde) en coop, et abandon en solo : la partie se termine (comportement historique).
func test_abandon_without_slot_ends_the_match_for_everyone() -> void:
	# Arrange
	await _start(2)
	# Act
	server.call("abandon")
	# Assert
	assert_bool(bool(server.call("is_over"))).is_true()
	assert_str(str(server.get("result"))).is_equal("abandoned")


## Le sauveteur abandonne pendant la réanimation : elle s'arrête (aucun progrès sans lui), le relevé reste à terre, la
## partie continue.
func test_rescuer_leaving_mid_revive_stops_the_revive() -> void:
	# Arrange : J2 à terre, J3 sur sa stèle depuis 1 s
	await _start(3)
	heroes[1].call("_die")
	heroes[2].global_position = heroes[1].global_position
	_tick(60)
	var before := float(((server.call("downed") as Array)[0] as Dictionary)["revive"])
	assert_float(before).is_greater(0.0)
	# Act
	server.call("abandon", 3)
	_tick(30)
	# Assert
	assert_bool(bool(server.call("is_over"))).is_false()
	var down: Array = server.call("downed")
	assert_int(down.size()).is_equal(1)
	assert_float(float((down[0] as Dictionary)["revive"])).is_equal(0.0)
	assert_bool(bool(heroes[1].get("_dead"))).is_true()


## Après une coop, une partie solo enregistrée sans nouvelle annonce d'or (reprise refusée d'une suspension, autre
## version des données → défaite) ne compte pas l'or de la coop (avant : l'or de la coop restait annoncé au profil).
## Puis une vraie partie solo ne compte que son propre or.
func test_solo_records_after_a_coop_never_count_the_coop_gold() -> void:
	# Arrange : une coop où le joueur 1 gagne 120 or, perdue
	await _start(2)
	server.call("grant", 1, {"gold": 120})
	server.call("lose", "team_wiped")
	root.free()
	# Act 1 : reprise refusée d'une partie solo suspendue (autre version) → défaite enregistrée
	ProfileService.save_suspend({"seed": 7, "mode": "arena_solo_complete", "hero": "fantassin", "data_version": 1,
		"content_hash": "ancien"})
	ProfileService.take_suspend(GameData.data_version, GameData.content_hash)
	# Assert 1
	var st: Dictionary = ProfileService.profile["stats"]
	assert_int(int(st["played"])).is_equal(1)
	assert_int(int(st.get("gold_earned", 0))).is_equal(0)
	# Act 2 : une partie solo, 30 or, perdue
	await _spawn(1, "solo")
	server.call("grant", 1, {"gold": 30})
	var solo_earned := int((server.call("wallet", 1) as RefCounted).call("earned", "gold"))
	server.call("lose", "no_lives")
	# Assert 2
	assert_int(int(ProfileService.profile["stats"]["played"])).is_equal(2)
	assert_int(int(ProfileService.profile["stats"].get("gold_earned", 0))).is_equal(solo_earned)
