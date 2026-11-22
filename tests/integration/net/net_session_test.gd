extends GdUnitTestSuite
## Plan multijoueur E10a, E11a, E11b (ADR-0016 point 3) : deux ou trois « machines » dans ce processus (une branche de
## scène et un SceneMultiplayer chacune), reliées par le transport en mémoire. Connexion et emplacement ; refus d'une
## autre data_version AVANT tout RPC ; un RPC envoyé avant `complete_auth` n'est pas exécuté ; les entrées d'un invité
## vont au héros de SON emplacement (vérifié par l'hôte, jamais lu dans le message) ; démarrage synchronisé ; invité
## muet renvoyé ; plus de connexion une fois la partie lancée ; limite de débit.

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const Handshake := preload("res://src/net/handshake.gd")

var fx: RefCounted
var net: RefCounted


func before_test() -> void:
	fx = Fixture.new(self)
	net = FakeTransport.new()
	NetSession.take_notice()


func after_test() -> void:
	fx.call("cleanup")
	NetSession.take_notice()


func _host(cfg := {}) -> Node:
	var h: Node = fx.call("machine", "Host", net, Fixture.config(cfg))
	assert_int(int(h.call("host", 0, "fantassin"))).is_equal(OK)
	return h


func _guest(branch: String, hero: String, cfg := {}) -> Node:
	var g: Node = fx.call("machine", branch, net, Fixture.config(cfg))
	g.set("hello_override", {"hero_id": hero})
	return g


## L'invité `g` rejoint l'hôte `h` ; vrai quand il est au salon des deux côtés.
func _join(g: Node, h: Node) -> bool:
	var before := (h.call("lobby_players") as Array).size()
	assert_int(int(g.call("join", "127.0.0.1"))).is_equal(OK)
	return await fx.call("wait_until", func() -> bool:
		return int(g.get("state")) == NetSession.State.LOBBY and (h.call("lobby_players") as Array).size() == before + 1)


## Hôte + invités en partie : réglages envoyés, invités « prêts » (sans arène), hôte « démarré » sur `server`.
func _run_match(host: Node, guests: Array, server: Node, guest_heroes := {}) -> bool:
	assert_int(int(host.call("start_match", "tranche", "normal", 1234))).is_equal(OK)
	for g: Node in guests:
		await fx.call("wait_until", func() -> bool: return int(g.get("state")) == NetSession.State.LOADING)
		var heroes: Array = guest_heroes.get(g, [])
		g.call("attach_arena", null, heroes, null)
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(NetSession.ARENA))
	host.call("attach_match", server)
	var all_running := func() -> bool:
		return guests.all(func(g: Node) -> bool: return int(g.get("state")) == NetSession.State.RUNNING)
	return await fx.call("wait_until", all_running)


func test_guest_is_accepted_with_a_slot_and_a_secret() -> void:
	# Arrange
	var host := _host()
	var guest := _guest("Guest", "breche")
	# Act
	var ok: bool = await _join(guest, host)
	await fx.call("wait_until", func() -> bool: return (guest.call("lobby_players") as Array).size() == 2)
	# Assert
	assert_bool(ok).is_true()
	assert_int(int(guest.get("my_slot"))).is_equal(2)
	assert_int((guest.get("my_secret") as PackedByteArray).size()).is_equal(16)
	assert_array(host.call("lobby_players")).is_equal([{"slot": 1, "hero_id": "fantassin"}, {"slot": 2, "hero_id": "breche"}])
	assert_array(guest.call("lobby_players")).is_equal(host.call("lobby_players"))
	var mp := Fixture.mp_of(host)
	assert_bool(mp.allow_object_decoding).is_false()
	assert_bool(mp.server_relay).is_false()


func test_other_data_version_is_refused_before_any_rpc() -> void:
	# Arrange
	var host := _host()
	var guest := _guest("Guest", "breche")
	guest.set("hello_override", {"data_version": GameData.data_version - 2})
	var refusals: Array = []
	guest.connect("refused", func(code: String, g: String, h: String) -> void: refusals.append([code, g, h]))
	var connected: Array = []
	Fixture.mp_of(guest).peer_connected.connect(func(id: int) -> void: connected.append(id))
	# Act
	guest.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool: return not refusals.is_empty())
	await fx.call("frames", 10)
	# Assert : motif clair, et jamais « connecté » (donc aucun RPC possible ni reçu)
	assert_array(refusals).is_equal([["data_version", str(GameData.data_version - 2), str(GameData.data_version)]])
	assert_array(connected).is_empty()
	assert_int(int(host.get("registry").call("count"))).is_equal(1)
	assert_int(int((host.get("counters") as Dictionary)["refused"])).is_equal(1)
	assert_int(int(guest.get("state"))).is_equal(NetSession.State.OFFLINE)
	assert_dict(NetSession.take_notice()).is_equal({"code": "refused",
		"args": ["data_version", str(GameData.data_version - 2), str(GameData.data_version)]})


func test_rpc_sent_before_complete_auth_is_not_executed() -> void:
	# Arrange : l'hôte, et une machine qui ne fait PAS la poignée de main (aucun auth_callback) : de son côté, elle se
	# croit connectée tout de suite et envoie des RPC à l'hôte
	var host := _host()
	var evil: Node = fx.call("machine", "Evil", net, Fixture.config())
	var emp := Fixture.mp_of(evil)
	emp.multiplayer_peer = net.call("make_client_peer", {"port": Fixture.PORT})
	await fx.call("wait_until", func() -> bool: return emp.get_peers().has(1))
	# Act
	evil.call("rpc_id", 1, "_rpc_ready")
	evil.call("rpc_id", 1, "_rpc_input", InputChannel.encode([Fixture.frame(1, Vector2.RIGHT)]))
	evil.call("rpc_id", 1, "_rpc_bye")
	await fx.call("frames", 8)
	var pending_before_timeout := Fixture.mp_of(host).get_authenticating_peers()
	# Assert : aucun gestionnaire de l'hôte n'a tourné (sinon l'expéditeur inconnu aurait été compté)
	assert_int(int((host.get("counters") as Dictionary)["unknown_sender"])).is_equal(0)
	assert_int(int(host.get("registry").call("count"))).is_equal(1)
	assert_array(pending_before_timeout).is_equal([int(emp.multiplayer_peer.get_unique_id())])
	# … et la machine muette est coupée au bout de auth_timeout_s (0,5 s)
	await get_tree().create_timer(0.7).timeout
	await fx.call("frames", 4)
	assert_array(Fixture.mp_of(host).get_authenticating_peers()).is_empty()
	assert_array(Fixture.mp_of(host).get_peers()).is_empty()


func test_guest_inputs_reach_the_hero_of_its_own_slot() -> void:
	# Arrange : deux invités (emplacements 2 et 3), partie lancée
	var host := _host()
	var a := _guest("GuestA", "breche")
	var b := _guest("GuestB", "severe")
	await _join(a, host)
	await _join(b, host)
	var server := Fixture.FakeServer.new()
	add_child(server)
	assert_bool(await _run_match(host, [a, b], server)).is_true()
	# Act : A pousse vers la droite, B vers l'arrière, chacun 6 ticks (trames du héros local)
	for t in range(1, 7):
		a.call("_on_local_frame", Fixture.frame(t, Vector2.RIGHT))
		b.call("_on_local_frame", Fixture.frame(t, Vector2.DOWN, 4))
		await get_tree().physics_frame
	await fx.call("frames", 6)
	for i in 6:
		await get_tree().physics_frame
	# Assert
	var inputs: Dictionary = server.get("inputs")
	assert_int(int(a.get("my_slot"))).is_equal(2)
	assert_int(int(b.get("my_slot"))).is_equal(3)
	assert_bool(inputs.has(2) and inputs.has(3)).is_true()
	assert_bool(inputs.has(1)).is_false()
	for f: RefCounted in inputs[2]:
		assert_vector(f.get("move")).is_equal_approx(Vector2.RIGHT, Vector2(0.01, 0.01))
	for f: RefCounted in inputs[3]:
		assert_vector(f.get("move")).is_equal_approx(Vector2.DOWN, Vector2(0.01, 0.01))
	assert_int((inputs[2] as Array).size()).is_greater_equal(5)
	server.queue_free()


func test_synchronized_start_sends_seed_mode_and_players() -> void:
	# Arrange
	var host := _host()
	var guest := _guest("Guest", "demain_9")
	await _join(guest, host)
	var server := Fixture.FakeServer.new()
	add_child(server)
	# Act
	var running: bool = await _run_match(host, [guest], server)
	# Assert : l'invité a reçu la graine, le mode et les joueurs (lui marqué « moi ») et chargé l'arène
	var setup: Dictionary = guest.get("setup")
	assert_bool(running).is_true()
	assert_int(int(setup["seed"])).is_equal(1234)
	assert_str(str(setup["mode"])).is_equal("tranche")
	assert_array(setup["players"]).is_equal([{"slot": 1, "hero_id": "fantassin", "me": false},
		{"slot": 2, "hero_id": "demain_9", "me": true}])
	assert_array(fx.get("loaded")["Guest"]).is_equal([NetSession.ARENA])
	assert_int(Rng.master_seed()).is_equal(1234)   # l'invité a semé le hasard avec la graine de l'hôte
	server.queue_free()


func test_guest_sees_heroes_where_the_host_puts_them() -> void:
	# Arrange : l'hôte a deux héros ; l'invité a leurs répliques
	var host := _host()
	var guest := _guest("Guest", "breche")
	await _join(guest, host)
	var server := Fixture.FakeServer.new()
	add_child(server)
	var host_heroes: Array = []
	var guest_heroes: Array = []
	for s in [1, 2]:
		var hh := Fixture.FakeHero.new()
		hh.slot = s
		add_child(hh)
		hh.global_position = Vector3(2.0 * s, 0.0, -1.0)
		hh.health = 50.0 + s
		host_heroes.append(hh)
		var gh := Fixture.FakeHero.new()
		gh.slot = s
		add_child(gh)
		guest_heroes.append(gh)
	server.set("hero_list", host_heroes)
	var applied: Array = []
	guest.connect("hero_state_applied", func(tick: int, _h: Array) -> void: applied.append(tick))
	# Act
	await _run_match(host, [guest], server, {guest: guest_heroes})
	await fx.call("wait_until", func() -> bool: return applied.size() >= 3)
	for i in 30:
		await get_tree().physics_frame
	# Assert : position rejointe, PV transmis, ticks croissants
	for i in 2:
		assert_vector((guest_heroes[i] as Node3D).global_position) \
			.is_equal_approx((host_heroes[i] as Node3D).global_position, Vector3(0.05, 0.05, 0.05))
	assert_array((guest_heroes[1].get("replica_states") as Array).back()).is_equal([52.0, 100.0, false])
	var sorted := applied.duplicate()
	sorted.sort()
	assert_array(applied).is_equal(sorted)
	for h in host_heroes + guest_heroes:
		(h as Node).queue_free()
	server.queue_free()


func test_new_connections_are_refused_once_the_match_is_prepared() -> void:
	# Arrange
	var host := _host()
	var guest := _guest("Guest", "breche")
	await _join(guest, host)
	host.call("start_match", "tranche", "normal", 1)
	var late := _guest("Late", "severe")
	var failures: Array = []
	late.connect("failed", func(code: String) -> void: failures.append(code))
	# Act
	late.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool: return not failures.is_empty())
	# Assert
	assert_bool(Fixture.mp_of(host).refuse_new_connections).is_true()
	assert_array(failures).is_equal(["connect_failed"])
	assert_int(int(late.get("state"))).is_equal(NetSession.State.OFFLINE)
	assert_int(int(host.get("registry").call("count"))).is_equal(2)


func test_silent_guest_is_sent_back_after_ready_timeout() -> void:
	# Arrange : délai « prêt » court ; l'invité ne répond jamais (arène jamais prête)
	var host := _host({"ready_timeout_s": 0.4})
	var guest := _guest("Guest", "breche")
	await _join(guest, host)
	var left: Array = []
	host.connect("peer_left", func(slot: int, reason: String) -> void: left.append([slot, reason]))
	# Act
	host.call("start_match", "tranche", "normal", 1)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.OFFLINE, 300)
	# Assert : renvoyé avec son motif ; l'hôte démarre seul
	assert_array(left).is_equal([[2, "ready_timeout"]])
	assert_dict(NetSession.take_notice()).is_equal({"code": "ready_timeout", "args": []})
	assert_array(fx.get("loaded")["Host"]).is_equal([NetSession.ARENA])
	assert_array(host.get("setup")["players"]).is_equal([{"slot": 1, "hero_id": "fantassin"}])


func test_loading_guest_is_kept_by_its_signs_of_life_but_not_beyond_the_hard_cap() -> void:
	# Arrange : délai « prêt » 0,4 s, donc plafond absolu 0,8 s ; l'invité charge sans fin mais envoie des signes de vie
	var host := _host({"ready_timeout_s": 0.4})
	var guest := _guest("Guest", "breche")
	await _join(guest, host)
	host.call("start_match", "tranche", "normal", 1)
	var t0 := Time.get_ticks_msec()
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	# Act : un signe de vie toutes les 0,1 s pendant 1,6 s (ou jusqu'au renvoi)
	var loading_at_600 := false
	var kicked_at := -1
	while Time.get_ticks_msec() - t0 < 1600:
		if int(guest.get("state")) == NetSession.State.OFFLINE:
			kicked_at = Time.get_ticks_msec() - t0
			break
		guest.call("rpc_id", 1, "_rpc_loading")
		await get_tree().create_timer(0.1).timeout
		if Time.get_ticks_msec() - t0 >= 600 and Time.get_ticks_msec() - t0 < 700:
			loading_at_600 = int(guest.get("state")) == NetSession.State.LOADING
	# Assert : gardé au-delà du délai simple (0,4 s), renvoyé au plafond (0,8 s) malgré les signes de vie
	assert_bool(loading_at_600).is_true()
	assert_int(kicked_at).is_between(700, 1400)
	assert_dict(NetSession.take_notice()).is_equal({"code": "ready_timeout", "args": []})


func test_guest_cut_during_the_match_stands_still_then_leaves_after_grace() -> void:
	# Arrange : délai de grâce court (0,2 s = 12 ticks), partie lancée, l'invité avance
	var host := _host({"reconnect_grace_s": 0.2})
	var guest := _guest("Guest", "breche")
	await _join(guest, host)
	var server := Fixture.FakeServer.new()
	add_child(server)
	var hero := Fixture.FakeHero.new()
	hero.slot = 2
	add_child(hero)
	server.set("hero_list", [hero])
	await _run_match(host, [guest], server)
	var left: Array = []
	host.connect("peer_left", func(slot: int, reason: String) -> void: left.append([slot, reason]))
	# Act : coupure brutale (pas de « au revoir »)
	Fixture.mp_of(guest).multiplayer_peer.close()
	await fx.call("wait_until", func() -> bool: return bool(host.get("registry").call("is_absent", 2)))
	var invulnerable_while_absent := bool(hero.net_absent)
	(server.get("inputs") as Dictionary).erase(2)
	for i in 4:
		await get_tree().physics_frame
	var while_absent: Array = (server.get("inputs") as Dictionary).get(2, [])
	await fx.call("wait_until", func() -> bool: return (server.get("left") as Array).has(2), 120)
	# Assert : immobile pendant la grâce (trames neutres), puis parti (MatchServer.leave)
	assert_bool(while_absent.is_empty()).is_false()
	for f: RefCounted in while_absent:
		assert_vector(f.get("move")).is_equal(Vector2.ZERO)
		assert_int(int(f.get("buttons"))).is_equal(0)
	assert_array(server.get("left")).is_equal([2])
	assert_array(left).is_equal([[2, "disconnected"], [2, "timeout"]])
	assert_bool(invulnerable_while_absent).is_true()   # ADR-0015 §10 : invulnérable pendant le délai de grâce
	hero.queue_free()
	server.queue_free()


## Relecture SEC-001 : un pair qui passe le bonjour mais ne termine jamais la poignée de main rend sa place.
func test_half_authenticated_peer_gives_its_slot_back() -> void:
	# Arrange : une machine qui envoie un bon bonjour, reçoit son emplacement mais n'appelle jamais complete_auth
	var host := _host()
	var half: Node = fx.call("machine", "Half", net, Fixture.config())
	var hmp := Fixture.mp_of(half)
	hmp.auth_callback = func(_id: int, _data: PackedByteArray) -> void: pass
	hmp.peer_authenticating.connect(func(id: int) -> void:
		hmp.send_auth(id, Handshake.encode_hello(Handshake.local_info("breche", "fake"))))
	hmp.multiplayer_peer = net.call("make_client_peer", {"port": Fixture.PORT})
	await fx.call("wait_until", func() -> bool: return int(host.get("registry").call("count")) == 2)
	var taken := int(host.get("registry").call("count"))
	# Act : le délai d'authentification (0,5 s) passe
	await get_tree().create_timer(0.8).timeout
	await fx.call("frames", 4)
	# Assert
	assert_int(taken).is_equal(2)
	assert_int(int(host.get("registry").call("count"))).is_equal(1)
	assert_array(host.call("lobby_players")).is_equal([{"slot": 1, "hero_id": "fantassin"}])


## Relecture SEC-002 : hors partie, les entrées d'un invité ne sont pas gardées (rien ne les consomme).
func test_inputs_sent_before_the_match_are_not_kept() -> void:
	# Arrange
	var host := _host()
	var guest := _guest("Guest", "breche")
	await _join(guest, host)
	# Act : 40 paquets au salon
	for t in 40:
		guest.call("rpc_id", 1, "_rpc_input", InputChannel.encode([Fixture.frame(t + 1, Vector2.RIGHT)]))
	await fx.call("frames", 6)
	# Assert
	var rx: RefCounted = (host.get("_receivers") as Dictionary)[2]
	assert_int(int(rx.call("pending"))).is_equal(0)


## Relecture SEC-003 : un pair refusé ne peut pas renvoyer un bon bonjour pendant le délai avant sa coupure.
func test_good_hello_after_a_refusal_is_ignored() -> void:
	# Arrange : un mauvais bonjour, puis aussitôt un bon
	var host := _host({"refusal_linger_ms": 400})
	var sneaky: Node = fx.call("machine", "Sneaky", net, Fixture.config())
	var smp := Fixture.mp_of(sneaky)
	smp.auth_callback = func(_id: int, _data: PackedByteArray) -> void: pass
	var bad := Handshake.local_info("breche", "fake")
	bad["data_version"] = 1
	smp.peer_authenticating.connect(func(id: int) -> void:
		smp.send_auth(id, Handshake.encode_hello(bad))
		smp.send_auth(id, Handshake.encode_hello(Handshake.local_info("breche", "fake"))))
	# Act
	smp.multiplayer_peer = net.call("make_client_peer", {"port": Fixture.PORT})
	await fx.call("frames", 10)
	# Assert : jamais accepté
	assert_int(int(host.get("registry").call("count"))).is_equal(1)
	assert_int(int((host.get("counters") as Dictionary)["refused"])).is_equal(1)


## Relecture SEC-003 : un pair non authentifié qui inonde l'hôte de messages d'authentification est coupé tout de suite.
func test_auth_flood_is_cut_at_once() -> void:
	# Arrange : délais longs (authentification 5 s, coupure d'un refusé 2 s) : seule la limite de messages peut couper
	var host := _host({"auth_timeout_s": 5.0, "refusal_linger_ms": 2000})
	var flood: Node = fx.call("machine", "Flood", net, Fixture.config())
	var fmp := Fixture.mp_of(flood)
	fmp.auth_callback = func(_id: int, _data: PackedByteArray) -> void: pass
	fmp.peer_authenticating.connect(func(id: int) -> void:
		for i in 20:
			fmp.send_auth(id, PackedByteArray([9, 9, 9])))
	# Act
	fmp.multiplayer_peer = net.call("make_client_peer", {"port": Fixture.PORT})
	await fx.call("frames", 12)
	# Assert : plus en attente bien avant les 5 s du délai d'authentification
	assert_array(Fixture.mp_of(host).get_authenticating_peers()).is_empty()
	assert_int(fmp.multiplayer_peer.get_connection_status()).is_equal(MultiplayerPeer.CONNECTION_DISCONNECTED)


## Relecture SEC-003 : les versions de référence de l'hôte sont figées à l'ouverture du salon (rien n'est relu ensuite).
func test_host_versions_are_frozen_when_the_lobby_opens() -> void:
	# Arrange : après host(), on change ce que donnerait un nouveau calcul
	var host := _host()
	host.set("host_info_override", {"data_version": 1})
	var guest := _guest("Guest", "breche")
	# Act
	var ok: bool = await _join(guest, host)
	# Assert : accepté selon les versions du moment de l'ouverture
	assert_bool(ok).is_true()


## Relecture SEC-007 : « au revoir » rend la place ET coupe la connexion.
func test_bye_releases_the_slot_and_closes_the_connection() -> void:
	# Arrange
	var host := _host()
	var guest := _guest("Guest", "breche")
	await _join(guest, host)
	# Act : l'invité dit au revoir mais garde sa connexion ouverte
	guest.call("rpc_id", 1, "_rpc_bye")
	await get_tree().create_timer(0.3).timeout
	await fx.call("frames", 4)
	# Assert
	assert_int(int(host.get("registry").call("count"))).is_equal(1)
	assert_array(Fixture.mp_of(host).get_peers()).is_empty()


## Relecture M5 : un invité parti pendant le chargement de l'arène de l'hôte quitte la partie au départ.
func test_guest_gone_while_the_host_loads_leaves_the_match() -> void:
	# Arrange : deux invités prêts ; l'arène de l'hôte charge (lancée) ; B coupe à ce moment-là
	var host := _host()
	var a := _guest("GuestA", "breche")
	var b := _guest("GuestB", "severe")
	await _join(a, host)
	await _join(b, host)
	host.call("start_match", "tranche", "normal", 7)
	for g: Node in [a, b]:
		await fx.call("wait_until", func() -> bool: return int(g.get("state")) == NetSession.State.LOADING)
		g.call("attach_arena", null, [], null)
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(NetSession.ARENA))
	Fixture.mp_of(b).multiplayer_peer.close()
	await fx.call("wait_until", func() -> bool: return (host.call("lobby_players") as Array).size() == 2)
	var server := Fixture.FakeServer.new()
	add_child(server)
	# Act
	host.call("attach_match", server)
	await fx.call("wait_until", func() -> bool: return int(a.get("state")) == NetSession.State.RUNNING)
	# Assert : le héros de B quitte la partie, A part sans lui
	assert_array(server.get("left")).is_equal([3])
	assert_array((host.get("setup") as Dictionary)["players"]).is_equal([{"slot": 1, "hero_id": "fantassin"},
		{"slot": 2, "hero_id": "breche"}])
	assert_bool(server.has_meta(&"online_match")).is_true()
	server.queue_free()


## Relecture M6 : quitter la session remet la prochaine partie en solo (aucune coop sans réseau ensuite).
func test_leaving_resets_the_next_match_to_solo() -> void:
	# Arrange : l'hôte a lancé son arène (MatchSettings rempli pour la coop)
	var host := _host()
	var guest := _guest("Guest", "breche")
	await _join(guest, host)
	host.call("start_match", "tranche", "normal", 7)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	guest.call("attach_arena", null, [], null)
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(NetSession.ARENA))
	var ms := get_tree().root.get_node("MatchSettings")
	var coop_players := (ms.get("players") as Array).size()
	# Act
	host.call("leave")
	# Assert
	assert_int(coop_players).is_equal(2)
	assert_array(ms.get("players")).is_empty()
	assert_str(str(ms.get("team_mode"))).is_equal("solo")


## Relecture (faible) : la liste du salon envoyée par l'hôte est vérifiée (emplacements 1 à 4, héros connus).
func test_lobby_list_from_the_host_is_validated() -> void:
	# Arrange
	var host := _host()
	var guest := _guest("Guest", "breche")
	await _join(guest, host)
	# Act : liste invalide appliquée directement chez l'invité
	guest.call("_rpc_lobby", {"players": [{"slot": 99, "hero_id": "breche"}, {"slot": 2, "hero_id": "dragon"},
		{"slot": 3, "hero_id": "severe"}]})
	guest.call("_rpc_lobby", {"players": 7})
	# Assert : seule l'entrée valide reste (le second message, illisible, est ignoré)
	assert_array(guest.call("lobby_players")).is_equal([{"slot": 3, "hero_id": "severe"}])


## Relecture (faible) : rouvrir un salon juste après l'avoir quitté marche (l'ancien serveur tenait encore le port).
func test_host_can_reopen_right_after_leaving() -> void:
	# Arrange
	var host := _host()
	host.call("leave")
	# Act
	var err := int(host.call("host", 0, "fantassin"))
	# Assert
	assert_int(err).is_equal(OK)
	assert_bool(bool(host.call("is_host"))).is_true()


func test_input_flood_is_rate_limited() -> void:
	# Arrange
	var host := _host({"input_packets_per_s_max": 100})
	var guest := _guest("Guest", "breche")
	await _join(guest, host)
	var packet := InputChannel.encode([Fixture.frame(1, Vector2.RIGHT)])
	# Act : 130 paquets d'un coup
	for i in 130:
		guest.call("rpc_id", 1, "_rpc_input", packet)
	await fx.call("frames", 6)
	# Assert
	assert_int(int((host.get("counters") as Dictionary)["rate_limited"])).is_equal(30)


func test_full_party_lets_nobody_else_in() -> void:
	# Arrange : 2 joueurs au plus
	var host := _host({"max_players": 2})
	var first := _guest("First", "breche")
	await _join(first, host)
	var second := _guest("Second", "severe")
	var failures: Array = []
	second.connect("failed", func(code: String) -> void: failures.append(code))
	# Act
	second.call("join", "127.0.0.1")
	await fx.call("wait_until", func() -> bool: return int(second.get("state")) == NetSession.State.OFFLINE)
	# Assert
	assert_int(int(host.get("registry").call("count"))).is_equal(2)
	assert_int(int(second.get("state"))).is_equal(NetSession.State.OFFLINE)
	NetSession.take_notice()
