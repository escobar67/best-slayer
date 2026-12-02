extends GdUnitTestSuite
## Signal de coop en ligne (idée retenue par Juan David le 2026-12-02) : le signal d'un invité passe par l'hôte, qui
## l'affiche et le renvoie aux autres sans le renvoyer à son auteur ; celui de l'hôte arrive chez l'invité ; une demande
## hors de l'arène ou trop rapprochée de la précédente est refusée par l'hôte. Hôte et invité dans un seul processus
## (transport en mémoire), affichage remplacé par un enregistreur.

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const Rng := preload("res://src/core/rng.gd")

const GUEST_SLOT := 2
const SEED := 20261202


## Remplace `hud_signals.gd` : note chaque signal reçu.
class Recorder extends Node:
	var got: Array = []

	func receive(slot: int, kind: String, pos: Vector3, ref: int) -> void:
		got.append([slot, kind, pos, ref])


var fx: RefCounted
var net: RefCounted
var host: Node
var guest: Node
var host_root: Node3D
var guest_root: Node3D
var host_seen: Recorder
var guest_seen: Recorder


func before_test() -> void:
	fx = Fixture.new(self)
	net = FakeTransport.new()
	NetSession.take_notice()
	Rng.begin_match(SEED)


func after_test() -> void:
	fx.call("cleanup")
	for n: Variant in [host_root, guest_root]:
		if is_instance_valid(n):
			(n as Node).free()
	NetSession.take_notice()


func _heroes_for(server: Node, parent: Node) -> Array:
	var out: Array = []
	for s in [1, GUEST_SLOT]:
		var h := Fixture.OfferHero.new()
		h.slot = s
		parent.add_child(h)
		server.call("register_hero", h)
		out.append(h)
	return out


## Hôte et invité en partie, chacun avec son enregistreur de signaux.
func _start() -> bool:
	host = fx.call("machine", "Host", net, Fixture.config())
	assert_int(int(host.call("host", 0, "fantassin"))).is_equal(OK)
	guest = fx.call("machine", "Guest", net, Fixture.config())
	guest.set("hello_override", {"hero_id": "breche"})
	guest.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.LOBBY and (host.call("lobby_players") as Array).size() == 2)
	host_root = Node3D.new()
	add_child(host_root)
	var host_server := MatchServerScript.new()
	host_server.set("team_mode", "coop")
	host_root.add_child(host_server)
	_heroes_for(host_server, host_root)
	var host_wm := Fixture.FakeWaveManager.new()
	host_wm.name = "WaveManager"
	host_root.add_child(host_wm)
	guest_root = Node3D.new()
	add_child(guest_root)
	var guest_server := MatchServerScript.new()
	guest_root.add_child(guest_server)
	var wm := Fixture.FakeWaveManager.new()
	wm.name = "WaveManager"
	wm.set("server", guest_server)
	guest_root.add_child(wm)
	var guest_heroes := _heroes_for(guest_server, guest_root)
	host_seen = Recorder.new()
	host_root.add_child(host_seen)
	guest_seen = Recorder.new()
	guest_root.add_child(guest_seen)
	host.set("signals_hud", host_seen)
	guest.set("signals_hud", guest_seen)
	assert_int(int(host.call("start_match", "tranche", "normal", SEED))).is_equal(OK)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	guest.call("attach_arena", wm, guest_heroes, null)
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(NetSession.ARENA))
	host.call("attach_match", host_server)
	return await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.RUNNING)


func test_guest_signal_reaches_the_host_and_is_not_echoed_back() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	# Act
	guest.call("send_signal", GUEST_SLOT, "rally", Vector3(3, 0, 4), 0)
	await fx.call("wait_until", func() -> bool: return not host_seen.got.is_empty())
	await fx.call("frames", 10)
	# Assert : l'emplacement vient de l'expéditeur vérifié par l'hôte ; l'invité ne reçoit pas son propre signal
	assert_array(host_seen.got).is_equal([[GUEST_SLOT, "rally", Vector3(3, 0, 4), 0]])
	assert_array(guest_seen.got).is_empty()


func test_host_signal_reaches_the_guest() -> void:
	assert_bool(await _start()).is_true()
	host.call("send_signal", 1, "enemy", Vector3(-5, 0, 2), 0)
	await fx.call("wait_until", func() -> bool: return not guest_seen.got.is_empty())
	assert_array(guest_seen.got).is_equal([[1, "enemy", Vector3(-5, 0, 2), 0]])


func test_host_refuses_out_of_bounds_and_too_frequent_guest_signals() -> void:
	# Arrange
	assert_bool(await _start()).is_true()
	# Act : une demande forgée hors de l'arène, puis deux signaux à la suite (le second dans le délai)
	guest.call("send_request", "signal", {"kind": "rally", "pos": Vector3(5000, 0, 0), "ref": 0})
	guest.call("send_signal", GUEST_SLOT, "object", Vector3(1, 0, 1), 0)
	guest.call("send_signal", GUEST_SLOT, "rally", Vector3(2, 0, 2), 0)
	await fx.call("wait_until", func() -> bool: return int((host.get("counters") as Dictionary).get("refused_requests", 0)) >= 2)
	await fx.call("frames", 10)
	# Assert : seul le premier signal valide est passé
	assert_array(host_seen.got).is_equal([[GUEST_SLOT, "object", Vector3(1, 0, 1), 0]])
	assert_int(int((host.get("counters") as Dictionary)["refused_requests"])).is_equal(2)
