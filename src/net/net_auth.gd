extends RefCounted
## Poignée de main et connexions de la session réseau (technique.md §3.2 bis ; plan multijoueur E09b, E10a) :
## « bonjour » versionné (`handshake.gd`), acceptation ou refus par l'hôte, réponse côté invité, arrivée et départ
## des pairs, échec de connexion et perte de l'hôte.
## Sorti de `net_session.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24) : l'état (`state`,
## `registry`, `_refused_peers`, `_auth_counts`…) reste sur la session, lu et écrit ici par `_s` ; la session garde
## des relais d'une ligne (signaux de `SceneMultiplayer`, tests).
##
## Exemple (fait par la session) :
##   var auth := NetAuth.new(session)
##   auth._on_auth(peer_id, data)   # rappel `auth_callback` de SceneMultiplayer

const Handshake := preload("res://src/net/handshake.gd")
const RejoinTicket := preload("res://src/net/rejoin_ticket.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")

## La session (`net_session.gd`, nœud `/root/NetSession`) : son état est lu et écrit ici.
var _s: Node


func _init(session: Node = null) -> void:
	_s = session


## Le transport a relié le pair `id` ; SceneMultiplayer attend son authentification. L'invité se présente.
func _on_peer_authenticating(id: int) -> void:
	_s.transport.call("configure_connection", _s._peer, id, _s.config)
	if _s.role == "guest" and id == 1:
		(_s.multiplayer as SceneMultiplayer).send_auth(1, Handshake.encode_hello(_hello_info()))


func _hello_info() -> Dictionary:
	var info := Handshake.local_info(_s._settings_hero(), str(_s.transport.call("transport_name")))
	if _s._reconnecting or _s._cold_rejoin:
		info["rejoin_slot"] = _s.my_slot   # reconnexion (E26) : même emplacement, prouvé par le secret reçu à l'entrée
		info["rejoin_secret"] = _s.my_secret
		info["rejoin_cold"] = _s._cold_rejoin   # jeu relancé : l'arène est à recharger avant de reprendre la place
	info.merge(_s.hello_override, true)   # tests : un bonjour forgé l'emporte
	return info


## Versions de référence de l'hôte (figées à `host()` : aucun fichier relu à chaque bonjour).
func _host_info() -> Dictionary:
	return _s._host_info_cache


## Message d'authentification reçu du pair `id` (le bonjour chez l'hôte, la réponse chez l'invité).
func _on_auth(id: int, data: PackedByteArray) -> void:
	if _s.role == "host":
		_host_auth(id, data)
	elif _s.role == "guest" and id == 1:
		_guest_auth(data)


func _host_auth(id: int, data: PackedByteArray) -> void:
	# Un pair non authentifié n'a droit qu'à quelques messages : au-delà, il est coupé tout de suite (relecture SEC-003)
	_s._auth_counts[id] = int(_s._auth_counts.get(id, 0)) + 1
	if int(_s._auth_counts[id]) > int(_s.config.get("auth_messages_max", 4)):
		_s.counters["refused"] = int(_s.counters["refused"]) + 1
		_s._peer.disconnect_peer(id)
		return
	if int(_s.registry.call("slot_of_peer", id)) > 0 or _s._refused_peers.has(id):
		return   # déjà accepté, ou refusé et sur le point d'être coupé : un nouveau bonjour est ignoré
	var hello := Handshake.decode_hello(data)
	var verdict := Handshake.check(hello, _host_info())
	if bool(verdict["ok"]) and _s.state == _s.State.RUNNING and hello.has("rejoin_slot"):
		# Reconnexion (E26) : l'emplacement attend son joueur, délai de grâce non dépassé, bon secret
		var rslot: Variant = hello.get("rejoin_slot")
		var secret: Variant = hello.get("rejoin_secret")
		var tick := int(_s.match_server.get("tick")) if is_instance_valid(_s.match_server) else 0
		var cold: bool = hello.get("rejoin_cold") is bool and bool(hello["rejoin_cold"])
		if rslot is int and secret is PackedByteArray \
				and bool(_s.registry.call("try_rejoin", id, int(rslot), secret, tick)):
			_s._rejoin_peers[id] = int(rslot)
			if cold:
				_s._cold_peers[id] = true
			var amp := _s.multiplayer as SceneMultiplayer
			amp.send_auth(id, Handshake.encode_accept(int(rslot), secret))
			amp.complete_auth(id)
			return
		# Bon secret mais place encore tenue par une liaison que l'hôte croit vivante (jeu tué puis relancé avant que
		# la coupure soit vue) : jamais d'expulsion sur la foi du secret ; l'invité garde son billet et réessaie.
		var busy := rslot is int and secret is PackedByteArray and not bool(_s.registry.call("is_absent", int(rslot))) \
			and bool(_s.registry.call("holds_secret", int(rslot), secret))
		verdict = Handshake.refusal(Handshake.CODE_REJOIN_BUSY if busy else Handshake.CODE_BAD_REJOIN, "", "")
	elif bool(verdict["ok"]) and _s.state != _s.State.HOSTING:
		verdict = Handshake.refusal(Handshake.CODE_IN_PROGRESS, "", "")
	var slot := -1
	if bool(verdict["ok"]):
		slot = int(_s.registry.call("accept", id))
		if slot < 0:
			verdict = Handshake.refusal(Handshake.CODE_FULL, "", str(_s.config.get("max_players", 4)))
	if not bool(verdict["ok"]):
		_refuse(id, verdict)
		return
	_s._pending_heroes[slot] = Roster.valid_id(str(hello.get("hero_id", "")))
	_s._receivers[slot] = _s._new_receiver()
	var mp := _s.multiplayer as SceneMultiplayer
	mp.send_auth(id, Handshake.encode_accept(slot, _s.registry.call("secret_for", slot)))
	mp.complete_auth(id)


## Refus : le motif part par le canal d'authentification, puis le pair est coupé (`refusal_linger_ms` plus tard).
func _refuse(id: int, verdict: Dictionary) -> void:
	_s._refused_peers[id] = true
	_s.counters["refused"] = int(_s.counters["refused"]) + 1
	_s.peer_refused.emit(id, str(verdict["code"]))
	(_s.multiplayer as SceneMultiplayer).send_auth(id, Handshake.encode_refuse(verdict))
	_s._disconnect_later(_s._peer, id)


func _guest_auth(data: PackedByteArray) -> void:
	var reply := Handshake.decode_reply(data)
	if not bool(reply["ok"]) and _s._reconnecting:
		_s._resume._give_up_reconnect()   # délai de grâce dépassé chez l'hôte, ou emplacement repris : la partie est finie ici
		return
	if not bool(reply["ok"]):
		if _s._cold_rejoin and str(reply["code"]) != Handshake.CODE_REJOIN_BUSY:
			# Place plus gardée (délai de grâce dépassé, partie finie) : billet et partie d'avant soldés. « Place encore
			# tenue » garde le billet : `leave` ne l'efface pas tant que le retour est en cours (état JOINING).
			_s._cold_rejoin = false
			RejoinTicket.clear(_s.rejoin_ticket_path)
			_s._resume._settle_leftover()
		_s.refused.emit(str(reply["code"]), str(reply["guest"]), str(reply["host"]))
		_s._drop_to_menu("refused", [str(reply["code"]), str(reply["guest"]), str(reply["host"])])
		return
	if _s._reconnecting and (int(reply["slot"]) != _s.my_slot or Array(reply["secret"]) != Array(_s.my_secret)):
		# Coupé juste avant la fin de la partie : l'hôte, revenu au salon (« Rejouer ensemble »), l'accueille comme un
		# nouveau venu (nouveau secret). Ce poste rejoint donc le salon ; la partie manquée compte comme une défaite
		# avec les gains de la dernière vague notée (comme un hôte parti, E27).
		_s._reconnecting = false
		_s._awaiting_resume = false
		_s.reconnect_changed.emit(false)
		_s._resume._record_guest("lost", {})
		_s._lobby_after_cut = true
	if _s._cold_rejoin and (int(reply["slot"]) != _s.my_slot or Array(reply["secret"]) != Array(_s.my_secret)):
		_s._cold_rejoin = false   # l'hôte est au salon d'une nouvelle partie : billet périmé, entrée normale
		RejoinTicket.clear(_s.rejoin_ticket_path)
		_s._resume._settle_leftover()
	_s.my_slot = int(reply["slot"])
	_s.my_secret = reply["secret"]
	(_s.multiplayer as SceneMultiplayer).complete_auth(1)


## Poignée de main inachevée (délai `auth_timeout_s`, coupure pendant l'échange, pair qui n'appelle jamais
## `complete_auth`). Godot 4.7.2 n'émet alors QUE ce signal (jamais `peer_disconnected`, vérifié) : l'hôte libère ici la
## place donnée à un pair accepté qui n'est jamais entré au salon (relecture sécurité SEC-001).
func _on_peer_authentication_failed(id: int) -> void:
	if _s.role == "host" and _s.registry != null:
		_s._refused_peers.erase(id)
		_s._auth_counts.erase(id)
		if _s._rejoin_peers.has(id):   # revenu avec son secret mais poignée de main inachevée : il peut réessayer
			_s._rejoin_peers.erase(id)
			_s._cold_peers.erase(id)
			_s.registry.call("peer_lost", id, int(_s.match_server.get("tick")) if is_instance_valid(_s.match_server) else 0)
			return
		var slot := int(_s.registry.call("slot_of_peer", id))
		if slot > 0 and not _s.lobby.has(slot):
			_s._resume._forget_slot(slot)
			_s.peer_left.emit(slot, "auth_failed")
			_s._lobbying._check_all_ready()
		return
	if _s.role == "guest" and id == 1 and _s.state == _s.State.JOINING:
		_s.failed.emit("auth_failed")
		_s._drop_to_menu("auth_failed")


## Authentification terminée des deux côtés : le pair `id` peut échanger des RPC. Chez l'hôte, il entre alors au salon
## (pas avant : un invité accepté mais pas encore admis par Godot ne peut pas recevoir de RPC).
func _on_peer_connected(id: int) -> void:
	if _s.role == "host":
		var slot := int(_s.registry.call("slot_of_peer", id))
		if slot > 0 and _s.state == _s.State.HOSTING:
			_s.lobby[slot] = {"hero_id": str(_s._pending_heroes.get(slot, "fantassin"))}
			_s._pending_heroes.erase(slot)
			_s.peer_joined.emit(slot)
			_s._lobbying._broadcast_lobby()
		elif slot > 0 and _s.state == _s.State.RUNNING and _s._rejoin_peers.has(id) and _s._cold_peers.has(id):
			_s._resume._begin_cold_resume(id, slot)
		elif slot > 0 and _s.state == _s.State.RUNNING and _s._rejoin_peers.has(id):
			_s._resume._resume_guest(id, slot)
	elif _s.role == "guest" and id == 1 and _s._reconnecting:
		_s._reconnecting = false
		_s._awaiting_resume = true   # l'image complète de l'hôte arrive (_rpc_resume)
	elif _s.role == "guest" and id == 1 and _s._lobby_after_cut:
		_s._back_to_lobby()   # partie finie pendant la coupure : au salon, à l'accueil
		_s._load(_s.MENU)
	elif _s.role == "guest" and id == 1 and _s.state == _s.State.JOINING:
		_s._set_state(_s.State.LOBBY)
		_s.accepted.emit(_s.my_slot)


func _on_peer_disconnected(id: int) -> void:
	if _s.role != "host" or _s.registry == null:
		return
	_s._refused_peers.erase(id)
	_s._auth_counts.erase(id)
	var slot := int(_s.registry.call("slot_of_peer", id))
	if slot < 1:
		return
	if _s.state == _s.State.RUNNING:
		var tick := int(_s.match_server.get("tick")) if is_instance_valid(_s.match_server) else 0
		_s.registry.call("peer_lost", id, tick)   # emplacement gardé `reconnect_grace_s` (reconnexion, E26)
		_s._rejoin_peers.erase(id)
		_s._cold_peers.erase(id)
		_s._cold_slots.erase(slot)
		_s._marks_sent.erase(slot)
		_s._resume._set_absent(slot, true)   # ADR-0015 §10 : immobile ET invulnérable pendant le délai de grâce
		if is_instance_valid(_s.match_server) and _s.match_server.has_method("set_forge_open"):
			_s.match_server.call("set_offer_open", slot, false)   # écrans de l'invité coupé : fermés (pause non retenue)
			_s.match_server.call("set_forge_open", slot, false)
		(_s.multiplayer as SceneMultiplayer).refuse_new_connections = false   # seul un retour avec secret sera admis
		_s.peer_left.emit(slot, "disconnected")
		return
	_s._resume._forget_slot(slot)
	_s.peer_left.emit(slot, "disconnected")
	_s._lobbying._check_all_ready()


func _on_connection_failed() -> void:
	if _s.role == "guest" and _s._reconnecting:
		return   # essai suivant dans `reconnect_retry_s` (_process)
	if _s.role == "guest":
		# Retour après un redémarrage : l'hôte refuse les connexions tant qu'il n'a pas vu la coupure (15 s au plus)
		var code := "rejoin_wait" if _s._cold_rejoin else "connect_failed"
		_s.failed.emit(code)
		_s._drop_to_menu(code)


func _on_server_disconnected() -> void:
	if _s.role != "guest":
		return
	if _s.state == _s.State.RUNNING and _s.my_secret.size() > 0 and _s._join_text != "" and not _s._reconnecting:
		_s._resume._begin_reconnect()   # coupure : on revient dans le délai de grâce (E26) ; l'hôte parti exprès a dit « host_left »
		return
	if not _s._reconnecting:
		_s._resume._host_left()
