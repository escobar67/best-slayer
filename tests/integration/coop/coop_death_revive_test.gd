extends GdUnitTestSuite
## Plan multijoueur E04 : mort et réapparition PAR HÉROS en coop, réanimation par un allié, défaite d'équipe.
## GDD Multijoueur PVE M1 à M3, M7, F10, CA-10, CA-11, CA-17 ; GDD Gestion de partie R6, F3, CA-08, CA-09.
##
## Banc léger et déterministe : un MatchServer en mode « coop » et 2 à 4 héros (scène du joueur) sur un sol plat, sans
## directeur de vagues ni ennemis. La boucle du serveur est avancée À LA MAIN, tick par tick (`_tick`), pour compter les
## ticks exactement ; les héros, eux, ne bougent que lorsque le test les place.

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const DifficultyRules := preload("res://src/gameplay/waves/difficulty_rules.gd")
const GameData := preload("res://src/core/game_data.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")
const BotDriver := preload("res://src/gameplay/player/bot_driver.gd")
const WaveManagerScript := preload("res://src/gameplay/waves/wave_manager.gd")

const TPS := 60
## Horloge posée à 15 min pour les tests de réanimation : le délai automatique (12,5 s = 750 ticks) ne gêne pas.
const FIFTEEN_MIN_TICKS := 15 * 60 * TPS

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


## Crée `count` héros (emplacements 1..count, 4 m d'écart) et démarre une partie coop dans la difficulté donnée.
func _start(count: int, difficulty := "normal") -> void:
	fixture.call("begin", Fixture.party(1, count - 1, false), "coop")
	MatchSettings.difficulty = difficulty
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
	await get_tree().physics_frame   # héros prêts et sol enregistré dans l'espace physique
	server = MatchServerScript.new()
	server.name = "MatchServer"
	root.add_child(server)
	server.set_physics_process(false)   # la boucle est avancée à la main
	var cfg := DifficultyRules.apply(GameData.get_domain("arena_waves"), difficulty)
	server.call("start", "complete", cfg, Fixture.SEED, "coop")


func _tick(n: int) -> void:
	for i in n:
		server.call("_physics_process", 1.0 / TPS)


func _dead(h: Node3D) -> bool:
	return bool(h.get("_dead"))


func _kill(h: Node3D) -> void:
	h.call("_die")


func test_two_deaths_during_same_wait_both_respawn() -> void:
	# Arrange : 3 héros, deux morts à 1 s d'écart (le 2e pendant l'attente du 1er)
	await _start(3)
	_kill(heroes[1])
	_tick(60)
	_kill(heroes[2])
	# Act : 5 s après la 2e mort (+ marge)
	_tick(5 * TPS + 5)
	# Assert : les deux sont revenus (régression : la 2e mort écrasait la 1re)
	assert_bool(_dead(heroes[1])).override_failure_message("1er mort jamais revenu").is_false()
	assert_bool(_dead(heroes[2])).override_failure_message("2e mort jamais revenu").is_false()


func test_coop_delay_is_five_seconds_at_start() -> void:
	await _start(2)
	_kill(heroes[1])
	_tick(5 * TPS - 1)
	assert_bool(_dead(heroes[1])).is_true()
	_tick(1)
	assert_bool(_dead(heroes[1])).is_false()


func test_coop_delay_is_twelve_and_a_half_seconds_at_fifteen_minutes() -> void:
	# CA-17 / CA-08 : T_coop(15) = 12,5 s
	await _start(2)
	server.set("tick", FIFTEEN_MIN_TICKS)
	_kill(heroes[1])
	_tick(750 - 1)
	assert_bool(_dead(heroes[1])).is_true()
	_tick(1)
	assert_bool(_dead(heroes[1])).is_false()


func test_coop_delay_caps_at_twenty_seconds() -> void:
	await _start(2)
	server.set("tick", 35 * 60 * TPS)
	_kill(heroes[1])
	_tick(20 * TPS - 1)
	assert_bool(_dead(heroes[1])).is_true()
	_tick(1)
	assert_bool(_dead(heroes[1])).is_false()


func test_coop_has_no_life_limit_in_normal() -> void:
	await _start(2)
	for i in 4:
		_kill(heroes[1])
		_tick(6 * TPS)   # le délai grandit avec l'horloge (5 s + 0,5 s par minute) : 6 s couvrent les 4 morts
		assert_bool(_dead(heroes[1])).override_failure_message("mort n° %d sans retour" % (i + 1)).is_false()
	assert_bool(bool(server.call("is_over"))).is_false()


func test_hard_difficulty_multiplies_coop_delay() -> void:
	# M7 : Difficile, délai × 1,5 → 7,5 s à t = 0
	await _start(2, "difficile")
	_kill(heroes[1])
	_tick(450 - 1)
	assert_bool(_dead(heroes[1])).is_true()
	_tick(1)
	assert_bool(_dead(heroes[1])).is_false()


func test_nightmare_has_no_auto_respawn_but_revive_works() -> void:
	# M7 : Cauchemar, le mort ne revient que relevé
	await _start(2, "cauchemar")
	var dead := heroes[1]
	_kill(dead)
	heroes[0].global_position = Vector3(40.0, 0.1, 0.0)   # loin de la stèle
	_tick(30 * TPS)
	assert_bool(_dead(dead)).is_true()
	heroes[0].global_position = dead.global_position + Vector3(1.0, 0.0, 0.0)
	_tick(3 * TPS)
	assert_bool(_dead(dead)).is_false()


func test_revive_after_three_seconds_in_radius_with_half_health_and_invulnerability() -> void:
	# CA-10 : 3 s près de la stèle sans être touché → retour à 50 % des PV max, invulnérable 2 s
	await _start(2)
	server.set("tick", FIFTEEN_MIN_TICKS)
	var dead := heroes[1]
	var stele := dead.global_position
	_kill(dead)
	heroes[0].global_position = stele + Vector3(1.5, 0.0, 0.0)
	_tick(3 * TPS - 1)
	assert_bool(_dead(dead)).is_true()
	_tick(1)
	assert_bool(_dead(dead)).is_false()
	assert_float(float(dead.get("health"))).is_equal_approx(float(dead.get("max_health")) * 0.5, 0.01)
	assert_float(Vector2(dead.global_position.x - stele.x, dead.global_position.z - stele.z).length()).is_less(0.01)
	assert_int(Combat.hit(dead, 10.0, Vector3.ZERO, 0.0, {"team": "enemy"})).is_equal(0)


func test_hit_on_rescuer_pauses_revive_half_a_second() -> void:
	# CA-10 : un coup reçu à 2 s → retour à 3,5 s
	await _start(2)
	server.set("tick", FIFTEEN_MIN_TICKS)
	var dead := heroes[1]
	_kill(dead)
	heroes[0].global_position = dead.global_position + Vector3(1.0, 0.0, 0.0)
	_tick(2 * TPS)
	assert_int(Combat.hit(heroes[0], 1.0, heroes[0].global_position + Vector3(0, 0, 3), 0.0, {"team": "enemy"})).is_greater(0)
	_tick(TPS + 29)   # 3,5 s − 1 tick
	assert_bool(_dead(dead)).is_true()
	_tick(1)
	assert_bool(_dead(dead)).is_false()


func test_leaving_radius_resets_revive_counter() -> void:
	# CA-10 : sortie du rayon à 2 s → le compteur repart de 0
	await _start(2)
	server.set("tick", FIFTEEN_MIN_TICKS)
	var dead := heroes[1]
	var stele := dead.global_position
	_kill(dead)
	heroes[0].global_position = stele + Vector3(1.0, 0.0, 0.0)
	_tick(2 * TPS)
	heroes[0].global_position = stele + Vector3(6.0, 0.0, 0.0)
	_tick(1)
	heroes[0].global_position = stele + Vector3(1.0, 0.0, 0.0)
	_tick(3 * TPS - 1)
	assert_bool(_dead(dead)).is_true()
	_tick(1)
	assert_bool(_dead(dead)).is_false()


func test_two_rescuers_do_not_revive_faster() -> void:
	await _start(3)
	server.set("tick", FIFTEEN_MIN_TICKS)
	var dead := heroes[1]
	_kill(dead)
	heroes[0].global_position = dead.global_position + Vector3(1.0, 0.0, 0.0)
	heroes[2].global_position = dead.global_position + Vector3(-1.0, 0.0, 0.0)
	_tick(3 * TPS - 1)
	assert_bool(_dead(dead)).is_true()
	_tick(1)
	assert_bool(_dead(dead)).is_false()
	assert_float(float(dead.get("health"))).is_equal_approx(float(dead.get("max_health")) * 0.5, 0.01)   # relevé, pas réapparu


func test_second_revive_takes_one_and_a_half_second_longer() -> void:
	# M4 / F10 : + 1,5 s par réanimation déjà reçue
	await _start(2)
	server.set("tick", FIFTEEN_MIN_TICKS)
	var dead := heroes[1]
	_kill(dead)
	heroes[0].global_position = dead.global_position + Vector3(1.0, 0.0, 0.0)
	_tick(3 * TPS)
	assert_bool(_dead(dead)).is_false()
	_kill(dead)
	heroes[0].global_position = dead.global_position + Vector3(1.0, 0.0, 0.0)
	_tick(270 - 1)
	assert_bool(_dead(dead)).is_true()
	_tick(1)
	assert_bool(_dead(dead)).is_false()


func test_defeat_when_every_connected_hero_is_dead_at_end_of_tick() -> void:
	# CA-11 / M2 : tous morts, délais et réanimation en cours → défaite à la fin du tick
	await _start(2)
	_kill(heroes[0])
	_kill(heroes[1])
	_tick(1)
	assert_int(int(server.get("outcome"))).is_equal(MatchMath.Outcome.DEFEAT)
	assert_str(str(server.get("result"))).is_equal("lost")


func test_no_defeat_while_one_hero_is_alive() -> void:
	await _start(3)
	_kill(heroes[1])
	_kill(heroes[2])
	_tick(2 * TPS)
	assert_bool(bool(server.call("is_over"))).is_false()


func test_hero_respawning_on_the_same_tick_prevents_defeat() -> void:
	# CA-11 : un héros qui réapparaît à ce tick compte comme vivant
	await _start(2)
	_kill(heroes[1])
	heroes[0].global_position = Vector3(30.0, 0.1, 30.0)   # loin de la stèle : pas de réanimation
	_tick(5 * TPS)   # le mort revient au début de ce dernier tick…
	_kill(heroes[0])   # … et l'autre meurt pendant le combat du même tick
	_tick(1)
	assert_bool(bool(server.call("is_over"))).is_false()


func test_dead_hero_freed_counts_as_disconnected() -> void:
	# M2 : un héros déconnecté n'est pas compté ; le dernier connecté mort → défaite
	await _start(2)
	var gone := heroes[1]
	heroes.remove_at(1)
	gone.free()
	_kill(heroes[0])
	_tick(1)
	assert_int(int(server.get("outcome"))).is_equal(MatchMath.Outcome.DEFEAT)


func test_bot_frame_walks_to_nearby_stele_then_stands_still() -> void:
	var downs := [{"slot": 2, "pos": Vector3(5.0, 0.0, 0.0), "seconds_left": 4.0, "revive": 0.0}]
	var far: RefCounted = BotDriver.revive_frame(Vector3.ZERO, downs, 1)
	assert_vector(far.get("move")).is_equal_approx(Vector2(1.0, 0.0), Vector2(0.001, 0.001))
	var near: RefCounted = BotDriver.revive_frame(Vector3(4.5, 0.0, 0.0), downs, 1)
	assert_vector(near.get("move")).is_equal(Vector2.ZERO)
	assert_object(BotDriver.revive_frame(Vector3(40.0, 0.0, 0.0), downs, 1)).is_null()   # trop loin : motif habituel
	assert_object(BotDriver.revive_frame(Vector3.ZERO, downs, 2)).is_null()               # sa propre stèle


func test_living_bot_revives_fallen_ally_in_real_time() -> void:
	# Arrange : bot en emplacement 1 à 6 m de la stèle ; horloge à 15 min (délai automatique 12,5 s, hors de la fenêtre)
	await _start(2)
	server.set("tick", FIFTEEN_MIN_TICKS)
	var dead := heroes[1]
	heroes[0].global_position = dead.global_position + Vector3(-6.0, 0.0, 0.0)
	_kill(dead)
	BotDriver.attach(heroes[0], server, 1)
	server.set_physics_process(true)
	# Act : 6 s de simulation réelle (marche ≈ 1 s, puis 3 s dans le cercle)
	for i in 6 * TPS:
		await get_tree().physics_frame
		if not _dead(dead):
			break
	# Assert : relevé (50 % des PV), pas réapparu par le délai
	assert_bool(_dead(dead)).is_false()
	assert_float(float(dead.get("health"))).is_equal_approx(float(dead.get("max_health")) * 0.5, 0.01)


func test_downed_hero_freed_during_wait_is_dropped_without_error() -> void:
	# Relecture G1 : héros À TERRE libéré (déconnexion, retour au menu) puis un tick → aucune erreur, stèle retirée
	await _start(3)
	var gone := heroes[1]
	_kill(gone)
	heroes.remove_at(1)
	var catcher := Fixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	gone.free()
	_tick(2)
	OS.remove_logger(catcher)
	assert_array(catcher.errors).is_empty()
	assert_array(server.call("downed") as Array).is_empty()
	assert_bool(bool(server.call("is_over"))).is_false()


func test_match_end_removes_posed_steles() -> void:
	# Relecture G1 : fin de partie avec une stèle posée → plus aucune stèle dans l'arbre
	await _start(3)
	_kill(heroes[1])
	assert_int(get_tree().get_nodes_in_group("revive_marker").size()).is_equal(1)
	server.call("lose", "test")
	await get_tree().process_frame
	assert_int(get_tree().get_nodes_in_group("revive_marker").size()).is_equal(0)
	assert_array(server.call("downed") as Array).is_empty()


func test_respawn_due_on_the_checked_tick_prevents_defeat() -> void:
	# Relecture G1 / Gestion CA-09 : la réapparition est résolue AVANT le contrôle de défaite du même tick
	await _start(2)
	heroes[0].global_position = Vector3(30.0, 0.1, 30.0)   # loin de la stèle : pas de réanimation
	_kill(heroes[1])
	_tick(5 * TPS - 1)   # il reste 1 tick au délai du héros 2
	_kill(heroes[0])     # le dernier vivant tombe pendant le combat de ce tick
	_tick(1)             # le héros 2 revient à ce tick : pas de défaite
	assert_bool(bool(server.call("is_over"))).is_false()
	assert_bool(_dead(heroes[1])).is_false()


func test_boss_phase_change_freezes_revive_for_one_and_a_half_second() -> void:
	# M5 : pas de progression pendant 1,5 s après un changement de phase (branchement du directeur de vagues)
	await _start(2)
	server.set("tick", FIFTEEN_MIN_TICKS)
	var boss: Node = auto_free(Node.new())
	boss.add_user_signal("phase_changed", [{"name": "phase", "type": TYPE_INT}])
	WaveManagerScript.lock_revives_on_phase_change(boss, server)
	var dead := heroes[1]
	_kill(dead)
	heroes[0].global_position = dead.global_position + Vector3(1.0, 0.0, 0.0)
	_tick(TPS)
	boss.emit_signal("phase_changed", 2)
	_tick(TPS * 2 + 90 - 1)   # 1 s fait + 1,5 s gelée + 2 s restantes − 1 tick
	assert_bool(_dead(dead)).is_true()
	_tick(1)
	assert_bool(_dead(dead)).is_false()
