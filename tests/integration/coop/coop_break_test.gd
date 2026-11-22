extends GdUnitTestSuite
## Pause entre les vagues à plusieurs (retour du premier test entre amis, 2026-11-22 ; arena_waves.json > coop_break) :
## plus longue qu'en solo, elle attend un joueur vivant qui a sa forge ou son offre ouverte (au plus hold_max s), et son
## surplus sur la pause du solo sort de l'horloge de rythme (`MatchServer.pace_clock`). Le solo garde `break_time`.
## Arène réelle, deux héros sans bot (le second ne joue pas) ; Faille coupée (elle allongerait la pause selon la graine).

const Fixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Director := preload("res://src/gameplay/waves/wave_manager.gd")
const HudModel := preload("res://src/ui/combat_hud_model.gd")

const GUEST_SLOT := 2

var fixture: RefCounted
var arena: Node
var server: Node
var wm: Director


func before_test() -> void:
	fixture = Fixture.new()


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame
	fixture.call("end")


func _start(players: Array, team_mode: String) -> void:
	fixture.call("begin", players, team_mode)
	arena = (load(Fixture.ARENA) as PackedScene).instantiate()
	add_child(arena)
	server = arena.get_node("MatchServer")
	wm = arena.get_node("WaveManager") as Director
	await Fixture.wait_heroes(get_tree(), server, players.size())
	await get_tree().physics_frame
	if wm.rift:
		wm.rift.cfg = {}
	wm.current_wave = 1
	wm._enter(Director.Phase.BREAK)


func _coop() -> Dictionary:
	return wm.cfg["coop_break"]


func _frames(n: int) -> void:
	for i in n:
		await get_tree().physics_frame


func test_coop_break_outlasts_the_solo_break_then_starts_the_next_wave() -> void:
	# Arrange
	await _start(Fixture.party(1, 1, false), "coop")
	# Act : la pause du solo est passée
	wm._phase_time = float(wm.cfg["break_time"]) + 0.1
	await _frames(2)
	var after_solo_break := wm.phase
	var left := wm.break_left()
	wm._phase_time = float(_coop()["base"])
	await _frames(2)
	# Assert
	assert_int(after_solo_break).is_equal(Director.Phase.BREAK)
	assert_float(left).is_greater(0.0)
	assert_int(wm.phase).is_equal(Director.Phase.WAVE)
	assert_int(wm.current_wave).is_equal(2)


func test_coop_break_waits_for_a_player_at_the_forge_up_to_hold_max() -> void:
	# Arrange : le joueur 2 a sa forge ouverte
	await _start(Fixture.party(1, 1, false), "coop")
	server.call("set_forge_open", GUEST_SLOT, true)
	# Act : pause de base finie
	wm._phase_time = float(_coop()["base"]) + 1.0
	await _frames(2)
	var held_phase := wm.phase
	var waiting := wm.break_waiting_slots()
	var text := HudModel.break_text(wm.break_left(), waiting, false, tr)
	var status := wm.break_status()
	wm._phase_time = float(_coop()["hold_max"])
	await _frames(2)
	# Assert : la pause attend, le HUD le dit, puis la vague part au plafond même forge ouverte
	assert_int(held_phase).is_equal(Director.Phase.BREAK)
	assert_array(waiting).is_equal([GUEST_SLOT])
	assert_str(text).contains("J2")
	assert_array(status).is_equal([0, 1 << GUEST_SLOT])
	assert_int(wm.phase).is_equal(Director.Phase.WAVE)


func test_closing_the_forge_or_the_offer_releases_the_break() -> void:
	# Arrange : forge du joueur 2 et offre du joueur 1 ouvertes (il a une offre en réserve)
	await _start(Fixture.party(1, 1, false), "coop")
	(server.get("offers") as RefCounted).call("register", 1, [{"id": "carte_a"}])
	server.call("set_forge_open", GUEST_SLOT, true)
	server.call("set_offer_open", 1, true)
	wm._phase_time = float(_coop()["base"]) + 1.0
	await _frames(2)
	var both: Array[int] = wm.break_waiting_slots()
	# Act : la forge se ferme, puis l'offre
	server.call("set_forge_open", GUEST_SLOT, false)
	await _frames(2)
	var one_left := wm.phase
	server.call("set_offer_open", 1, false)
	await _frames(2)
	# Assert
	assert_array(both).is_equal([1, GUEST_SLOT])
	assert_int(one_left).is_equal(Director.Phase.BREAK)
	assert_int(wm.phase).is_equal(Director.Phase.WAVE)


func test_a_downed_or_departed_player_holds_nobody() -> void:
	# Arrange : forge du joueur 2 ouverte, mais il est à terre
	await _start(Fixture.party(1, 1, false), "coop")
	server.call("set_forge_open", GUEST_SLOT, true)
	var other: Node = server.call("hero_in_slot", GUEST_SLOT)
	other.set("_dead", true)
	# Act
	var downed: Array[int] = server.call("break_busy_slots")
	other.set("_dead", false)
	other.set("net_absent", true)
	var absent: Array[int] = server.call("break_busy_slots")
	other.set("net_absent", false)
	var present: Array[int] = server.call("break_busy_slots")
	# Assert
	assert_array(downed).is_empty()
	assert_array(absent).is_empty()
	assert_array(present).is_equal([GUEST_SLOT])


func test_extra_break_time_leaves_the_pace_clock() -> void:
	# Arrange : pause retenue par la forge, au-delà de la pause du solo
	await _start(Fixture.party(1, 1, false), "coop")
	server.call("set_forge_open", GUEST_SLOT, true)
	wm._phase_time = float(_coop()["base"]) + 1.0
	var tick_before := int(server.get("tick"))
	var bonus_before := int(server.get("break_bonus_ticks"))
	# Act
	await _frames(30)
	# Assert : chaque tick de cette attente est retiré de l'horloge de rythme (temps de partie, boss à l'heure, enrage)
	var ticks := int(server.get("tick")) - tick_before
	assert_int(ticks).is_greater_equal(29)
	assert_int(int(server.get("break_bonus_ticks")) - bonus_before).is_equal(ticks)
	assert_float(float(server.call("pace_clock"))).is_equal_approx(
		float(server.call("clock")) - float(server.get("break_bonus_ticks")) / 60.0, 0.0001)
	assert_float(wm.elapsed).is_equal_approx(float(server.call("pace_clock")), 0.0001)


func test_the_wave_start_forgets_a_forge_left_open() -> void:
	# Arrange
	await _start(Fixture.party(1, 1, false), "coop")
	server.call("set_forge_open", GUEST_SLOT, true)
	# Act : la vague part (plafond atteint)
	wm._phase_time = float(_coop()["hold_max"])
	await _frames(2)
	# Assert : à la pause suivante, rien ne retient l'équipe
	assert_int(wm.phase).is_equal(Director.Phase.WAVE)
	assert_array(server.call("break_busy_slots")).is_empty()


func test_solo_keeps_the_short_break_and_its_clock() -> void:
	# Arrange
	await _start(Fixture.party(1, 0, false), "solo")
	server.call("set_forge_open", 1, true)   # la forge du solo met le jeu en pause : la pause n'a rien à attendre
	# Act
	wm._phase_time = float(wm.cfg["break_time"])
	await _frames(2)
	# Assert
	assert_int(wm.phase).is_equal(Director.Phase.WAVE)
	assert_int(int(server.get("break_bonus_ticks"))).is_equal(0)
	assert_float(float(server.call("pace_clock"))).is_equal(float(server.call("clock")))


func test_guest_wave_manager_shows_the_host_break() -> void:
	# Arrange : directeur en réplique (invité), pause de l'hôte reçue
	await _start(Fixture.party(1, 1, false), "coop")
	wm._replica = true
	wm.mirror_break = [9, 1 << GUEST_SLOT]
	# Act
	var left := wm.break_left()
	var waiting := wm.break_waiting_slots()
	# Assert
	assert_float(left).is_equal(9.0)
	assert_array(waiting).is_equal([GUEST_SLOT])
	assert_bool(wm.break_held()).is_false()   # l'invité ne décide rien


## Une offre « ouverte » sans offre en réserve (message « fermée » perdu, invité qui ment) ne retient personne.
func test_an_open_offer_counts_only_with_offers_in_reserve() -> void:
	# Arrange
	await _start(Fixture.party(1, 1, false), "coop")
	server.call("set_offer_open", GUEST_SLOT, true)
	# Act
	var without: Array[int] = server.call("break_busy_slots")
	var id := int((server.get("offers") as RefCounted).call("register", GUEST_SLOT, [{"id": "carte_a"}]))
	var with_offer: Array[int] = server.call("break_busy_slots")
	# Assert
	assert_int(id).is_greater(0)
	assert_array(without).is_empty()
	assert_array(with_offer).is_equal([GUEST_SLOT])


## Faille ouverte : le solo aurait une pause de `decision_time` ; à plusieurs, seul le temps au-delà sort de l'horloge de
## rythme (relecture du 2026-11-22).
func test_a_rift_break_keeps_its_solo_length_in_the_pace_clock() -> void:
	# Arrange : Faille qui allonge toute pause à 15 s, forge du joueur 2 ouverte, 10 s de pause écoulées
	await _start(Fixture.party(1, 1, false), "coop")
	var real_rift: Node = wm.rift
	var fake := LongRift.new()
	add_child(fake)
	wm.rift = fake
	server.call("set_forge_open", GUEST_SLOT, true)
	wm._phase_time = 10.0
	var bonus_before := int(server.get("break_bonus_ticks"))
	# Act
	await _frames(20)
	var inside_rift_break := int(server.get("break_bonus_ticks")) - bonus_before
	wm._phase_time = 16.0
	bonus_before = int(server.get("break_bonus_ticks"))
	await _frames(20)
	var after_rift_break := int(server.get("break_bonus_ticks")) - bonus_before
	wm.rift = real_rift
	fake.queue_free()
	# Assert : rien de retiré avant 15 s (le solo aussi attendrait), tout ensuite
	assert_int(inside_rift_break).is_equal(0)
	assert_int(after_rift_break).is_greater_equal(19)


## Faille factice : toute pause dure au moins 15 s (comme `RiftRules.break_time` avec un portail ouvert).
class LongRift extends Node:
	func break_time(base: float) -> float:
		return maxf(base, 15.0)
