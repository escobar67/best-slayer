extends RefCounted
## Interface d'un transport réseau (ADR-0016 point 1, `NetTransport`) : il FABRIQUE le pair Godot (`MultiplayerPeer`)
## et publie des mesures ; il ne le pose jamais lui-même : seul `NetSession` remplace `multiplayer.multiplayer_peer`.
## Implémentations : `offline_transport.gd` (solo, aucune socket), `enet_transport.gd` (ENet, UDP), `fake_transport.gd`
## (en mémoire, tests) ; plus tard `SteamTransport`. Le gameplay ne voit jamais ces classes.
##
## `config` (serveur) : {"port": int, "max_players": int, + réglages de net.json} ;
## `target` (client) : {"address": String, "port": int} (voir `direct_lobby.gd`).

## Dernier motif d'échec de `make_server_peer` / `make_client_peer` ("" si aucun) : "bind_failed", "connect_failed"…
var last_error := ""


## Nom court du transport (journal, bonjour : champ `transport`).
func transport_name() -> String:
	return "none"


## Pair serveur prêt à être posé par NetSession, ou null (motif dans `last_error`).
func make_server_peer(_config: Dictionary) -> MultiplayerPeer:
	last_error = "unsupported"
	return null


## Pair client qui se connecte à `target`, ou null (motif dans `last_error`).
func make_client_peer(_target: Dictionary) -> MultiplayerPeer:
	last_error = "unsupported"
	return null


## Réglages par connexion (délais de coupure d'ENet…), appelé par NetSession quand le pair `peer_id` se connecte, puis
## au début (`loading` vrai : délai élargi, un PC peut se figer en chargeant) et à la fin du démarrage synchronisé.
func configure_connection(_peer: MultiplayerPeer, _peer_id: int, _config: Dictionary, _loading := false) -> void:
	pass


## Octets reçus et envoyés par ce poste depuis le dernier appel (en-têtes du transport compris) : {"in", "out"}.
func traffic(_peer: MultiplayerPeer) -> Dictionary:
	return {}


## Mesures du transport pour les pairs `peer_ids` (journal réseau, F3) : {peer_id: {"rtt_ms", "packet_loss"}} ; {} si le
## transport n'en publie pas.
func stats(_peer: MultiplayerPeer, _peer_ids: Array = []) -> Dictionary:
	return {}
