extends GdUnitTestSuite
## Audit point 51 entre deux « machines » de ce processus (transport en mémoire) : quand l'empreinte des PV de l'invité
## diffère de celle de l'hôte `hash_resync_after` fois de suite (net.json), l'invité demande une image complète des
## entités ; l'hôte la lui envoie (au plus une toutes les `image_request_cooldown_s`) et ses répliques se recalent.

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const EventBatch := preload("res://src/net/event_batch.gd")
const Handshake := preload("res://src/net/handshake.gd")
const Rng := preload("res://src/core/rng.gd")
const CoopFixture := preload("res://tests/integration/coop/coop_fixture.gd")

const GUEST_SLOT := 2

var fx: RefCounted
var net: RefCounted
var catcher: CoopFixture.ErrorCatcher
var host: Node
var guest: Node
var server: Node
var host_root: Node3D
var guest_root: Node3D
var guest_server: Node
var host_heroes: Array = []


func before_test() -> void:
	fx = Fixture.new(self)
	net = FakeTransport.new()
	NetSession.take_notice()
	catcher = CoopFixture.ErrorCatcher.new()
	OS.add_logger(catcher)
	Rng.authority_override = 0


func after_test() -> void:
	OS.remove_logger(catcher)
	Rng.authority_override = -1
	fx.call("cleanup")
	for n: Variant in [host_root, guest_root]:
		if is_instance_valid(n):
			(n as Node).free()
	for n in get_tree().root.get_children():
		if n.name == "ReconnectOverlay":
			n.free()
	NetSession.take_notice()


## Hôte (emplacement 1) et invité (2) en partie, réglages `host_cfg` / `guest_cfg` en plus de ceux des tests.
func _start(host_cfg := {}, guest_cfg := {}) -> bool:
	host = fx.call("machine", "Host", net, Fixture.config(host_cfg))
	assert_int(int(host.call("host", 0, "fantassin"))).is_equal(OK)
	guest = fx.call("machine", "Guest", net, Fixture.config(guest_cfg))
	guest.set("hello_override", {"hero_id": "breche"})
	guest.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.LOBBY and (host.call("lobby_players") as Array).size() == 2)
	host_root = Node3D.new()
	add_child(host_root)
	server = Fixture.FakeServer.new()
	host_root.add_child(server)
	var host_wm := Fixture.FakeWaveManager.new()
	host_wm.name = "WaveManager"
	host_root.add_child(host_wm)
	guest_root = Node3D.new()
	add_child(guest_root)
	guest_server = MatchServerScript.new()
	guest_root.add_child(guest_server)
	var guest_wm := Fixture.FakeWaveManager.new()
	guest_wm.name = "WaveManager"
	guest_wm.set("server", guest_server)
	guest_root.add_child(guest_wm)
	host_heroes = []
	var guest_heroes: Array = []
	for s in [1, GUEST_SLOT]:
		var hh := Fixture.FakeHero.new()
		hh.slot = s
		host_root.add_child(hh)
		host_heroes.append(hh)
		var gh := Fixture.FakeHero.new()
		gh.slot = s
		guest_root.add_child(gh)
		guest_heroes.append(gh)
	server.set("hero_list", host_heroes)
	assert_int(int(host.call("start_match", "tranche", "normal", 1234))).is_equal(OK)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	guest.call("attach_arena", guest_wm, guest_heroes, null)
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(NetSession.ARENA))
	host.call("attach_match", server)
	return await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.RUNNING)


func _enemy(kind: int, pos: Vector3) -> Node3D:
	var e := Fixture.FakeEnemy.new(EventBatch.SCENES[kind])
	e.position = pos
	host_root.add_child(e)
	return e


func _ref(n: Node) -> int:
	return int((host.get("_replicator") as RefCounted).call("ref_of", n))


func _guest_entity(n: Node) -> Node:
	return (guest.get("_world") as RefCounted).call("entity", _ref(n))


func test_repeated_hash_mismatch_asks_a_full_image_and_resyncs_health() -> void:
	# Arrange : un ennemi blessé vu des deux côtés, puis la réplique de l'invité faussée (morte chez lui seul : l'écart
	# ne se corrige pas par les instantanés)
	assert_bool(await _start({}, {"hash_resync_after": 2})).is_true()
	var foe := _enemy(1, Vector3(-3.0, 0.0, 5.0))
	foe.set("health", 25.0)
	await fx.call("wait_until", func() -> bool: return _guest_entity(foe) != null)
	var world: RefCounted = guest.get("_world")
	var stale: Node = _guest_entity(foe)
	stale.set("is_dead", true)
	var stale_id := stale.get_instance_id()
	# Act : au moins deux empreintes (une par seconde) différentes de suite
	var fixed: bool = await fx.call("wait_until", func() -> bool:
		var n: Node = _guest_entity(foe)
		return n != null and n.get_instance_id() != stale_id and not bool(n.get("is_dead")) \
			and is_equal_approx(float(n.get("health")) / float(n.get("max_health")), 25.0 / 40.0), 600)
	# Assert : image demandée une fois, appliquée, PV recalés, empreintes de nouveau égales
	var c: Dictionary = world.get("counters")
	assert_bool(fixed).is_true()
	assert_int(int(c.get("resync_requests", 0))).is_equal(1)
	assert_int(int(c.get("images", 0))).is_equal(1)
	var ok_before := int(c["hash_ok"])
	await fx.call("wait_until", func() -> bool: return int(c["hash_ok"]) > ok_before, 600)
	assert_int(int(c["hash_ok"])).is_greater(ok_before)
	assert_int(int(c.get("resync_requests", 0))).is_equal(1)
	assert_int(int((host.get("counters") as Dictionary).get("images_sent", 0))).is_equal(1)
	foe.queue_free()
	assert_array(catcher.errors).is_empty()
