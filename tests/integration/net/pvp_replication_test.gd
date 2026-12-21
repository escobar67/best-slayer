extends GdUnitTestSuite
## Débordement en ligne (lot 10 du plan PvP) entre deux « machines » de ce processus (transport en mémoire) : le mode
## « debordement » part sur sa carte avec les places libres tenues par des bots de l'hôte ; l'état du mode arrive dans le
## miroir de l'invité (Fanaux, Rancune, Brèches, boss), envoyé seulement quand il change ; envois et malédictions
## arrivent en événements ponctuels ; un envoi demandé par l'invité est décidé par l'hôte pour l'équipe de SON héros ; la
## fin de partie donne à chacun le résultat de SON équipe.
## Un seul processus : `Rng.authority_override = 0` ; le directeur de l'hôte est factice (il ne tire aucun hasard).

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const NetLobby := preload("res://src/net/net_lobby.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const MirrorScript := preload("res://src/gameplay/pvp/debordement_mirror.gd")
const Codec := preload("res://src/net/pvp_state_codec.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const Rng := preload("res://src/core/rng.gd")
const CoopFixture := preload("res://tests/integration/coop/coop_fixture.gd")

const GUEST_SLOT := 2
const SEED := 1234
const HP_MAX := 1200.0
const HP_HURT := 900.0
const RANCUNE := 42.0
const TOLERANCE := 0.06
const QUIET_FRAMES := 90
const START_FRAMES := 3600
## Premier test de la suite : le préchauffage des scènes répliquées de l'invité dépasse le délai court des tests.
const READY_TIMEOUT_S := 60.0
const FORGED_PING := 54321
const CUT_S := 30.0
const TEAMS_BY_SLOT := {1: "rouge", 2: "bleu", 3: "rouge", 4: "bleu"}


## Directeur factice de l'hôte : ce que `host_replicator.gd` et `net_requests.gd` lisent du vrai.
class FakeDirector extends Node:
	signal send_resolved(team: String, kind: String, ok: bool, reason: String)
	signal send_launched(team: String, kind: String, units: int)
	signal curse_changed(team: String, kind: String, active: bool, sender: String)
	signal gift_resolved(team: String, outcome: Dictionary, exploded: bool)
	signal send_pending_changed(team: String, pending: Dictionary)
	signal send_affix_announced(team: String, kind: String, affix: String)
	signal miniboss_incoming(sender: String, target: String, pos: Vector3, delay_s: float)
	var finished := false
	var confirmed: Array = []
	var centre_boss: Node = null
	var state := {}
	var asked: Array = []
	## Sans réglages de bots : le pilote de relève rend une trame immobile (le vrai pilote est testé dans integration/pvp).
	var deb := {}
	var layout := {}

	func _enter_tree() -> void:
		add_to_group(&"pvp_director")

	func breach_open() -> bool:
		return false

	func net_state() -> Dictionary:
		return state

	func request_send(team: String, kind: String, affix := "", by_slot := 0) -> Dictionary:
		asked.append([team, kind, affix, by_slot])
		send_resolved.emit(team, kind, false, "funds")
		return {"ok": false, "reason": "funds"}

	func confirm_send(team: String, by_slot := 0) -> Dictionary:
		confirmed.append([team, by_slot])
		return {"ok": true}


class PvpServer extends "res://tests/integration/net/net_fixture.gd".FakeServer:
	var team_mode := "pvp"
	var pvp_winner := ""
	var pvp_reason := ""


class PvpHero extends "res://tests/integration/net/net_fixture.gd".FakeHero:
	var pvp_team := ""
	var is_local := false


class PvpWaveManager extends "res://tests/integration/net/net_fixture.gd".FakeWaveManager:
	var versus_mirror: Node


var fx: RefCounted
var net: RefCounted
var catcher: CoopFixture.ErrorCatcher
var host: Node
var guest: Node
var server: Node
var director: FakeDirector
var host_root: Node3D
var guest_root: Node3D
var guest_server: Node
var mirror: Node
var arena_scene := ""


func before_test() -> void:
	fx = Fixture.new(self)
	net = FakeTransport.new()
	NetSession.take_notice()
	catcher = CoopFixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	Rng.authority_override = 0
	arena_scene = NetSession.arena_path(NetLobby.PVP_MAP)


func after_test() -> void:
	OS.remove_logger(catcher)
	Rng.authority_override = -1
	fx.call("cleanup")
	for n: Variant in [host_root, guest_root]:
		if is_instance_valid(n):
			(n as Node).free()
	HitQuery.rewind = null
	NetSession.take_notice()


func _heroes(root: Node, local_slot: int) -> Array:
	var out: Array = []
	for s: int in TEAMS_BY_SLOT:
		var h := PvpHero.new()
		h.slot = s
		h.pvp_team = str(TEAMS_BY_SLOT[s])
		h.is_local = s == local_slot
		root.add_child(h)
		out.append(h)
	return out


## Hôte (emplacement 1, rouge) et invité (2, bleu) en partie de Débordement, bots aux emplacements 3 et 4.
func _start() -> bool:
	host = fx.call("machine", "Host", net, Fixture.config({"ready_timeout_s": READY_TIMEOUT_S}))
	assert_int(int(host.call("host", 0, "fantassin"))).is_equal(OK)
	guest = fx.call("machine", "Guest", net, Fixture.config({"ready_timeout_s": READY_TIMEOUT_S}))
	guest.set("hello_override", {"hero_id": "breche"})
	guest.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.LOBBY and (host.call("lobby_players") as Array).size() == 2)
	host_root = Node3D.new()
	add_child(host_root)
	server = PvpServer.new()
	host_root.add_child(server)
	var host_wm := Fixture.FakeWaveManager.new()
	host_wm.name = "WaveManager"
	host_root.add_child(host_wm)
	director = FakeDirector.new()
	director.name = "DebordementDirector"
	director.state = _state()
	host_root.add_child(director)
	guest_root = Node3D.new()
	add_child(guest_root)
	guest_server = MatchServerScript.new()
	guest_server.set("team_mode", "pvp")
	guest_root.add_child(guest_server)
	var guest_wm := PvpWaveManager.new()
	guest_wm.name = "WaveManager"
	guest_wm.set("server", guest_server)
	guest_root.add_child(guest_wm)
	mirror = MirrorScript.new()
	guest_root.add_child(mirror)
	mirror.call("setup", guest_wm, guest_server, null, 30.0)
	mirror.set("remote", guest)
	mirror.set("local_team", str(TEAMS_BY_SLOT[GUEST_SLOT]))   # fait par `wave_manager.gd > _setup_versus_mirror`
	guest_wm.versus_mirror = mirror
	server.set("hero_list", _heroes(host_root, 1))
	var guest_heroes := _heroes(guest_root, GUEST_SLOT)
	assert_int(int(host.call("start_match", NetLobby.PVP_MODE, "normal", SEED))).is_equal(OK)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	guest.call("attach_arena", guest_wm, guest_heroes, guest_heroes[GUEST_SLOT - 1])
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(arena_scene), START_FRAMES)
	host.call("attach_match", server)
	return await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.RUNNING, START_FRAMES)


func _state() -> Dictionary:
	var s := Codec.blank()
	s["wave"] = 1
	s["threshold"] = 22.0
	for team: String in Codec.TEAMS:
		s["teams"][team]["hp"] = HP_MAX
		s["teams"][team]["hp_max"] = HP_MAX
	return s


func _mirror_state() -> Dictionary:
	return mirror.get("state")


func test_debordement_starts_on_its_map_with_host_bots_in_free_slots() -> void:
	assert_bool(await _start()).is_true()
	# Assert : même carte des deux côtés, 4 joueurs, bots aux places libres, vus comme tels par l'invité
	assert_array(fx.get("loaded")["Guest"]).is_equal([arena_scene])
	var setup: Dictionary = guest.get("setup")
	assert_str(str(setup["mode"])).is_equal(NetLobby.PVP_MODE)
	assert_str(str(setup["map"])).is_equal(NetLobby.PVP_MAP)
	var bots: Array = []
	var slots: Array = []
	for p: Dictionary in setup["players"]:
		slots.append(int(p["slot"]))
		if bool(p.get("bot", false)):
			bots.append(int(p["slot"]))
	assert_array(slots).is_equal([1, 2, 3, 4])
	assert_array(bots).is_equal([3, 4])
	# les bots ne quittent pas la partie de l'hôte et un rembobinage PvP est en place chez lui seulement
	assert_array(server.get("left")).is_empty()
	assert_object(host.get("pvp_rewind")).is_not_null()
	assert_object(guest.get("pvp_rewind")).is_null()
	assert_array(catcher.errors).is_empty()


func test_mode_state_reaches_the_guest_mirror() -> void:
	assert_bool(await _start()).is_true()
	await fx.call("wait_until", func() -> bool: return int(mirror.get("states_applied")) >= 1)
	var seen: Array = []
	mirror.connect("breaches_changed", func(open: bool, warn: bool) -> void: seen.append([open, warn]))
	# Act : le Fanal rouge perd des PV, les bleus gagnent de la Rancune, les Brèches s'ouvrent, le boss commun est là
	var s := _state()
	s["clock"] = 151.0
	s["teams"]["rouge"]["hp"] = HP_HURT
	s["teams"]["bleu"]["rancune"] = RANCUNE
	s["teams"]["bleu"]["curses"] = {"curse_heavy": 9.0}
	s["teams"]["bleu"]["menu"] = ["", "funds"]
	s["breach_open"] = true
	s["breach_index"] = 0
	s["breach_left"] = 44.0
	s["boss"] = {"alive": true, "hp": 5000.0, "hp_max": 11400.0, "damage": {"rouge": 10.0, "bleu": 30.0}}
	director.state = s
	await fx.call("wait_until", func() -> bool: return bool(_mirror_state()["breach_open"]))
	# Assert
	assert_float(float(_mirror_state()["teams"]["rouge"]["hp"])).is_equal_approx(HP_HURT, TOLERANCE)
	assert_float(float(mirror.call("rancune", "bleu"))).is_equal_approx(RANCUNE, TOLERANCE)
	assert_bool(bool(mirror.call("breach_open"))).is_true()
	assert_bool(bool(mirror.call("curse_active", "bleu", "curse_heavy"))).is_true()
	assert_bool(bool(mirror.call("curse_active", "rouge", "curse_heavy"))).is_false()
	assert_float(float(mirror.call("clock"))).is_greater_equal(151.0)
	assert_array(seen).is_equal([[true, false]])
	var cb: Node = mirror.get("centre_boss")
	assert_bool(bool(cb.call("alive"))).is_true()
	assert_float(float((cb.get("damage") as Dictionary)["bleu"])).is_equal(30.0)
	assert_str(mirror.call("local_team_now")).is_equal("bleu")
	var menu: Array = mirror.call("menu_entries", "bleu")
	assert_bool(bool(menu[0]["ok"])).is_true()
	assert_str(str(menu[1]["reason"])).is_equal("funds")
	assert_array(catcher.errors).is_empty()


func test_unchanged_state_is_not_sent_again() -> void:
	assert_bool(await _start()).is_true()
	await fx.call("wait_until", func() -> bool: return int(mirror.get("states_applied")) >= 1)
	var before := int(mirror.get("states_applied"))
	# Act : 1,5 s sans rien de neuf chez l'hôte
	for i in QUIET_FRAMES:
		await get_tree().physics_frame
	# Assert : aucun nouvel état ; le chrono de l'invité a tout de même avancé seul
	assert_int(int(mirror.get("states_applied"))).is_equal(before)
	assert_float(float(mirror.call("clock"))).is_greater(0.5)


func test_sends_and_curses_arrive_as_one_shot_events() -> void:
	assert_bool(await _start()).is_true()
	var got: Array = []
	mirror.connect("send_launched", func(team: String, kind: String, units: int) -> void: got.append(["send", team, kind, units]))
	mirror.connect("curse_changed", func(team: String, kind: String, on: bool, sender: String) -> void:
		got.append(["curse", team, kind, on, sender]))
	mirror.connect("gift_resolved", func(team: String, outcome: Dictionary, exploded: bool) -> void:
		got.append(["gift", team, outcome, exploded]))
	# Act
	director.send_launched.emit("rouge", "pack", 4)
	director.curse_changed.emit("bleu", "curse_fog", true, "rouge")
	director.gift_resolved.emit("bleu", {"gold": 30}, false)
	await fx.call("wait_until", func() -> bool: return got.size() >= 3)
	# Assert
	assert_array(got).is_equal([["send", "rouge", "pack", 4], ["curse", "bleu", "curse_fog", true, "rouge"],
		["gift", "bleu", {"gold": 30}, false]])
	assert_array(catcher.errors).is_empty()


func test_guest_send_is_decided_by_the_host_for_the_team_of_its_hero() -> void:
	assert_bool(await _start()).is_true()
	var refused: Array = []
	mirror.connect("send_resolved", func(team: String, kind: String, ok: bool, reason: String) -> void:
		refused.append([team, kind, ok, reason]))
	# Act : l'invité (bleu) demande un envoi en se disant rouge
	var answer: Dictionary = mirror.call("request_send", "rouge", "pack")
	await fx.call("wait_until", func() -> bool: return not refused.is_empty())
	# Assert : rien décidé chez l'invité ; l'hôte a jugé pour les bleus et son refus est revenu
	assert_str(str(answer["reason"])).is_equal("pending")
	assert_array(director.asked).is_equal([["bleu", "pack", "", GUEST_SLOT]])
	assert_array(refused).is_equal([["bleu", "pack", false, "funds"]])


func test_ally_request_affix_and_miniboss_reach_the_guest_and_its_accord_goes_back() -> void:
	assert_bool(await _start()).is_true()
	var got: Array = []
	mirror.connect("send_affix_announced", func(team: String, kind: String, affix: String) -> void:
		got.append(["affix", team, kind, affix]))
	mirror.connect("miniboss_incoming", func(sender: String, target: String, pos: Vector3, delay: float) -> void:
		got.append(["miniboss", sender, target, pos, delay]))
	await fx.call("wait_until", func() -> bool: return int(mirror.get("states_applied")) >= 1)
	var t := float(mirror.call("clock"))
	# Act : le bot allié de l'invité (emplacement 4, bleu) demande un envoi cher ; un Champion et un mini-boss partent
	director.send_pending_changed.emit("bleu", {"kind": "pack", "affix": "", "by": 4, "price": 34.0, "asked_at": t,
		"until": t + 5.0})
	director.send_affix_announced.emit("rouge", "champion", "blinde")
	director.miniboss_incoming.emit("rouge", "bleu", Vector3(4.0, 0.0, -20.0), 2.5)
	await fx.call("wait_until", func() -> bool: return got.size() >= 2 and not (mirror.call("pending_send", "bleu") as Dictionary).is_empty())
	var answer: Dictionary = mirror.call("confirm_send", "bleu", GUEST_SLOT)
	await fx.call("wait_until", func() -> bool: return not director.confirmed.is_empty())
	# Assert : l'accord est jugé chez l'hôte pour l'équipe et l'emplacement de l'invité
	assert_int(int((mirror.call("pending_send", "bleu") as Dictionary)["by"])).is_equal(4)
	assert_array(got).is_equal([["affix", "rouge", "champion", "blinde"], ["miniboss", "rouge", "bleu",
		Vector3(4.0, 0.0, -20.0), 2.5]])
	assert_str(str(answer["reason"])).is_equal("pending")
	assert_array(director.confirmed).is_equal([["bleu", GUEST_SLOT]])
	assert_array(catcher.errors).is_empty()


func test_match_end_gives_each_side_the_result_of_its_own_team() -> void:
	assert_bool(await _start()).is_true()
	var ended: Array = []
	guest_server.connect("match_ended", func(o: int, r: String, why: String) -> void: ended.append([o, r, why]))
	# Act : les bleus gagnent ; l'hôte (rouge) perd
	server.set("pvp_winner", "bleu")
	server.set("pvp_reason", "fanal")
	server.emit_signal("match_ended", MatchMath.Outcome.DEFEAT, "lost", "fanal")
	await fx.call("wait_until", func() -> bool: return not ended.is_empty())
	await fx.call("frames", 6)
	# Assert : l'invité (bleu) gagne, sans changer de scène, et les deux reviennent au salon
	assert_array(ended).is_equal([[MatchMath.Outcome.VICTORY, "won", ""]])
	assert_int(int(guest.get("state"))).is_equal(NetSession.State.LOBBY)
	assert_int(int(host.get("state"))).is_equal(NetSession.State.HOSTING)
	assert_array(fx.get("loaded")["Guest"]).is_equal([arena_scene])
	assert_object(host.get("pvp_rewind")).is_null()
	assert_array(catcher.errors).is_empty()


func test_draw_is_a_draw_for_the_guest_too() -> void:
	assert_bool(await _start()).is_true()
	var ended: Array = []
	guest_server.connect("match_ended", func(o: int, r: String, why: String) -> void: ended.append([o, r, why]))
	server.set("pvp_winner", "")
	server.set("pvp_reason", "timeout")
	server.emit_signal("match_ended", MatchMath.Outcome.DEFEAT, "lost", "draw")
	await fx.call("wait_until", func() -> bool: return not ended.is_empty())
	assert_array(ended).is_equal([[MatchMath.Outcome.DEFEAT, "lost", "draw"]])


func test_pvp_result_is_read_from_the_winning_team() -> void:
	assert_str(str(NetSession.pvp_result("bleu", "bleu", "fanal")["result"])).is_equal("won")
	assert_dict(NetSession.pvp_result("rouge", "bleu", "fanal")).is_equal(
		{"outcome": MatchMath.Outcome.DEFEAT, "result": "lost", "reason": "fanal"})
	assert_str(str(NetSession.pvp_result("", "bleu", "timeout")["reason"])).is_equal("draw")


func test_setup_refuses_the_pvp_map_outside_its_mode() -> void:
	var players := [{"slot": 1, "hero_id": "fantassin", "me": false}, {"slot": 2, "hero_id": "breche", "me": true},
		{"slot": 3, "hero_id": "severe", "me": false, "bot": true}]
	var good := {"seed": SEED, "mode": NetLobby.PVP_MODE, "difficulty": "normal", "map": NetLobby.PVP_MAP, "players": players}
	assert_bool(bool((NetSession.parse_setup(good, GUEST_SLOT)["players"] as Array)[2].get("bot", false))).is_true()
	var coop_on_pvp_map := good.duplicate(true)
	coop_on_pvp_map["mode"] = "tranche"
	assert_dict(NetSession.parse_setup(coop_on_pvp_map, GUEST_SLOT)).is_empty()
	var pvp_on_coop_map := good.duplicate(true)
	pvp_on_coop_map["map"] = "cour"
	assert_dict(NetSession.parse_setup(pvp_on_coop_map, GUEST_SLOT)).is_empty()
	var me_as_bot := good.duplicate(true)
	me_as_bot["players"][1]["bot"] = true
	assert_dict(NetSession.parse_setup(me_as_bot, GUEST_SLOT)).is_empty()


func test_with_bots_fills_free_slots_up_to_four() -> void:
	var filled := NetLobby.with_bots([{"slot": 1, "hero_id": "fantassin"}, {"slot": 3, "hero_id": "breche"}], 4, ["severe", "demain_9"])
	assert_array(filled.map(func(p: Dictionary) -> int: return int(p["slot"]))).is_equal([1, 2, 3, 4])
	assert_str(str(filled[1]["hero_id"])).is_equal("severe")
	assert_str(str(filled[3]["hero_id"])).is_equal("demain_9")
	assert_bool(filled[0].has("bot")).is_false()
	assert_int(NetLobby.with_bots(filled, 4, ["severe"]).size()).is_equal(4)


func test_forged_or_replayed_pong_never_changes_the_measured_rtt() -> void:
	assert_bool(await _start()).is_true()
	# Arrange : un vrai aller-retour mesuré
	await fx.call("wait_until", func() -> bool: return (host.get("app_rtt_ms") as Dictionary).has(GUEST_SLOT))
	var measured := float((host.get("app_rtt_ms") as Dictionary)[GUEST_SLOT])
	var ticking: RefCounted = host.get("_ticking")
	# Act : un écho dont l'hôte n'a jamais envoyé le numéro
	ticking.call("_pong_now", GUEST_SLOT, FORGED_PING)
	# Assert : ignoré et compté ; l'aller-retour ne bouge pas
	assert_int(int((host.get("counters") as Dictionary).get("bad_pong", 0))).is_equal(1)
	assert_float(float((host.get("app_rtt_ms") as Dictionary)[GUEST_SLOT])).is_equal(measured)
	# un numéro déjà revenu ne compte pas deux fois
	var sent: Dictionary = (ticking.get("_pings") as Dictionary).get(GUEST_SLOT, {})
	sent[FORGED_PING] = Time.get_ticks_msec() - 40
	ticking.call("_pong_now", GUEST_SLOT, FORGED_PING)
	var once := float((host.get("app_rtt_ms") as Dictionary)[GUEST_SLOT])
	ticking.call("_pong_now", GUEST_SLOT, FORGED_PING)
	assert_float(float((host.get("app_rtt_ms") as Dictionary)[GUEST_SLOT])).is_equal(once)
	assert_int(int((host.get("counters") as Dictionary).get("bad_pong", 0))).is_equal(2)


func test_cut_guest_hero_is_taken_over_by_a_host_bot_and_stays_vulnerable() -> void:
	assert_bool(await _start()).is_true()
	await fx.call("wait_until", func() -> bool: return (host.get("app_rtt_ms") as Dictionary).has(GUEST_SLOT))
	var hero: Node = server.call("hero_in_slot", GUEST_SLOT)
	var rewind: RefCounted = host.get("pvp_rewind")
	(rewind.get("rewind_ticks") as Dictionary)[GUEST_SLOT] = 9
	# Act : la liaison de l'invité tombe
	guest.call("simulate_cut", CUT_S)
	await fx.call("wait_until", func() -> bool: return bool(host.get("registry").call("is_absent", GUEST_SLOT)))
	await fx.call("frames", 4)
	# Assert : pas de corps invulnérable ; un pilote de bot tient le héros, ses coups ne sont plus rembobinés
	assert_bool(bool(hero.get("net_absent"))).is_false()
	assert_bool(((host.get("_ticking") as RefCounted).get("_relief") as Dictionary).has(GUEST_SLOT)).is_true()
	assert_bool((rewind.get("rewind_ticks") as Dictionary).has(GUEST_SLOT)).is_false()
	assert_array((server.get("inputs") as Dictionary).get(GUEST_SLOT, [])).is_not_empty()
	assert_array(server.get("left")).is_empty()
