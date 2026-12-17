extends GdUnitTestSuite
## Débordement en ligne (lot 10, juge extérieur) avec le VRAI directeur : la vraie arène du mode tourne (MatchServer,
## directeur, boss commun, Foreuses, portails), un vrai `HostReplicator` y est attaché, et ses événements (validés par
## `EventBatch.valid`, état encodé par `PvpStateCodec`) alimentent un vrai miroir d'invité qui a ses propres portails.
## Vérifie : `net_state()` réel arrivé dans le miroir ; les signaux du boss commun ; et surtout la Brèche DATÉE : la
## collision du portail change chez l'invité au même tick de simulation que chez l'hôte, que la prédiction de l'invité
## soit en avance de 0 ou de 20 ticks (juge P0-2).
## Un seul processus : `PvpHeroCombat.duels_open` est commun aux deux côtés ; la valeur de l'hôte est rendue après
## chaque pas du miroir.

const CoopFixture := preload("res://tests/integration/coop/coop_fixture.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const HostReplicator := preload("res://src/net/host_replicator.gd")
const EventBatch := preload("res://src/net/event_batch.gd")
const Codec := preload("res://src/net/pvp_state_codec.gd")
const MirrorScript := preload("res://src/gameplay/pvp/debordement_mirror.gd")
const LayoutScript := preload("res://src/levels/pvp/debordement_layout.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

## La partie commence LEAD_S secondes avant le changement de Brèche observé.
const LEAD_S := 2.0
## Avance de la prédiction de l'invité sur l'hôte (ticks) : 0 (aucune latence) et 20 (≈ 330 ms d'aller-retour).
const GUEST_LEADS: Array[int] = [0, 20]
const SNAPSHOT_EVERY := 3
const RUN_FRAMES := 300
const SETTLE_FRAMES := 60
const WORLD_LAYER := 1
const TOLERANCE := 0.11


## Passe juste après MatchServer (priorité −100) et avant les héros : ce que fait la session de l'hôte à chaque tick.
class Stepper extends Node:
	var on_tick: Callable

	func _enter_tree() -> void:
		process_physics_priority = -90

	func _physics_process(_delta: float) -> void:
		on_tick.call()


var fixture: RefCounted
var catcher: CoopFixture.ErrorCatcher
var arena: Node
var server: Node
var director: Node
var replicator: RefCounted
var guest_root: Node3D
## Un miroir et ses portails par avance de prédiction.
var mirrors := {}
var layouts := {}
## Tick → calque du premier portail au début du pas des héros de ce tick (hôte), et par avance (invité).
var host_layer := {}
var guest_layer := {}
var pvp_events: Array = []
var boss_seen: Array = []


func before_test() -> void:
	fixture = CoopFixture.new()
	fixture.call("begin", [], "solo")
	catcher = CoopFixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	mirrors = {}
	layouts = {}
	host_layer = {}
	guest_layer = {}
	pvp_events = []
	boss_seen = []


func after_test() -> void:
	OS.remove_logger(catcher)
	Rng.authority_override = -1
	if replicator != null:
		replicator.call("detach", get_tree())
		replicator = null
	for n: Variant in [arena, guest_root]:
		if is_instance_valid(n):
			(n as Node).queue_free()
	await get_tree().process_frame
	fixture.call("end")
	PvpHeroCombat.reset_match_state()


func _deb() -> Dictionary:
	return (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {})


## Lance la vraie arène `LEAD_S` s avant l'instant `at_s` de l'horaire, avec un réplicateur et un miroir par avance.
func _start(at_s: float) -> void:
	arena = (load("res://src/levels/pvp/debordement_arena.tscn") as PackedScene).instantiate()
	arena.set("pvp_clock_offset_s", at_s - LEAD_S)
	add_child(arena)
	server = arena.get_node("MatchServer")
	await CoopFixture.wait_heroes(get_tree(), server, 4)
	await get_tree().physics_frame
	director = arena.get_node("DebordementDirector")
	director.set("auto_send_teams", [] as Array[String])
	guest_root = Node3D.new()
	add_child(guest_root)
	var data: Dictionary = GameData.get_domain("arena_debordement")
	for lead: int in GUEST_LEADS:
		var side := Node3D.new()
		side.position = Vector3(500.0 * float(lead + 1), 0.0, 0.0)   # portails de l'invité loin de la vraie arène
		guest_root.add_child(side)
		var layout: Node = LayoutScript.new()
		side.add_child(layout)
		layout.call("build", data.get("layout", {}), _deb(), float(data.get("half", 30.0)), {})
		var mirror: Node = MirrorScript.new()
		side.add_child(mirror)
		mirror.call("setup", null, null, layout, float(data.get("half", 30.0)))
		mirrors[lead] = mirror
		layouts[lead] = layout
		guest_layer[lead] = {}
	(mirrors[0].get("centre_boss") as Node).connect("appeared", func(card: Node, slot: int) -> void:
		boss_seen.append([str((card.get("boss") as Dictionary).get("name", "")), slot]))
	replicator = HostReplicator.new()
	replicator.call("attach", get_tree(), server, arena, GameData.get_domain("net"))
	var stepper := Stepper.new()
	stepper.on_tick = _tick
	arena.add_child(stepper)


func _barrier_layer(layout: Node) -> int:
	return int(((layout.get("barriers") as Array)[0] as StaticBody3D).collision_layer)


## Un tick de l'hôte, vu au moment où sa session passe : lot d'événements aux ticks d'instantané, livré tout de suite
## à chaque miroir ; puis chaque invité fait le pas de sa prédiction (tick de l'hôte + son avance).
func _tick() -> void:
	var tick := int(server.get("tick"))
	host_layer[tick] = _barrier_layer(arena.get_node("DebordementLayout"))
	var host_duels := PvpHeroCombat.duels_open
	if tick % SNAPSHOT_EVERY == 0:
		for e: Array in (replicator.call("build", tick) as Dictionary)["events"]:
			if int(e[0]) != EventBatch.E_PVP and int(e[0]) != EventBatch.E_PVP_EVT:
				continue
			assert_bool(EventBatch.valid(e)).override_failure_message("événement refusé par EventBatch : %s" % str(e)).is_true()
			pvp_events.append(e)
			for lead: int in GUEST_LEADS:
				if int(e[0]) == EventBatch.E_PVP:
					mirrors[lead].call("apply_state", Codec.decode(e[1]))
				else:
					mirrors[lead].call("apply_event", str(e[1]), e[2])
	for lead: int in GUEST_LEADS:
		mirrors[lead].call("tick_breaches", float(tick + lead))
		guest_layer[lead][tick + lead] = _barrier_layer(layouts[lead])
	PvpHeroCombat.duels_open = host_duels


## Dernier tick dont le pas voit un calque différent de celui du tick précédent, ou −1 (le premier changement d'un
## invité peut être son alignement de départ sur l'état présent de l'hôte).
func _change_tick(by_tick: Dictionary) -> int:
	var ticks := by_tick.keys()
	ticks.sort()
	var found := -1
	for i in range(1, ticks.size()):
		if int(by_tick[ticks[i]]) != int(by_tick[ticks[i - 1]]):
			found = int(ticks[i])
	return found


func _run(frames := RUN_FRAMES) -> void:
	for i in frames:
		await get_tree().physics_frame


func test_breach_opens_on_the_guest_at_the_same_simulation_tick_as_on_the_host() -> void:
	var opens_at := float((_deb().get("breaches", {}) as Dictionary).get("first_s", 150.0))
	await _start(opens_at)
	await _run()
	# Assert : le portail de l'hôte s'est ouvert (il ne bloque plus que les monstres), et celui de chaque invité au
	# MÊME tick de simulation, quelle que soit l'avance de sa prédiction
	var host_tick := _change_tick(host_layer)
	assert_int(host_tick).is_greater(0)
	assert_int(int(host_layer[host_tick])).is_equal(Rules.ENEMY_ONLY_LAYER)
	for lead: int in GUEST_LEADS:
		assert_int(_change_tick(guest_layer[lead])).override_failure_message(
			"avance %d : portail de l'invité basculé au tick %d, hôte %d" % [lead, _change_tick(guest_layer[lead]), host_tick]) \
			.is_equal(host_tick)
		assert_int(int(mirrors[lead].get("breach_applied_tick"))).is_equal(host_tick)
	# l'annonce est partie avant son effet, datée du tick exact
	var breach_evts := pvp_events.filter(func(e: Array) -> bool:
		return int(e[0]) == EventBatch.E_PVP_EVT and str(e[1]) == "breach" and bool(e[2][0]))
	assert_int(breach_evts.size()).is_equal(1)
	assert_int(int(breach_evts[0][2][2])).is_equal(host_tick)
	assert_int(int(breach_evts[0][2][2])).is_greater(int(server.get("tick")) - RUN_FRAMES)
	assert_array(catcher.errors).is_empty()


func test_breach_closes_on_the_guest_at_the_same_simulation_tick_as_on_the_host() -> void:
	var b: Dictionary = _deb().get("breaches", {})
	await _start(float(b.get("first_s", 150.0)) + float(b.get("duration_s", 45.0)))
	await _run()
	var host_tick := _change_tick(host_layer)
	assert_int(host_tick).is_greater(0)
	assert_int(int(host_layer[host_tick])).is_equal(WORLD_LAYER)
	for lead: int in GUEST_LEADS:
		assert_int(_change_tick(guest_layer[lead])).is_equal(host_tick)
	assert_array(catcher.errors).is_empty()


func test_real_net_state_and_centre_boss_signals_reach_the_mirror() -> void:
	# Arrange : une Brèche avec boss commun (première de `boss_breaches_s`)
	var times: Array = _deb().get("boss_breaches_s", [])
	assert_array(times).is_not_empty()
	await _start(float(times[0]))
	await _run()
	var mirror: Node = mirrors[0]
	# l'état part au plus 5 fois par seconde : on attend que le dernier changement (début de vague) soit arrivé
	for i in SETTLE_FRAMES:
		if int((mirror.get("state") as Dictionary)["wave"]) == int((director.call("net_state") as Dictionary)["wave"]):
			break
		await get_tree().physics_frame
	var real: Dictionary = director.call("net_state")
	var seen: Dictionary = mirror.get("state")
	# Assert : l'état RÉEL du directeur a traversé le codec
	assert_bool(bool(real["breach_open"])).is_true()
	assert_bool(bool(seen["breach_open"])).is_true()
	assert_int(int(seen["breach_index"])).is_equal(int(real["breach_index"]))
	assert_int(int(seen["wave"])).is_equal(int(real["wave"]))
	assert_float(float(seen["threshold"])).is_equal_approx(float(real["threshold"]), TOLERANCE)
	assert_float(float(seen["clock"])).is_equal_approx(float(real["clock"]), 1.0)
	for team: String in Rules.TEAMS:
		var r: Dictionary = real["teams"][team]
		var s: Dictionary = seen["teams"][team]
		assert_float(float(r["hp_max"])).is_greater(0.0)
		assert_float(float(s["hp_max"])).is_equal_approx(float(r["hp_max"]), 1.0)
		assert_float(float(s["hp"])).is_equal_approx(float(r["hp"]), 1.0)
		assert_float(float(s["rancune"])).is_equal_approx(float(r["rancune"]), 1.0)
		# le menu d'envoi lu par le HUD de l'invité porte les mêmes motifs que celui de l'hôte
		var host_menu: Array = director.call("menu_entries", team)
		var guest_menu: Array = (s["menu"] as Array)
		assert_int(guest_menu.size()).is_greater_equal(host_menu.size())
		for i in host_menu.size():
			assert_str(str(guest_menu[i])).is_equal(str(host_menu[i]["reason"]))
	# le boss commun est apparu chez l'hôte : son signal a traversé en événement ponctuel
	var cb: Node = director.get("centre_boss")
	assert_bool(bool(cb.call("alive"))).is_true()
	assert_int(boss_seen.size()).is_equal(1)
	assert_int(int(boss_seen[0][1])).is_equal(0)
	assert_bool(bool((mirror.get("centre_boss") as Node).call("alive"))).is_true()
	assert_bool(bool(seen["boss"]["alive"])).is_true()
	assert_float(float(seen["boss"]["hp_max"])).is_equal_approx(float(real["boss"]["hp_max"]), 1.0)
	assert_array(catcher.errors).is_empty()
