extends RefCounted
## Reconnexion et reprise d'un invité (plan multijoueur E26) et gains de méta en réseau (E27) : essais de
## reconnexion, reprise à chaud ou à froid (ticket de reprise `rejoin_ticket.gd`), marques renvoyées à l'invité,
## emplacements absents ou oubliés, profil de la partie à plusieurs.
## Sorti de `net_session.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24) : l'état
## (`_reconnecting`, `_cold_slots`, `_rejoin_peers`…) reste sur la session, lu et écrit ici par `_s`.
##
## Exemple (fait par la session à chaque image) :
##   var resume := NetResume.new(session)
##   resume._poll_reconnect(Time.get_ticks_msec())

const DirectLobby := preload("res://src/net/direct_lobby.gd")
const GameData := preload("res://src/core/game_data.gd")
const MarkMirror := preload("res://src/net/mark_mirror.gd")
const ReconnectOverlay := preload("res://src/ui/reconnect_overlay.gd")
const RejoinTicket := preload("res://src/net/rejoin_ticket.gd")

## La session (`net_session.gd`, nœud `/root/NetSession`) : son état est lu et écrit ici.
var _s: Node


func _init(session: Node = null) -> void:
	_s = session


## Invité : liaison perdue en partie. L'arène reste ; un essai toutes les `reconnect_retry_s` jusqu'à la fin du délai de
## grâce (`reconnect_grace_s`), puis fin comme si l'hôte était parti (gains de la dernière vague gardés).
func _begin_reconnect(first_try_ms := -1) -> void:
	var now := Time.get_ticks_msec()
	_s._reconnecting = true
	_s._awaiting_resume = false
	_s._reconnect_deadline_ms = now + int(float(_s.config.get("reconnect_grace_s", 60.0)) * 1000.0)
	_s._reconnect_next_ms = now + (first_try_ms if first_try_ms >= 0 else _retry_ms())
	_s.reconnect_changed.emit(true)
	if _s.is_inside_tree() and _s.get_tree().root.get_node_or_null(^"ReconnectOverlay") == null:
		var overlay: Node = ReconnectOverlay.new()
		overlay.set("session", _s)
		_s.get_tree().root.add_child.call_deferred(overlay)


func _retry_ms() -> int:
	return int(float(_s.config.get("reconnect_retry_s", 2.0)) * 1000.0)


## Secondes restantes avant d'abandonner la reconnexion (0 hors reconnexion) : pour l'écran « Connexion perdue ».
func reconnect_seconds_left() -> float:
	if not (_s._reconnecting or _s._awaiting_resume):
		return 0.0
	return maxf(float(_s._reconnect_deadline_ms - Time.get_ticks_msec()) / 1000.0, 0.0)


## Vrai pendant une reconnexion (liaison perdue, ou retrouvée sans l'image de l'hôte).
func is_reconnecting() -> bool:
	return _s._reconnecting or _s._awaiting_resume


## Debug et harnais (`--net-cut=T:D`, `run_two.sh reconnect`) : l'invité coupe sa liaison pendant `seconds` s, puis
## revient avec son secret.
func simulate_cut(seconds: float) -> void:
	if _s.role != "guest" or _s.state != _s.State.RUNNING or _s._reconnecting:
		return
	_begin_reconnect(int(seconds * 1000.0))
	if _s._peer != null:
		_s._peer.close()


func _poll_reconnect(now: int) -> void:
	if not _s._reconnecting and not _s._awaiting_resume:
		return
	if now >= _s._reconnect_deadline_ms:
		_give_up_reconnect()
		return
	if not _s._reconnecting or now < _s._reconnect_next_ms:
		return
	_s._reconnect_next_ms = now + _retry_ms()
	if _s._peer != null and _s._peer.get_connection_status() == MultiplayerPeer.CONNECTION_CONNECTING:
		return   # essai en cours
	var target := DirectLobby.parse_target(_s._join_text, int(_s.config.get("port", 24680)))
	var peer: MultiplayerPeer = _s.transport.call("make_client_peer", target) if bool(target["ok"]) else null
	if peer == null:
		return
	if _s._peer != null:
		_s._peer.close()
	_s._peer = peer
	(_s.multiplayer as SceneMultiplayer).multiplayer_peer = peer   # mêmes signaux, même rappel d'authentification


## Invité : abandonne la reconnexion (« Quitter » de l'écran « Connexion perdue ») : gains gardés, retour au menu.
func give_up_reconnect() -> void:
	if is_reconnecting():
		_give_up_reconnect()


func _give_up_reconnect() -> void:
	_s._reconnecting = false
	_s._awaiting_resume = false
	_s.reconnect_changed.emit(false)
	_host_left()


## Hôte : le joueur de `slot` revient (pair `pid`) : héros rendu, tampon d'entrées neuf, image complète des entités,
## son état (portefeuille, relances, forge, niveau) et ses offres en attente renvoyés.
func _resume_guest(pid: int, slot: int) -> void:
	_s._rejoin_peers.erase(pid)
	_s._receivers[slot] = _s._new_receiver()
	_s._holds.erase(slot)
	_s._depth.erase(slot)
	_set_absent(slot, false)
	_s.transport.call("configure_connection", _s._peer, pid, _s.config, false)
	var tick := int(_s.match_server.get("tick")) if is_instance_valid(_s.match_server) else 0
	var image: Array = _s._replicator.call("full_image", tick) if _s._replicator != null else []
	_s._rpc_resume.rpc_id(pid, {"tick": tick, "image": image})
	_s._slot_states.erase(slot)   # renvoyé au prochain envoi d'état
	_s._marks_sent.erase(slot)   # ses répliques sont neuves : toutes ses marques repartent
	if is_instance_valid(_s.match_server) and _s.match_server.has_method("offer_queue"):
		for offer_id: int in _s.match_server.call("offer_queue", slot):
			_s._requests._on_offer_reserved(slot, offer_id)
	(_s.multiplayer as SceneMultiplayer).refuse_new_connections = not bool(_s.registry.call("awaiting_rejoin"))
	_s.peer_joined.emit(slot)


## Hôte : le joueur de `slot` revient après un redémarrage de son jeu (pair `pid`) : il reçoit les réglages de la
## partie et recharge l'arène ; son héros reste immobile et invulnérable jusqu'à son « prêt »
## (`_finish_cold_resume`), au plus 2 × `ready_timeout_s`.
func _begin_cold_resume(pid: int, slot: int) -> void:
	_s._rejoin_peers.erase(pid)
	_s._cold_peers.erase(pid)
	_s._cold_slots[slot] = {"pid": pid, "deadline": Time.get_ticks_msec() + 2 * _s._lobbying._ready_timeout_ms()}
	_s.transport.call("configure_connection", _s._peer, pid, _s.config, true)   # il va se figer en chargeant
	var data: Dictionary = _s.setup_for(_s.setup, slot)
	data["rejoin"] = true
	_s._rpc_setup.rpc_id(pid, data)
	(_s.multiplayer as SceneMultiplayer).refuse_new_connections = not bool(_s.registry.call("awaiting_rejoin"))


## Hôte : le joueur revenu après un redémarrage a rechargé l'arène : « go » avec l'état de son héros (objets, niveau,
## PV, jauge), puis la reprise habituelle (image complète, offres, héros rendu).
func _finish_cold_resume(slot: int) -> void:
	var pid := int((_s._cold_slots[slot] as Dictionary)["pid"])
	_s._cold_slots.erase(slot)
	var hero: Node = _s.match_server.call("hero_in_slot", slot)
	var info := _go_info()
	info["resume"] = true
	info["hero"] = hero.call("save_state") if hero != null and hero.has_method("save_state") else {}
	_s._rpc_go.rpc_id(pid, info)
	_resume_guest(pid, slot)


## Hôte : le joueur revenu après un redémarrage n'a pas fini de charger à temps : il quitte la partie (comme après le
## délai de grâce) et sa liaison est coupée.
func _drop_cold(slot: int) -> void:
	var pid := int((_s._cold_slots[slot] as Dictionary)["pid"])
	_s._cold_slots.erase(slot)
	_s._marks_sent.erase(slot)
	if _s.multiplayer.get_peers().has(pid):
		_s._rpc_closed.rpc_id(pid, "start_timeout")
	_s.registry.call("release", slot)
	_s._receivers.erase(slot)
	_s.match_server.call("leave", slot)
	_s.peer_left.emit(slot, "timeout")
	_s._disconnect_later(_s._peer, pid)


## Hôte : contenu de « go » : emplacements de la partie, tick, et mutateurs tirés (l'invité n'en tire jamais : bandeau,
## ambiance et fiche du héros).
func _go_info() -> Dictionary:
	var slots: Array = []
	for h: Node in _s.match_server.call("heroes"):
		if is_instance_valid(h):
			slots.append(int(h.get("slot")))
	slots.sort()
	var muts: Variant = _s.match_server.get("mutators")
	var ids: Array = Array((muts as RefCounted).get("ids")) if muts is RefCounted else []
	return {"slots": slots, "tick": int(_s.match_server.get("tick")), "mutators": ids}


## Hôte, au rythme des instantanés : à chaque invité Fantassin, les changements de SES marques de Rouille.
func _send_marks() -> void:
	var enemies: Array = []
	for slot: int in _s.registry.call("guest_slots"):
		var hero: Node = _s.match_server.call("hero_in_slot", slot)
		var pid := int(_s.registry.call("peer_of", slot))
		if hero == null or str(hero.get("hero_id")) != "fantassin" or _s._cold_slots.has(slot) or pid <= 0 \
				or not _s.multiplayer.get_peers().has(pid):
			continue
		if enemies.is_empty():
			enemies = _s.get_tree().get_nodes_in_group(&"enemy")   # une fois par envoi, partagée entre les invités
		if not _s._mark_paths.has(slot):
			_s._mark_paths[slot] = MarkMirror.path_for(slot)
		var now := MarkMirror.collect(enemies, _s._mark_paths[slot], Callable(_s._replicator, "ref_of"))
		var packet := MarkMirror.diff(_s._marks_sent.get(slot, {}), now)
		_s._marks_sent[slot] = now
		if not packet.is_empty():
			_s._rpc_marks.rpc_id(pid, packet)


## Invité : le retour après un redémarrage a abouti (ou la partie s'est finie pendant le rechargement) : la partie
## notée avant l'arrêt reprend dans le profil, pour être comptée une seule fois.
func _resume_profile() -> void:
	_s._cold_rejoin = false
	var prof := _profile()
	if prof != null and prof.has_method("resume_multi"):
		prof.call("resume_multi", _s._ticket_match)


## Vrai si ce poste peut lire et écrire le billet de retour : pas une seconde instance du jeu sur le même profil
## (`ProfileService.read_only`), qui lirait ou écraserait le billet de l'autre.
func _ticket_allowed() -> bool:
	var prof := _profile() if _s.is_inside_tree() or _s.profile_sink != null else null
	return prof == null or prof.get("read_only") != true


## Invité : retour refusé ou impossible : la progression notée avant le redémarrage est comptée perdue maintenant.
func _settle_leftover() -> void:
	var prof := _profile()
	if prof != null and prof.has_method("settle_multi_leftover"):
		prof.call("settle_multi_leftover")


## Invité : billet de retour écrit (dernier signe de vie maintenant), toutes les `rejoin_ticket_period_s` en partie.
func _save_ticket(now_ms: int) -> void:
	if now_ms < _s._ticket_next_ms or _s.my_secret.size() != RejoinTicket.SECRET_BYTES or _s._join_text == "" \
			or not _ticket_allowed():
		return
	_s._ticket_next_ms = now_ms + int(float(_s.config.get("rejoin_ticket_period_s", 5.0)) * 1000.0)
	var target := DirectLobby.parse_target(_s._join_text, int(_s.config.get("port", 24680)))
	if bool(target["ok"]):
		var ticket := RejoinTicket.make(RejoinTicket.key(target), _s.my_slot, _s.my_secret,
			int(Time.get_unix_time_from_system()), GameData.data_version)
		var prof := _profile()
		ticket["match"] = str(prof.call("multi_id")) if prof != null and prof.has_method("multi_id") else ""
		RejoinTicket.save(ticket, _s.rejoin_ticket_path)


## Hôte → invité revenu (E26) : image complète des entités ; ses répliques sont reconstruites et son héros prédit se
## recale sur le prochain accusé.
func _rpc_resume(info: Dictionary) -> void:
	if _s.role != "guest" or _s.state != _s.State.RUNNING or not _s._awaiting_resume or _s._world == null \
			or not (info.get("tick") is int and info.get("image") is Array):
		return
	_s._awaiting_resume = false
	_s._awaiting_image = false
	_s._world.call("apply_image", int(info["tick"]), info["image"])
	_s.transport.call("configure_connection", _s._peer, 1, _s.config, false)
	if is_instance_valid(_s._local_hero):
		var pred: Variant = _s._local_hero.get("prediction")
		if pred is RefCounted:
			(pred as RefCounted).set("_aligned", false)   # premier accusé : recalage voulu (comme au départ)
	_s.reconnect_changed.emit(false)


## Invité : l'hôte est parti (départ, plantage, coupure). En partie, ses gains de méta jusqu'à la dernière vague sont
## gardés (défaite, E27, Q7 A) ; retour au menu avec le bilan (vague, éliminations, PM gagnés).
func _host_left() -> void:
	if _s.state != _s.State.RUNNING:
		_s._drop_to_menu("host_left")
		return
	var run: Dictionary = _s._guest_server.call("meta_run", _s.my_slot) if is_instance_valid(_s._guest_server) \
		and _s._guest_server.has_method("meta_run") else {}
	var report := _record_guest("lost", run)
	_s._drop_to_menu("host_left", [int(run.get("wave", 0)), int(run.get("kills", 0)), int(report.get("pm_gained", 0))])


## Héros de l'emplacement `slot` (chez l'hôte) marqué coupé ou non : invulnérable pendant le délai de grâce (coop).
func _set_absent(slot: int, absent: bool) -> void:
	if not is_instance_valid(_s.match_server):
		return
	var hero: Node = _s.match_server.call("hero_in_slot", slot)
	if _s.pvp_rewind != null:
		# Débordement (lot 10, juge P1-5) : pas de corps immobile et invulnérable pendant 60 s, qui laisserait l'équipe
		# à 1 contre 2 et ferait un mur dans une Brèche. Un bot de l'hôte reprend le héros (`NetTick._relief_frame`)
		# jusqu'au retour du joueur ; ses coups sont jugés au présent (plus d'aller-retour).
		(_s.pvp_rewind.get("rewind_ticks") as Dictionary).erase(slot)
		_s._ticking._relief.erase(slot)
		absent = false
	if hero != null and "net_absent" in hero:
		hero.set("net_absent", absent)


## Libère l'emplacement `slot` avant le départ de la partie (salon, chargement).
func _forget_slot(slot: int) -> void:
	_s.registry.call("release", slot)
	_s.lobby.erase(slot)
	_s.lobby_ready.erase(slot)
	_s._pending_heroes.erase(slot)
	_s._receivers.erase(slot)
	_s._ready_slots.erase(slot)
	_s._lobbying._broadcast_lobby()


func _profile() -> Object:
	if _s.profile_sink != null:
		return _s.profile_sink
	return _s.get_tree().root.get_node_or_null("ProfileService") if _s.is_inside_tree() else null


func _begin_multi() -> void:
	_s._noted_run = {}
	if _s._cold_rejoin:
		return   # retour après un redémarrage : la partie notée avant l'arrêt reprend à « go » (`_rpc_go`)
	var prof := _profile()
	if prof != null:
		prof.call("begin_multi", "%d@%s" % [int(_s.setup.get("seed", 0)), Time.get_datetime_string_from_system(true)])


func _note_progress(run: Dictionary) -> void:
	var prof := _profile()
	if prof == null or run.is_empty() or run == _s._noted_run:
		return
	_s._noted_run = run.duplicate()
	prof.call("note_multi_progress", run)


## Invité : fin de partie pour CE joueur ; mesures de l'hôte (`run`) complétées par celles du serveur local.
func _record_guest(result: String, run: Dictionary) -> Dictionary:
	var prof := _profile()
	if prof == null:
		return {}
	var full: Dictionary = _s._guest_server.call("meta_run", _s.my_slot) if is_instance_valid(_s._guest_server) \
		and _s._guest_server.has_method("meta_run") else {}
	full.merge(run, true)
	return prof.call("record_multi", result, full)
