extends GdUnitTestSuite
## Plan multijoueur E26 (reconnexion, Q10 : 60 s de grâce) entre deux « machines » de ce processus (transport en
## mémoire) : un invité coupé revient avec son secret dans le délai et retrouve son emplacement, son héros et un monde à
## jour (image complète des entités de l'hôte) ; un mauvais secret est refusé ; après le délai de grâce l'hôte le
## refuse et l'invité finit sa partie (gains de méta gardés, retour au menu). `refuse_new_connections` ne laisse passer
## que les reconnexions attendues.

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


func test_cut_guest_comes_back_with_its_secret_and_finds_its_slot_and_a_fresh_world() -> void:
	# Arrange : un ennemi vu des deux côtés
	assert_bool(await _start({}, {"reconnect_retry_s": 0.1})).is_true()
	var old_foe := _enemy(1, Vector3(-3.0, 0.0, 5.0))
	await fx.call("wait_until", func() -> bool: return _guest_entity(old_foe) != null)
	var secret: PackedByteArray = guest.get("my_secret")
	var joined: Array = []
	host.connect("peer_joined", func(slot: int) -> void: joined.append(slot))
	# Act : coupure ; pendant ce temps un ennemi part et un autre arrive chez l'hôte
	guest.call("simulate_cut", 0.3)
	await fx.call("wait_until", func() -> bool: return bool(host.get("registry").call("is_absent", GUEST_SLOT)))
	var absent_hero := bool(host_heroes[1].net_absent)
	var open_for_return := not Fixture.mp_of(host).refuse_new_connections
	old_foe.free()
	var new_foe := _enemy(2, Vector3(4.0, 0.0, 6.0))
	for i in 12:
		await get_tree().physics_frame
	var back: bool = await fx.call("wait_until", func() -> bool: return not bool(guest.call("is_reconnecting")), 300)
	await fx.call("frames", 10)
	# Assert : même emplacement et même secret, héros rendu, monde de l'hôte, plus personne d'autre admis
	assert_bool(absent_hero).is_true()
	assert_bool(open_for_return).is_true()
	assert_bool(back).is_true()
	assert_array(joined).is_equal([GUEST_SLOT])
	assert_int(int(guest.get("my_slot"))).is_equal(GUEST_SLOT)
	assert_array(Array(guest.get("my_secret"))).is_equal(Array(secret))
	assert_bool(bool(host.get("registry").call("is_absent", GUEST_SLOT))).is_false()
	assert_bool(bool(host_heroes[1].net_absent)).is_false()
	assert_bool(Fixture.mp_of(host).refuse_new_connections).is_true()
	assert_object(_guest_entity(new_foe)).is_not_null()
	assert_int(int((guest.get("_world") as RefCounted).call("replica_count"))).is_equal(1)
	# Ses entrées arrivent de nouveau à son héros chez l'hôte
	(server.get("inputs") as Dictionary).erase(GUEST_SLOT)
	for t in 6:
		guest.call("_on_local_frame", Fixture.frame(1000 + t, Vector2(0, 1)))   # trame de son héros local
		await get_tree().physics_frame
	var got: bool = await fx.call("wait_until", func() -> bool:
		return not ((server.get("inputs") as Dictionary).get(GUEST_SLOT, []) as Array).is_empty())
	assert_bool(got).is_true()
	assert_bool(int(guest.get("state")) == NetSession.State.RUNNING).is_true()
	new_foe.queue_free()
	assert_array(catcher.errors).is_empty()


func test_wrong_secret_is_refused_and_the_slot_keeps_waiting() -> void:
	# Arrange : l'invité est coupé (il ne revient pas pendant le test)
	assert_bool(await _start({}, {"reconnect_retry_s": 30.0})).is_true()
	guest.call("simulate_cut", 30.0)
	await fx.call("wait_until", func() -> bool: return bool(host.get("registry").call("is_absent", GUEST_SLOT)))
	var thief: Node = fx.call("machine", "Thief", net, Fixture.config())
	var wrong := PackedByteArray()
	wrong.resize(16)
	wrong.fill(9)
	thief.set("hello_override", {"rejoin_slot": GUEST_SLOT, "rejoin_secret": wrong})
	var codes: Array = []
	thief.connect("refused", func(code: String, _g: String, _h: String) -> void: codes.append(code))
	# Act
	thief.call("join", "127.0.0.1")
	var refused: bool = await fx.call("wait_until", func() -> bool: return not codes.is_empty())
	# Assert
	assert_bool(refused).is_true()
	assert_array(codes).is_equal([Handshake.CODE_BAD_REJOIN])
	assert_bool(bool(host.get("registry").call("is_absent", GUEST_SLOT))).is_true()


func test_a_new_player_is_never_let_in_during_the_match() -> void:
	# Arrange : une place attend son joueur (connexions ouvertes pour son retour)
	assert_bool(await _start({}, {"reconnect_retry_s": 30.0})).is_true()
	guest.call("simulate_cut", 30.0)
	await fx.call("wait_until", func() -> bool: return bool(host.get("registry").call("is_absent", GUEST_SLOT)))
	var stranger: Node = fx.call("machine", "Stranger", net, Fixture.config())
	var codes: Array = []
	stranger.connect("refused", func(code: String, _g: String, _h: String) -> void: codes.append(code))
	# Act : un bonjour sans secret
	stranger.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool: return not codes.is_empty())
	# Assert
	assert_array(codes).is_equal([Handshake.CODE_IN_PROGRESS])


func test_return_after_the_grace_delay_ends_the_guest_match_with_its_gains() -> void:
	# Arrange : grâce de 0,2 s chez l'hôte ; l'invité réessaie trop tard et abandonne au bout de 0,6 s
	assert_bool(await _start({"reconnect_grace_s": 0.2}, {"reconnect_retry_s": 0.4, "reconnect_grace_s": 0.6})).is_true()
	var prof: RefCounted = guest.get("profile_sink")
	# Act
	guest.call("simulate_cut", 0.4)
	await fx.call("wait_until", func() -> bool: return (server.get("left") as Array).has(GUEST_SLOT), 120)
	var refusing := Fixture.mp_of(host).refuse_new_connections
	var ended: bool = await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.OFFLINE, 240)
	# Assert : parti chez l'hôte ; chez l'invité, défaite avec gains gardés et retour au menu avec le bilan
	assert_bool(refusing).is_true()
	assert_bool(ended).is_true()
	assert_str(str((prof.get("records") as Array)[0][0])).is_equal("lost")
	assert_str(str(NetSession.notice.get("code"))).is_equal("host_left")
	assert_array(fx.get("loaded")["Guest"]).contains([NetSession.MENU])


## « Rejouer ensemble » (retour du test du 2026-11-22, relecture) : un invité coupé juste avant la fin de la partie revient
## quand l'hôte est déjà au salon. L'hôte l'accueille comme un nouveau venu (nouveau secret) : l'invité rejoint ce salon,
## à l'accueil, au lieu d'attendre une reprise qui ne viendra jamais ; sa partie compte une défaite (gains gardés).
func test_guest_cut_at_the_match_end_comes_back_into_the_kept_lobby() -> void:
	# Arrange : coupure de l'invité ; l'hôte la voit
	assert_bool(await _start({}, {"reconnect_retry_s": 0.1})).is_true()
	var old_secret: PackedByteArray = guest.get("my_secret")
	guest.call("simulate_cut", 0.5)
	await fx.call("wait_until", func() -> bool: return bool(host.get("registry").call("is_absent", GUEST_SLOT)))
	# Act : la partie finit pendant la coupure (l'hôte revient au salon), puis l'invité revient
	server.emit_signal("match_ended", 2, "lost", "team_wiped")
	var in_lobby: bool = await fx.call("wait_until", func() -> bool:
		return bool(guest.call("is_in_lobby")) and (host.call("lobby_players") as Array).size() == 2, 300)
	# Assert
	assert_bool(in_lobby).is_true()
	assert_bool(bool(guest.call("is_reconnecting"))).is_false()
	assert_int(int(host.get("state"))).is_equal(NetSession.State.HOSTING)
	assert_bool(Array(guest.get("my_secret")) != Array(old_secret)).is_true()   # admis comme un nouveau venu
	assert_array(fx.get("loaded")["Guest"]).contains([NetSession.MENU])   # l'accueil, où le salon s'ouvre
	var records: Array = (guest.get("profile_sink") as RefCounted).get("records")
	assert_int(records.size()).is_equal(1)
	assert_str(str(records[0][0])).is_equal("lost")
	assert_array(catcher.errors).is_empty()
