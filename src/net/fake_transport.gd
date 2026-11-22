extends "res://src/net/net_transport.gd"
## Transport EN MÉMOIRE pour les tests (ADR-0016 point 1 et 10 ; plan multijoueur E09b) : de vrais `MultiplayerPeer`
## (MultiplayerPeerExtension en GDScript, vérifié en Godot 4.7.2 avec SceneMultiplayer : authentification, RPC,
## délai d'authentification), sans socket ni temps réel. Les pairs fabriqués par UNE instance de FakeTransport forment
## un réseau : un client se connecte au serveur du même port à son premier `poll`.
## Il sait RETARDER (en nombre de `poll` du destinataire, donc déterministe) et PERDRE les envois NON FIABLES
## seulement : un envoi fiable n'est jamais perdu et garde son ordre (jeter un envoi fiable au-dessus d'ENet le perdrait
## pour de bon, ADR-0016 point 10). Debug et tests uniquement : jamais proposé par le menu.
##
## Exemple :
##   var net := FakeTransport.new()
##   net.unreliable_loss_every = 4          # un envoi non fiable sur 4 jeté
##   net.unreliable_delay_polls = 2         # livré au 3e poll du destinataire
##   host_mp.multiplayer_peer = net.make_server_peer({"port": 1, "max_players": 4})
##   guest_mp.multiplayer_peer = net.make_client_peer({"address": "fake", "port": 1})

## Un envoi non fiable sur N est jeté (0 = aucune perte). Compté dans l'ordre des envois : déterministe.
var unreliable_loss_every := 0
## Retard des envois non fiables et fiables, en polls du destinataire (0 = livré au poll suivant).
var unreliable_delay_polls := 0
var reliable_delay_polls := 0
## Compteurs : envois fiables, envois non fiables, envois non fiables jetés.
var sent_reliable := 0
var sent_unreliable := 0
var dropped_unreliable := 0

## Port → pair serveur à l'écoute.
var _servers := {}
## Prochain identifiant de client (déterministe : 1001, 1002…). Volontairement loin des numéros d'emplacement (1 à 4) :
## un test qui confondrait identifiant de pair et emplacement échoue.
var _next_id := 1001


func transport_name() -> String:
	return "fake"


## Octets reçus et envoyés par le pair `peer` depuis le dernier appel.
func traffic(peer: MultiplayerPeer) -> Dictionary:
	var p := peer as Peer
	if p == null:
		return {}
	var out := {"in": p.bytes_in, "out": p.bytes_out}
	p.bytes_in = 0
	p.bytes_out = 0
	return out


## Serveur en mémoire sur `config.port` pour `config.max_players − 1` clients.
func make_server_peer(config: Dictionary) -> MultiplayerPeer:
	var port := int(config.get("port", 0))
	if _servers.has(port) and is_instance_valid(_servers[port]) \
			and (_servers[port] as MultiplayerPeer).get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTED:
		last_error = "bind_failed"
		return null
	var p := Peer.new()
	p.net = self
	p.uid = 1
	p.server = true
	p.port = port
	p.max_clients = maxi(int(config.get("max_players", 4)) - 1, 1) + maxi(int(config.get("spare_connections", 0)), 0)
	p.status = MultiplayerPeer.CONNECTION_CONNECTED
	_servers[port] = p
	last_error = ""
	return p


## Client en mémoire vers le port `target.port` (l'adresse est ignorée) ; il se connecte à son premier poll.
func make_client_peer(target: Dictionary) -> MultiplayerPeer:
	var p := Peer.new()
	p.net = self
	p.uid = _next_id
	_next_id += 1
	p.port = int(target.get("port", 0))
	p.status = MultiplayerPeer.CONNECTION_CONNECTING
	last_error = ""
	return p


## Serveur à l'écoute sur `port`, ou null (usage interne des pairs).
func server_on(port: int) -> MultiplayerPeer:
	var s: Variant = _servers.get(port)
	return s as MultiplayerPeer if is_instance_valid(s) else null


## Vrai si l'envoi suivant, de mode `mode`, doit être jeté (non fiable seulement). Compte l'envoi (usage interne).
func should_drop(mode: int) -> bool:
	if mode == MultiplayerPeer.TRANSFER_MODE_RELIABLE:
		sent_reliable += 1
		return false
	sent_unreliable += 1
	if unreliable_loss_every > 0 and sent_unreliable % unreliable_loss_every == 0:
		dropped_unreliable += 1
		return true
	return false


## Retard d'un envoi de mode `mode`, en polls du destinataire (usage interne).
func delay_for(mode: int) -> int:
	return reliable_delay_polls if mode == MultiplayerPeer.TRANSFER_MODE_RELIABLE else unreliable_delay_polls


## Pair en mémoire. Les paquets reçus attendent dans `_inbox` jusqu'à leur poll de livraison, puis passent dans `_ready`
## (lus par SceneMultiplayer : `get_packet_peer`, `get_packet_channel`, `get_packet_mode` décrivent le paquet de TÊTE,
## comme ENet ; `get_packet` le retire).
class Peer extends MultiplayerPeerExtension:
	var net: RefCounted
	var uid := 0
	var server := false
	var port := 0
	var max_clients := 3
	var status := MultiplayerPeer.CONNECTION_DISCONNECTED
	var _target := 0
	var _mode := MultiplayerPeer.TRANSFER_MODE_RELIABLE
	var _channel := 0
	var _refuse := false
	var _clock := 0
	## Identifiant → pair distant relié.
	var _links := {}
	var _inbox: Array = []
	var _ready: Array = []
	var _connect_events: Array[int] = []
	var bytes_in := 0
	var bytes_out := 0
	var _disconnect_events: Array[int] = []

	func _get_available_packet_count() -> int:
		return _ready.size()

	func _get_max_packet_size() -> int:
		return 1 << 24

	func _get_packet_script() -> PackedByteArray:
		if _ready.is_empty():
			return PackedByteArray()
		return (_ready.pop_front() as Dictionary)["data"]

	func _put_packet_script(buffer: PackedByteArray) -> Error:
		if status != MultiplayerPeer.CONNECTION_CONNECTED:
			return ERR_UNCONFIGURED
		var targets: Array = []
		if _target == 0:
			targets = _links.keys()
		elif _target > 0:
			targets = [_target]
		else:
			targets = _links.keys().filter(func(k: int) -> bool: return k != -_target)
		for t: Variant in targets:
			var other: Variant = _links.get(int(t))
			if other == null or not is_instance_valid(other):
				continue
			bytes_out += buffer.size()
			if bool(net.call("should_drop", _mode)):
				continue
			(other as Peer).deliver(uid, buffer, _mode, _channel, int(net.call("delay_for", _mode)))
		return OK

	## Range un paquet venu de `from`, livré dans `delay` polls.
	func deliver(from: int, data: PackedByteArray, mode: int, channel: int, delay: int) -> void:
		bytes_in += data.size()
		_inbox.append({"from": from, "data": data, "mode": mode, "channel": channel, "due": _clock + delay + 1})

	func _get_packet_channel() -> int:
		return int((_ready[0] as Dictionary)["channel"]) if not _ready.is_empty() else 0

	func _get_packet_mode() -> MultiplayerPeer.TransferMode:
		return (_ready[0] as Dictionary)["mode"] if not _ready.is_empty() else MultiplayerPeer.TRANSFER_MODE_RELIABLE

	func _set_transfer_channel(channel: int) -> void:
		_channel = channel

	func _get_transfer_channel() -> int:
		return _channel

	func _set_transfer_mode(mode: MultiplayerPeer.TransferMode) -> void:
		_mode = mode

	func _get_transfer_mode() -> MultiplayerPeer.TransferMode:
		return _mode

	func _set_target_peer(peer: int) -> void:
		_target = peer

	func _get_packet_peer() -> int:
		return int((_ready[0] as Dictionary)["from"]) if not _ready.is_empty() else 0

	func _is_server() -> bool:
		return server

	func _poll() -> void:
		_clock += 1
		if not server and status == MultiplayerPeer.CONNECTION_CONNECTING:
			_try_connect()
		var keep: Array = []
		for p: Dictionary in _inbox:
			if int(p["due"]) <= _clock:
				_ready.append(p)
			else:
				keep.append(p)
		_inbox = keep
		var connects := _connect_events.duplicate()
		_connect_events.clear()
		for id in connects:
			peer_connected.emit(id)
		var gone := _disconnect_events.duplicate()
		_disconnect_events.clear()
		for id in gone:
			if not server and id == 1:
				status = MultiplayerPeer.CONNECTION_DISCONNECTED
			peer_disconnected.emit(id)

	func _try_connect() -> void:
		var srv := net.call("server_on", port) as Peer
		if srv == null or srv.status != MultiplayerPeer.CONNECTION_CONNECTED or srv._refuse \
				or srv._links.size() >= srv.max_clients:
			status = MultiplayerPeer.CONNECTION_DISCONNECTED   # connexion refusée (SceneMultiplayer : connection_failed)
			return
		srv._links[uid] = self
		_links[1] = srv
		status = MultiplayerPeer.CONNECTION_CONNECTED
		srv._connect_events.append(uid)
		peer_connected.emit(1)

	## Le pair distant `id` a coupé : signalé au prochain poll.
	func remote_gone(id: int) -> void:
		if _links.has(id):
			_links.erase(id)
			_disconnect_events.append(id)

	func _close() -> void:
		for id: int in _links.keys():
			var other: Variant = _links[id]
			if is_instance_valid(other):
				(other as Peer).remote_gone(uid)
		_links.clear()
		_inbox.clear()
		_ready.clear()
		status = MultiplayerPeer.CONNECTION_DISCONNECTED

	func _disconnect_peer(peer: int, force: bool) -> void:
		var other: Variant = _links.get(peer)
		if other == null:
			return
		_links.erase(peer)
		if is_instance_valid(other):
			(other as Peer).remote_gone(uid)
		if not force:
			_disconnect_events.append(peer)

	func _get_unique_id() -> int:
		return uid

	func _set_refuse_new_connections(enable: bool) -> void:
		_refuse = enable

	func _is_refusing_new_connections() -> bool:
		return _refuse

	func _is_server_relay_supported() -> bool:
		return false

	func _get_connection_status() -> MultiplayerPeer.ConnectionStatus:
		return status
