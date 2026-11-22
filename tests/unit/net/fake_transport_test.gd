extends GdUnitTestSuite
## Plan multijoueur E09b / ADR-0016 point 10 : le transport en mémoire relie un client à son serveur, sait RETARDER
## (en polls du destinataire) et PERDRE les envois NON FIABLES seulement : un envoi fiable arrive toujours, dans l'ordre.

const FakeTransport := preload("res://src/net/fake_transport.gd")

const PORT := 7
const COUNT := 12


var net: RefCounted
var server: MultiplayerPeer
var client: MultiplayerPeer


func before_test() -> void:
	net = FakeTransport.new()
	server = net.call("make_server_peer", {"port": PORT, "max_players": 4})
	client = net.call("make_client_peer", {"address": "fake", "port": PORT})


func _poll_both(times: int) -> void:
	for i in times:
		client.poll()
		server.poll()


## Envoie COUNT paquets [i] du client vers le serveur dans le mode `mode` ; renvoie les octets reçus dans l'ordre.
func _send_and_collect(mode: int, polls: int) -> Array:
	client.set_target_peer(1)
	client.set_transfer_mode(mode)
	for i in COUNT:
		client.put_packet(PackedByteArray([i]))
	var got: Array = []
	for i in polls:
		server.poll()
		while server.get_available_packet_count() > 0:
			got.append(int(server.get_packet()[0]))
	return got


func test_client_connects_to_the_server_of_its_port() -> void:
	# Arrange
	var connected: Array[int] = []
	server.peer_connected.connect(func(id: int) -> void: connected.append(id))
	# Act
	_poll_both(2)
	# Assert
	assert_int(client.get_connection_status()).is_equal(MultiplayerPeer.CONNECTION_CONNECTED)
	assert_array(connected).is_equal([client.get_unique_id()])


func test_connection_is_refused_when_the_server_refuses_new_connections() -> void:
	server.refuse_new_connections = true
	_poll_both(2)
	assert_int(client.get_connection_status()).is_equal(MultiplayerPeer.CONNECTION_DISCONNECTED)


func test_unreliable_sends_can_be_lost() -> void:
	# Arrange
	_poll_both(2)
	net.set("unreliable_loss_every", 3)
	# Act
	var got := _send_and_collect(MultiplayerPeer.TRANSFER_MODE_UNRELIABLE_ORDERED, 3)
	# Assert : 1 sur 3 jeté (le 3e, le 6e…), le reste dans l'ordre
	assert_array(got).is_equal([0, 1, 3, 4, 6, 7, 9, 10])
	assert_int(int(net.get("dropped_unreliable"))).is_equal(COUNT / 3)


func test_reliable_sends_are_never_lost_and_keep_their_order() -> void:
	# Arrange : même réglage de perte, et un retard
	_poll_both(2)
	net.set("unreliable_loss_every", 2)
	net.set("reliable_delay_polls", 2)
	# Act
	var got := _send_and_collect(MultiplayerPeer.TRANSFER_MODE_RELIABLE, 4)
	# Assert
	assert_array(got).is_equal(range(COUNT))
	assert_int(int(net.get("dropped_unreliable"))).is_equal(0)


func test_unreliable_sends_can_be_delayed() -> void:
	# Arrange
	_poll_both(2)
	net.set("unreliable_delay_polls", 3)
	client.set_target_peer(1)
	client.set_transfer_mode(MultiplayerPeer.TRANSFER_MODE_UNRELIABLE)
	client.put_packet(PackedByteArray([42]))
	# Act / Assert : rien aux 3 premiers polls, livré au 4e
	for i in 3:
		server.poll()
		assert_int(server.get_available_packet_count()).is_equal(0)
	server.poll()
	assert_int(server.get_available_packet_count()).is_equal(1)
	assert_int(server.get_packet_peer()).is_equal(client.get_unique_id())
	assert_int(int(server.get_packet()[0])).is_equal(42)


func test_closing_the_client_disconnects_it_from_the_server() -> void:
	# Arrange
	_poll_both(2)
	var gone: Array[int] = []
	server.peer_disconnected.connect(func(id: int) -> void: gone.append(id))
	# Act
	client.close()
	server.poll()
	# Assert
	assert_array(gone).is_equal([client.get_unique_id()])
