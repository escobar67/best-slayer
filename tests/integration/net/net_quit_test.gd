extends GdUnitTestSuite
## Audit point 10 : fermer le jeu (bouton Quitter, fermeture de la fenêtre) en coop envoie d'abord l'adieu, puis ferme
## après un délai borné (net.json > refusal_linger_ms). Sans cela, le pair était fermé aussitôt : l'invité restait
## jusqu'au délai de grâce sur « Connexion perdue », ou l'hôte gardait un héros fantôme. Hors session : immédiat.

const Fixture := preload("res://tests/integration/net/net_fixture.gd")
const NetSession := preload("res://src/net/net_session.gd")
const FakeTransport := preload("res://src/net/fake_transport.gd")

## Délai d'attente des tests (Fixture.config : refusal_linger_ms = 50).
const LINGER_S := 0.05

var fx: RefCounted
var net: RefCounted
var quits := 0


func before_test() -> void:
	fx = Fixture.new(self)
	net = FakeTransport.new()
	quits = 0
	NetSession.take_notice()


func after_test() -> void:
	fx.call("cleanup")
	NetSession.take_notice()


func _quit() -> void:
	quits += 1


func _host() -> Node:
	var h: Node = fx.call("machine", "Host", net, Fixture.config())
	assert_int(int(h.call("host", 0, "fantassin"))).is_equal(OK)
	return h


func _guest() -> Node:
	var g: Node = fx.call("machine", "Guest", net, Fixture.config())
	g.set("hello_override", {"hero_id": "breche"})
	return g


## Hôte et invité en partie (serveur factice chez l'hôte, héros de l'invité à l'emplacement 2).
func _running_pair(server: Node) -> Array:
	var host := _host()
	var guest := _guest()
	assert_int(int(guest.call("join", "127.0.0.1"))).is_equal(OK)
	await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.LOBBY and (host.call("lobby_players") as Array).size() == 2)
	assert_int(int(host.call("start_match", "tranche", "normal", 1234))).is_equal(OK)
	await fx.call("wait_until", func() -> bool: return int(guest.get("state")) == NetSession.State.LOADING)
	guest.call("attach_arena", null, [], null)
	await fx.call("wait_until", func() -> bool: return (fx.get("loaded")["Host"] as Array).has(NetSession.ARENA))
	host.call("attach_match", server)
	var running: bool = await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.RUNNING)
	assert_bool(running).is_true()
	return [host, guest]


func test_quit_outside_a_session_is_immediate() -> void:
	# Arrange : session jamais ouverte (solo)
	var s: Node = fx.call("machine", "Solo", net, Fixture.config())
	# Act
	var delay := float(s.call("quit_delay_s"))
	var waited := float(s.call("leave_then", _quit))
	# Assert
	assert_float(delay).is_equal(0.0)
	assert_float(waited).is_equal(0.0)
	assert_int(quits).is_equal(1)


func test_host_quitting_mid_match_tells_the_guest_before_closing() -> void:
	# Arrange
	var server := Fixture.FakeServer.new()
	add_child(server)
	var pair: Array = await _running_pair(server)
	var host: Node = pair[0]
	var guest: Node = pair[1]
	# Act : l'hôte ferme le jeu
	var delay := float(host.call("quit_delay_s"))
	var waited := float(host.call("leave_then", _quit))
	var quits_at_once := quits
	var guest_closed: bool = await fx.call("wait_until", func() -> bool:
		return int(guest.get("state")) == NetSession.State.OFFLINE, 60)
	await get_tree().create_timer(LINGER_S * 3.0, true, false, true).timeout
	# Assert : attente bornée au délai de la session, l'adieu arrive (pas d'attente de reconnexion chez l'invité)
	assert_float(delay).is_equal_approx(LINGER_S, 0.001)
	assert_float(waited).is_equal_approx(LINGER_S, 0.001)
	assert_int(quits_at_once).is_equal(0)
	assert_int(quits).is_equal(1)
	assert_bool(guest_closed).is_true()
	assert_bool(bool(guest.call("is_reconnecting"))).is_false()
	assert_str(str(NetSession.notice.get("code", ""))).is_equal("host_left")
	server.queue_free()


func test_guest_quitting_mid_match_says_goodbye_to_the_host() -> void:
	# Arrange
	var server := Fixture.FakeServer.new()
	add_child(server)
	var pair: Array = await _running_pair(server)
	var host: Node = pair[0]
	var guest: Node = pair[1]
	var left: Array = []
	host.connect("peer_left", func(slot: int, reason: String) -> void: left.append([slot, reason]))
	# Act : l'invité ferme le jeu
	guest.call("leave_then", _quit)
	await fx.call("wait_until", func() -> bool: return not left.is_empty(), 60)
	await get_tree().create_timer(LINGER_S * 3.0, true, false, true).timeout
	# Assert : départ volontaire (« left »), pas une coupure gardée en grâce ; héros retiré de la partie
	assert_array(left).is_equal([[2, "left"]])
	assert_array(server.get("left")).is_equal([2])
	assert_bool(bool(host.get("registry").call("is_absent", 2))).is_false()
	assert_int(quits).is_equal(1)
	server.queue_free()


func test_second_quit_request_does_not_wait_again() -> void:
	# Arrange
	var server := Fixture.FakeServer.new()
	add_child(server)
	var pair: Array = await _running_pair(server)
	var host: Node = pair[0]
	host.call("leave_then", _quit)
	# Act : nouvelle demande (deuxième clic, fenêtre refermée) pendant l'attente
	var waited := float(host.call("leave_then", _quit))
	# Assert : on ne bloque jamais plus que le délai borné
	assert_float(waited).is_equal(0.0)
	assert_int(quits).is_equal(1)
	server.queue_free()
