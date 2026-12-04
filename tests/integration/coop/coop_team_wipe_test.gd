extends GdUnitTestSuite
## Audit du 2026-12-04, point 9 (GDD Multijoueur PVE M2, défaite d'équipe) : un joueur coupé en attente de reconnexion
## (`net_absent`, héros invulnérable) ne compte pas comme vivant. Avant la correction, `_team_wiped_now` lisait une
## propriété `connected` absente du héros : un invité coupé tenait l'équipe « en vie » jusqu'à son expiration (60 s).

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const GameData := preload("res://src/core/game_data.gd")

var fixture: RefCounted
var root: Node3D
var server: Node
var heroes: Array[Node3D] = []


func before_test() -> void:
	fixture = Fixture.new()
	heroes.clear()
	fixture.call("begin", Fixture.party(1, 1, false), "coop")
	root = Node3D.new()
	add_child(root)
	for i in 2:
		var h := (load(Fixture.PLAYER_SCENE) as PackedScene).instantiate() as Node3D
		h.set("use_roster_selection", false)
		h.set("hero_id", "fantassin" if i == 0 else "breche")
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
	server.call("start", "complete", cfg, Fixture.SEED, "coop")
	await Fixture.wait_heroes(get_tree(), server, 2)


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(root):
		root.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func test_dead_hero_and_disconnected_ally_is_a_team_wipe() -> void:
	# Arrange : le seul joueur connecté est mort, l'autre est coupé (vivant, invulnérable)
	heroes[0].set("_dead", true)
	heroes[1].set("net_absent", true)
	# Act / Assert
	assert_bool(bool(server.call("_team_wiped_now"))).is_true()


func test_dead_hero_and_connected_ally_is_not_a_team_wipe() -> void:
	# Arrange : l'allié est connecté et vivant
	heroes[0].set("_dead", true)
	heroes[1].set("net_absent", false)
	# Act / Assert
	assert_bool(bool(server.call("_team_wiped_now"))).is_false()


func test_everyone_disconnected_is_not_a_team_wipe() -> void:
	# Arrange : tous coupés (M2 : pas de défaite ici, l'expiration s'en charge)
	heroes[0].set("net_absent", true)
	heroes[1].set("net_absent", true)
	# Act / Assert
	assert_bool(bool(server.call("_team_wiped_now"))).is_false()
