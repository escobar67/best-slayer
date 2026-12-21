extends RefCounted
## Demandes des invités et signaux d'équipe (plan multijoueur E16, E27) : offres et choix, Marchand (achats
## validés par l'hôte), marques, états d'emplacement reçus, signaux d'équipe et références de nœuds.
## Sorti de `net_session.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24) : les fonctions
## `@rpc` restent sur la session (chemin `/root/NetSession`, mêmes noms des deux côtés) et relaient ici ; l'hôte
## retrouve toujours l'expéditeur par `_verified_slot`, jamais par un emplacement écrit par le client.
##
## Exemple (fait par la session à la réception d'un RPC) :
##   var requests := NetRequests.new(session)
##   requests._rpc_request("buy", {"index": 0})

const GameData := preload("res://src/core/game_data.gd")
const MarkMirror := preload("res://src/net/mark_mirror.gd")
const SlotRegistry := preload("res://src/net/slot_registry.gd")
const TeamSignalRules := preload("res://src/gameplay/match/team_signal_rules.gd")

## La session (`net_session.gd`, nœud `/root/NetSession`) : son état est lu et écrit ici.
var _s: Node


func _init(session: Node = null) -> void:
	_s = session


## Hôte → invité : une offre tirée pour CET invité (montée de niveau, boss, Faille, Autel) ; elle entre dans sa réserve.
func _rpc_offer(info: Dictionary) -> void:
	if _s.role != "guest" or _s._world == null or not (info.get("id") is int and info.get("items") is Array
			and info.get("boss") is bool and info.get("level") is int):
		return
	for item: Variant in info["items"]:
		if not (item is Dictionary and (item as Dictionary).get("id") is String):
			return
	var server: Node = (_s._world as RefCounted).get("server")
	if not is_instance_valid(server):
		return
	var offers: RefCounted = server.get("offers")
	var known := bool(offers.call("has_offer", int(info["id"])))   # renvoyée après une reconnexion (E26) : déjà en file
	offers.call("adopt", int(info["id"]), _s.my_slot, info["items"], bool(info.get("boss", false)), int(info.get("level", 0)))
	if not known:
		server.emit_signal("offer_reserved", _s.my_slot, int(info["id"]))


## Hôte → invité : niveau et XP de son héros (barre d'XP).
func _rpc_slot(info: Dictionary) -> void:
	if _s.role == "guest" and _s._world != null:
		_s._world.call("apply_slot_state", _s.my_slot, info)
		if info.get("run") is Dictionary:
			_s._resume._note_progress(info["run"])   # gains de méta de ce joueur, notés à chaque fin de vague (E27)
		if info.get("motion") is Dictionary and is_instance_valid(_s._local_hero) and bool(_s._local_hero.get("predicted")):
			_s._local_hero.set("net_motion_stats", _s._motion_from(info["motion"]))
		if info.get("lead") is int:
			_s.pvp_tick_lead = int(info["lead"])   # Débordement : avance de ses ticks sur ceux de l'hôte
		var mirror: Variant = _s._world.get("events_mirror")
		if info.get("pacts") is int and mirror is Node:
			((mirror as Node).get("pacts") as Dictionary)[_s.my_slot] = int(info["pacts"])   # coût du prochain pacte


## Hôte → invité Fantassin : changements de SES marques de Rouille (`MarkMirror`), recopiés sur ses répliques.
func _rpc_marks(packet: PackedInt32Array) -> void:
	if _s.role != "guest" or _s.state != _s.State.RUNNING or _s._world == null:
		return
	var entries := MarkMirror.decode(packet)
	if entries.is_empty():
		_s.counters["bad_state"] = int(_s.counters["bad_state"]) + (0 if packet.is_empty() else 1)
		return
	var duration := 4.0
	var data: Variant = _s._local_hero.get("hero") if is_instance_valid(_s._local_hero) else null
	if data is Dictionary and (data as Dictionary).get("passive") is Dictionary:
		duration = float(((data as Dictionary)["passive"] as Dictionary).get("mark_duration", 4.0))
	_s._world.call("show_marks", entries, _s.my_slot, duration)


## Hôte → invité : SON étal du Marchand (à l'ouverture : `open` vrai ; après un achat : mis à jour).
func _rpc_shop(info: Dictionary) -> void:
	if _s.role != "guest" or _s._world == null or not (info.get("stock") is Array and info.get("open") is bool):
		return
	for entry: Variant in info["stock"]:
		if not (entry is Dictionary and (entry as Dictionary).get("item") is Dictionary and (entry as Dictionary).get("price") is int):
			return
	var mirror: Variant = _s._world.get("events_mirror")
	if mirror is Node:
		(mirror as Node).call("set_stock", info["stock"], bool(info["open"]))


## Hôte → invité : réponse à son achat au Marchand.
func _rpc_shop_answer(info: Dictionary) -> void:
	var mirror: Variant = _s._world.get("events_mirror") if _s.role == "guest" and _s._world != null else null
	if mirror is Node and info.get("ok") is bool and info.get("reason") is String:
		(mirror as Node).call("answer_buy", bool(info["ok"]), str(info["reason"]))


## Invité → hôte : demande d'un joueur (« offer_choice » : {id, index}). L'emplacement vient de l'expéditeur.
func _rpc_request(kind: String, args: Dictionary) -> void:
	var slot: int = _s._verified_slot("reliable")
	if slot < 1 or _s.state != _s.State.RUNNING or not is_instance_valid(_s.match_server):
		return
	if kind == "reroll" and args.get("id") is int:
		var id := int(args["id"])
		var rolled: Dictionary = _s.match_server.call("request_reroll", slot, id)
		if bool(rolled.get("ok", false)):
			_on_offer_reserved(slot, id)   # nouvelles cartes : l'offre repart chez l'invité AVANT la réponse
		_s._slot_states.erase(slot)   # relances restantes renvoyées au prochain envoi
		_answer(slot, id, "reroll", bool(rolled.get("ok", false)), str(rolled.get("reason", "")), -1)
	elif kind == "signal":
		_guest_signal(slot, args)
	elif kind == "pvp_send" and args.get("kind") is String and (args["kind"] as String).length() <= 32:
		# Débordement (lot 10) : envoi demandé par un invité, pour l'équipe de SON héros (jamais une équipe écrite par lui),
		# au nom de SON emplacement (un allié pourra le confirmer, lui non)
		var pvp := _pvp_for(slot)
		if not pvp.is_empty():
			var affix: Variant = args.get("affix", "")
			pvp["director"].call("request_send", pvp["team"], str(args["kind"]),
				str(affix) if affix is String and (affix as String).length() <= 32 else "", slot)
	elif kind == "pvp_confirm":
		# accord d'un invité à l'envoi qu'un allié a demandé (D5, CA-P17) : son équipe, son emplacement
		var pvp := _pvp_for(slot)
		if not pvp.is_empty() and pvp["director"].has_method("confirm_send"):
			pvp["director"].call("confirm_send", pvp["team"], slot)
	elif kind == "pvp_probe" and is_instance_valid(_s.pvp_probe) and args.get("hits") is Array and (args["hits"] as Array).size() <= 64:
		_s.pvp_probe.call("on_guest_report", slot, args)   # outil de mesure seulement (tools/net/mesure_pvp.gd)
	elif kind == "merchant_buy" and args.get("index") is int and args.get("item") is String:
		_guest_buy(slot, int(args["index"]), str(args["item"]))
	elif (kind == "offer_shown" or kind == "forge_shown") and args.get("on") is bool:
		# Offre ou forge ouverte chez l'invité : la pause entre les vagues l'attend (MatchServer.break_busy_slots)
		_s.match_server.call("set_offer_open" if kind == "offer_shown" else "set_forge_open", slot, bool(args["on"]))
	elif kind == "forge_buy" and args.get("action") is String and (args["action"] as String).length() <= 64:
		_s.match_server.call("buy_at_forge", str(args["action"]), slot)   # validé et payé pour CET emplacement
		_s._slot_states.erase(slot)
	elif kind == "offer_choice" and args.get("id") is int and args.get("index") is int and args.get("item") is String:
		var id := int(args["id"])
		var index := int(args["index"])
		var info: Dictionary = _s.match_server.call("offer_info", id)
		var items: Array = info.get("items", [])
		var answer := {"ok": false, "reason": "unknown_offer"}
		# Audit 2026-12-04 point 68 : l'offre doit être celle de CET emplacement, encore ouverte, avant tout « stale »
		# (sinon l'offre d'un autre joueur partirait chez cet invité)
		var ledger: Variant = _s.match_server.get("offers")
		var owner_refusal := str(ledger.call("refusal", slot, id)) if ledger is RefCounted else ""
		if owner_refusal != "":
			answer["reason"] = owner_refusal
		elif not items.is_empty() and (index < 0 or index >= items.size()
				or str((items[index] as Dictionary).get("id", "")) != str(args["item"])):
			answer["reason"] = "stale"   # la carte vue par l'invité n'est plus celle de l'hôte (relance, carte refaite)
		elif not items.is_empty():
			answer = _s.match_server.call("request_offer_choice", slot, id, index)
		var reason := str(answer.get("reason", ""))
		if not bool(answer.get("ok", false)):
			_s.counters["refused_requests"] = int(_s.counters.get("refused_requests", 0)) + 1
			if reason == "maxed":
				_s.match_server.call("refresh_offer", slot, id)
			if reason in ["maxed", "stale"]:
				_on_offer_reserved(slot, id)   # cartes de l'hôte renvoyées avant la réponse
		_answer(slot, id, "choice", bool(answer.get("ok", false)), reason, index)


## Hôte : achat au Marchand demandé par l'invité de `slot` (son héros, son étal, son portefeuille ; carte vérifiée).
func _guest_buy(slot: int, index: int, item_id: String) -> void:
	var director := _events_director()
	var pid := int(_s.registry.call("peer_of", slot))
	if director == null or pid <= 0 or not _s.multiplayer.get_peers().has(pid):
		return
	var stock: Array = director.call("stock_of", slot)
	var answer := {"ok": false, "reason": _s.tr("Objet introuvable")}
	if index >= 0 and index < stock.size() and str(((stock[index] as Dictionary).get("item", {}) as Dictionary).get("id", "")) == item_id:
		answer = director.call("request_buy", _s.match_server.call("hero_in_slot", slot), index)
	_s._rpc_shop_answer.rpc_id(pid, {"ok": bool(answer.get("ok", false)), "reason": str(answer.get("reason", ""))})
	_s._slot_states.erase(slot)   # portefeuille renvoyé au prochain envoi


func _events_director() -> Node:
	var wm: Node = _s.match_server.get_parent().get_node_or_null("WaveManager") if is_instance_valid(_s.match_server) else null
	var d: Variant = wm.get("events") if wm != null else null
	return d as Node if d is Node and (d as Node).has_method("stock_of") else null


## Hôte : l'étal d'un invité s'ouvre (`open`) ou change ; il lui est envoyé.
func _send_shop(slot: int, open: bool) -> void:
	var director := _events_director()
	var pid := int(_s.registry.call("peer_of", slot)) if _s.registry != null else 0
	if director == null or slot == SlotRegistry.HOST_SLOT or pid <= 0 or not _s.multiplayer.get_peers().has(pid):
		return
	_s._rpc_shop.rpc_id(pid, {"stock": director.call("stock_of", slot), "open": open})


## Hôte → invité de `slot` : réponse à sa demande sur l'offre `id` (« choice » ou « reroll »).
func _answer(slot: int, id: int, kind: String, ok: bool, reason: String, index: int) -> void:
	var pid := int(_s.registry.call("peer_of", slot))
	if pid > 0 and _s.multiplayer.get_peers().has(pid):
		_s._rpc_offer_answer.rpc_id(pid, {"id": id, "kind": kind, "ok": ok, "reason": reason, "index": index})


## Hôte → invité : réponse à une demande d'offre de CE joueur (son écran d'offre termine ou rouvre le choix).
func _rpc_offer_answer(info: Dictionary) -> void:
	if _s.role != "guest" or _s._world == null or not (info.get("id") is int and info.get("kind") is String
			and info.get("ok") is bool and info.get("reason") is String and info.get("index") is int):
		return
	var server: Node = (_s._world as RefCounted).get("server")
	if is_instance_valid(server) and server.has_method("apply_remote_answer"):
		server.call("apply_remote_answer", _s.my_slot, int(info["id"]), str(info["kind"]), bool(info["ok"]),
			str(info["reason"]), int(info["index"]))


## Invité : demande d'un joueur de ce poste à l'hôte (MatchServer.remote > send_request).
## Signal de coop (`hud_signals.gd`) posé ici par le joueur de `slot` : un invité le demande à l'hôte, l'hôte le
## renvoie à tous les invités. `ref` : référence réseau de l'ennemi ou de l'objet marqué (`ref_of_node`), 0 sinon.
func send_signal(slot: int, kind: String, pos: Vector3, ref: int) -> void:
	if _s.role == "guest":
		send_request("signal", {"kind": kind, "pos": pos, "ref": ref})
	elif _s.role == "host" and _s.state == _s.State.RUNNING:
		_broadcast_signal(slot, kind, pos, ref)


## Hôte : signal demandé par l'invité de `slot`, filtré (`TeamSignalRules.sanitize`, un toutes les `cooldown_s`),
## montré ici puis renvoyé aux autres invités.
func _guest_signal(slot: int, args: Dictionary) -> void:
	var cfg: Dictionary = GameData.get_domain("hud").get("team_signal", {})
	var sig := TeamSignalRules.sanitize(args, float(cfg.get("bound_m", 300.0)))
	if sig.is_empty() or not TeamSignalRules.allow(_s._signal_ms, slot, Time.get_ticks_msec(), cfg):
		_s.counters["refused_requests"] = int(_s.counters.get("refused_requests", 0)) + 1
		return
	var hud := _signals_hud()
	if hud != null:
		hud.call("receive", slot, str(sig["kind"]), sig["pos"], int(sig["ref"]))
	_broadcast_signal(slot, str(sig["kind"]), sig["pos"], int(sig["ref"]))


## Hôte → chaque invité sauf celui de `slot` (il l'a déjà affiché) : un signal de coop.
func _broadcast_signal(slot: int, kind: String, pos: Vector3, ref: int) -> void:
	for s: int in _s.registry.call("guest_slots"):
		var pid := int(_s.registry.call("peer_of", s))
		if s != slot and pid > 0 and _s.multiplayer.get_peers().has(pid):
			_s._rpc_signal.rpc_id(pid, {"slot": slot, "kind": kind, "pos": pos, "ref": ref})


## Hôte → invité : signal de coop d'un autre joueur, affiché par `hud_signals.gd`.
func _rpc_signal(info: Dictionary) -> void:
	if _s.role != "guest" or _s.state != _s.State.RUNNING or not (info.get("slot") is int):
		return
	var cfg: Dictionary = GameData.get_domain("hud").get("team_signal", {})
	var sig := TeamSignalRules.sanitize(info, float(cfg.get("bound_m", 300.0)))
	var hud := _signals_hud()
	if sig.is_empty() or hud == null:
		return
	hud.call("receive", int(info["slot"]), str(sig["kind"]), sig["pos"], int(sig["ref"]))


func _signals_hud() -> Node:
	if is_instance_valid(_s.signals_hud):
		return _s.signals_hud
	return _s.get_tree().get_first_node_in_group(&"team_signals")


## Référence réseau d'un ennemi ou d'un objet de l'arène (0 : aucun, hors ligne, ou non répliqué).
func ref_of_node(n: Variant) -> int:
	if n == null or not is_instance_valid(n) or not (n is Node):
		return 0
	if _s.role == "host" and _s._replicator != null:
		return int(_s._replicator.call("ref_of", n))
	if _s.role == "guest":
		return int((n as Node).get_meta(&"net_ref", 0))
	return 0


## Nœud de l'arène désigné par une référence réseau d'entité (`ref_of_node`), ou null.
func node_of_ref(ref: int) -> Node:
	if ref <= 0:
		return null
	if _s.role == "host" and _s._replicator != null:
		return _s._replicator.call("node_of", ref) as Node
	if _s.role == "guest" and _s._world != null:
		return _s._world.call("entity", ref) as Node
	return null


func send_request(kind: String, args: Dictionary) -> void:
	if _s.role == "guest" and _s.state == _s.State.RUNNING and _s.multiplayer.get_peers().has(1):
		_s._rpc_request.rpc_id(1, kind, args)


## Hôte : une offre vient d'entrer dans la réserve de `slot` ; si c'est un invité, elle lui est envoyée.
func _on_offer_reserved(slot: int, offer_id: int) -> void:
	if _s.role != "host" or slot == SlotRegistry.HOST_SLOT or not is_instance_valid(_s.match_server):
		return
	var pid := int(_s.registry.call("peer_of", slot))
	if pid <= 0 or not _s.multiplayer.get_peers().has(pid):
		return
	var info: Dictionary = _s.match_server.call("offer_info", offer_id)
	if info.is_empty():
		return
	_s._rpc_offer.rpc_id(pid, {"id": offer_id, "items": info["items"], "boss": str(info.get("kind", "")) == "boss",
		"level": int(info.get("level", 0))})


## Directeur du Débordement et équipe du héros de l'emplacement `slot` ({} hors Débordement ou sans héros d'équipe).
func _pvp_for(slot: int) -> Dictionary:
	var arena: Node = _s.match_server.get_parent()
	var director := arena.get_node_or_null("DebordementDirector") if arena != null else null
	var hero: Node = _s.match_server.call("hero_in_slot", slot)
	var team := str(hero.get("pvp_team")) if hero != null and hero.get("pvp_team") != null else ""
	if director == null or not director.has_method("request_send") or team == "":
		return {}
	return {"director": director, "team": team}
