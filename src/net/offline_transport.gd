extends "res://src/net/net_transport.gd"
## Transport du SOLO (ADR-0016 « Rollback plan » ; plan multijoueur E09b) : un `OfflineMultiplayerPeer` de Godot, qui
## est son propre serveur (`multiplayer.is_server()` vrai, donc `Rng.is_authority()` vrai) et n'ouvre AUCUNE socket.
## Le solo démarre par lui (`NetSession.use_offline`), exactement comme le pair hors ligne par défaut de Godot.


func transport_name() -> String:
	return "offline"


## Pair hors ligne (toujours disponible).
func make_server_peer(_config: Dictionary) -> MultiplayerPeer:
	last_error = ""
	return OfflineMultiplayerPeer.new()


## Pas de client hors ligne.
func make_client_peer(_target: Dictionary) -> MultiplayerPeer:
	last_error = "offline"
	return null
