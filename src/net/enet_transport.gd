extends "res://src/net/net_transport.gd"
## Transport ENet (UDP, intégré à Godot ; ADR-0016 point 7, plan multijoueur E10a). SEUL fichier du jeu qui touche à
## `ENetMultiplayerPeer` (règle « must never » d'ADR-0016). Vérifié en Godot 4.7.2 (prototype `reseau-2-instances`,
## introspection du 2026-11-22) : `create_server(port, max_clients, …)`, `create_client(address, port, …)`,
## `ENetPacketPeer.set_timeout(timeout, timeout_min, timeout_max)`, `get_statistic(PEER_ROUND_TRIP_TIME | PEER_PACKET_LOSS)`.
## Canaux (ADR-0015 point 2) : 0 fiable ordonné (événements), 1 non fiable (instantanés), 2 non fiable (entrées).

## Nombre de canaux ENet ouverts.
const CHANNELS := 3

## Connexions ENet au plus du dernier serveur créé : max_players − 1 invités + `spare_connections` (net.json) places de
## réserve, pour que des pairs muets en cours d'authentification ne bloquent pas le salon pendant auth_timeout_s. Le
## nombre de JOUEURS reste borné par SlotRegistry (max_players). Lecture pour les tests.
var max_clients := 0


func transport_name() -> String:
	return "enet"


## Serveur ENet sur `config.port` pour `config.max_players − 1` invités (3 en coop à 4, ADR-0016 point 3), plus les
## places de réserve des connexions en cours d'authentification.
func make_server_peer(config: Dictionary) -> MultiplayerPeer:
	var peer := ENetMultiplayerPeer.new()
	max_clients = maxi(int(config.get("max_players", 4)) - 1, 1) + maxi(int(config.get("spare_connections", 0)), 0)
	var err := peer.create_server(int(config.get("port", 0)), max_clients, CHANNELS)
	if err != OK:
		last_error = "bind_failed"
		return null
	last_error = ""
	return peer


## Client ENet vers `target.address`:`target.port` (adresse IP ou nom, ex. réseau privé Tailscale).
func make_client_peer(target: Dictionary) -> MultiplayerPeer:
	var peer := ENetMultiplayerPeer.new()
	var err := peer.create_client(str(target.get("address", "")), int(target.get("port", 0)), CHANNELS)
	if err != OK:
		last_error = "connect_failed"
		return null
	last_error = ""
	return peer


## Délais de coupure d'ENet (ADR-0016 point 6 : 3 à 8 s au lieu de 5 à 30 s), appliqués des deux côtés ; pendant le
## démarrage synchronisé (`loading`), `loading_timeout_ms` (minimum et maximum) : un PC qui charge l'arène ou compile ses
## shaders ne répond plus aux accusés de réception pendant plusieurs secondes (vu : 10 s en rendu logiciel).
func configure_connection(peer: MultiplayerPeer, peer_id: int, config: Dictionary, loading := false) -> void:
	var enet := peer as ENetMultiplayerPeer
	if enet == null or enet.get_connection_status() != MultiplayerPeer.CONNECTION_CONNECTED:
		return
	var remote := enet.get_peer(peer_id)
	if remote == null:
		return
	if loading:
		var wait := int(config.get("loading_timeout_ms", 60000))
		remote.set_timeout(int(config.get("timeout_limit", 32)), wait, wait)
	else:
		remote.set_timeout(int(config.get("timeout_limit", 32)), int(config.get("timeout_min_ms", 3000)),
			int(config.get("timeout_max_ms", 8000)))
	# Étranglement des paquets non fiables d'ENet (E19) : après un pic de ping (chargement, image longue), ENet jetait
	# jusqu'aux trois quarts des entrées de l'invité pendant plusieurs secondes (mesuré au harnais le 2026-11-22). Notre
	# flux est petit (≈ 5 ko/s) et déjà redondant : net.json > enet_throttle_deceleration (0 : jamais étranglé).
	remote.throttle_configure(int(config.get("enet_throttle_interval_ms", 5000)),
		int(config.get("enet_throttle_acceleration", 2)), int(config.get("enet_throttle_deceleration", 0)))


## Octets reçus et envoyés depuis le dernier appel, comptés par ENet (en-têtes RPC et ENet compris, sans UDP/IP).
func traffic(peer: MultiplayerPeer) -> Dictionary:
	var enet := peer as ENetMultiplayerPeer
	if enet == null or enet.host == null:
		return {}
	return {"in": enet.host.pop_statistic(ENetConnection.HOST_TOTAL_RECEIVED_DATA),
		"out": enet.host.pop_statistic(ENetConnection.HOST_TOTAL_SENT_DATA)}


## Ping et perte des pairs `peer_ids` (multiplayer.get_peers()) : {peer_id: {"rtt_ms": int, "packet_loss": float 0 à 1}}.
func stats(peer: MultiplayerPeer, peer_ids: Array = []) -> Dictionary:
	var enet := peer as ENetMultiplayerPeer
	var out := {}
	if enet == null or enet.get_connection_status() != MultiplayerPeer.CONNECTION_CONNECTED:
		return out
	for id: Variant in peer_ids:
		var remote := enet.get_peer(int(id))
		if remote != null:
			out[int(id)] = {"rtt_ms": int(remote.get_statistic(ENetPacketPeer.PEER_ROUND_TRIP_TIME)),
				"packet_loss": float(remote.get_statistic(ENetPacketPeer.PEER_PACKET_LOSS)) / float(ENetPacketPeer.PACKET_LOSS_SCALE)}
	return out
