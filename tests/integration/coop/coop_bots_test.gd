extends GdUnitTestSuite
## Plan multijoueur E03c : 4 héros dans une partie coop (1 héros local immobile + 3 bots `scripted_input.gd` qui
## passent par MatchServer.submit_input) pendant SIM_TICKS ticks simulés, dans la vraie arène.
## Aucune erreur (push_error, erreur de script ou du moteur) ne doit être émise, la partie doit avancer, et l'arène
## libérée ne laisse aucun orphelin (gdUnit4 les compte).
## Durée : la simulation avance au rythme réel du moteur (60 ticks/s) : SIM_TICKS = 60 s simulées ≈ 60 s de test.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")

const SIM_TICKS := 3600


var fixture: RefCounted
var arena: Node
var server: Node
var catcher: Fixture.ErrorCatcher


func before_test() -> void:
	fixture = Fixture.new()
	fixture.call("begin", Fixture.party(1, 3, true), "coop")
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


func test_four_heroes_with_three_bots_play_a_minute_without_errors() -> void:
	# Arrange
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	await Fixture.wait_heroes(get_tree(), server, 4)
	# Le héros local, immobile, est aussi invulnérable (comme dans fonderie_test.gd) : sans réapparition par héros
	# (étape E04a), trois bots tombés et un local tué finiraient la partie par une défaite d'équipe avant SIM_TICKS.
	arena.get_node("Player").set("hub_mode", true)
	var start_pos := {}
	var moved := {}
	for h: Node3D in server.call("heroes"):
		start_pos[h] = h.global_position
		moved[h] = 0.0
	var started := Time.get_ticks_msec()
	# Act : on laisse tourner (le héros local n'a aucune entrée : immobile)
	while int(server.get("tick")) < SIM_TICKS and not bool(server.call("is_over")):
		await get_tree().physics_frame
		for h: Node3D in start_pos:
			moved[h] = maxf(float(moved[h]), (h.global_position - (start_pos[h] as Vector3)).length())
		if Time.get_ticks_msec() - started > (SIM_TICKS * 1000 / 60) * 3:
			break
	# Assert
	prints("Coop 4 héros : tick %d, %d éliminations, résultat « %s », %.1f s réelles" % [int(server.get("tick")),
		int(server.get("kills")), str(server.get("result")), float(Time.get_ticks_msec() - started) / 1000.0])
	assert_array(catcher.errors).is_empty()
	assert_int((server.call("heroes") as Array).size()).is_equal(4)
	assert_str(str(server.get("team_mode"))).is_equal("coop")
	assert_int(int(server.get("tick"))).is_greater_equal(SIM_TICKS)
	assert_int(int(server.get("kills"))).is_greater(0)
	var local: Node3D = arena.get_node("Player")
	for h: Node3D in server.call("heroes"):
		if h == local:
			continue
		assert_bool(h.get_node_or_null("BotDriver") != null).is_true()
		assert_float(float(moved[h])).is_greater(1.0)   # le bot a bougé (ses trames passent par submit_input)
	assert_object(get_viewport().get_camera_3d()).is_same(local.get("camera"))


func test_error_catcher_sees_push_error() -> void:
	# Garde-fou de l'instrument : le collecteur voit bien une erreur émise pendant le test (sinon le test long ne
	# prouverait rien).
	push_error("erreur volontaire du test du collecteur")
	assert_int(catcher.errors.size()).is_equal(1)
	catcher.errors.clear()
