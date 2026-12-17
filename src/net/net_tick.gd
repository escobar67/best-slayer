extends RefCounted
## Boucle à tick fixe de la session (plan multijoueur E11-E14) : tick de l'hôte (entrées des invités, instantanés,
## événements, états d'emplacement, accusés), prédiction de l'invité, retard et pertes simulés, envoi des trames
## locales de l'invité.
## Sorti de `net_session.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24) : l'état
## (`_receivers`, `_replicator`, `_lag_queue`…) reste sur la session, lu et écrit ici par `_s` ; `_physics_process`
## reste sur la session et appelle ce module.
##
## Exemple (fait par la session à chaque tick) :
##   var ticking := NetTick.new(session)
##   ticking._host_tick()

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const LossModel := preload("res://src/net/loss_model.gd")
const Prediction := preload("res://src/net/prediction.gd")
const SlotDelta := preload("res://src/net/slot_delta.gd")
const SlotRegistry := preload("res://src/net/slot_registry.gd")

## La session (`net_session.gd`, nœud `/root/NetSession`) : son état est lu et écrit ici.
var _s: Node
## Hôte : pings en attente d'écho, par emplacement : {numéro: heure d'envoi (ms)} ; oubliés après PING_KEEP_MS.
var _pings := {}
var _ping_seq := 0
const PING_KEEP_MS := 5000
const LEAD_STEP := 2
const PvpBotPilot := preload("res://src/gameplay/pvp/pvp_bot_pilot.gd")
## Hôte, Débordement : pilote de bot qui tient le héros de chaque invité coupé (par emplacement), jusqu'à son retour.
var _relief := {}
const TICK_MS := 1000.0 / 60.0


func _init(session: Node = null) -> void:
	_s = session


func _host_tick() -> void:
	if not is_instance_valid(_s.match_server):
		return
	var tick := int(_s.match_server.get("tick"))
	for slot: int in _s._receivers:
		if bool(_s.registry.call("is_absent", slot)) or _s._cold_slots.has(slot):
			var idle: RefCounted = _relief_frame(slot) if _s.pvp_rewind != null else null
			_s.match_server.call("submit_input", slot, idle if idle != null else InputFrame.make(0, Vector2.ZERO, 0.0, 0))   # coupé : immobile
			continue
		var rx: RefCounted = _s._receivers[slot]
		var hero: Node = _s.match_server.call("hero_in_slot", slot)
		var predicted := hero != null and (_s.config.get("prediction_heroes", []) as Array).has(str(hero.get("hero_id")))
		var step: Dictionary = _s.host_inputs(rx, predicted, int(_s._holds.get(slot, 0)), _s.config)
		for f: RefCounted in step["frames"]:
			_s.match_server.call("submit_input", slot, f)
		_s._holds[slot] = int(step["held"])
		if hero != null:
			hero.set("net_hold", bool(step["hold"]))
			hero.set("net_extra_step", bool(step["extra"]))
		var d: Array = _s._depth.get(slot, [0, 0, 0])
		_s._depth[slot] = [int(d[0]) + int(rx.call("pending")), int(d[1]) + 1,
			int(d[2]) + (1 if (step["frames"] as Array).is_empty() else 0)]
	if bool(_s.registry.call("awaiting_rejoin")):   # sinon rien à expirer (aucune liste créée à ce tick)
		for slot: int in _s.registry.call("expire", tick):
			_s._receivers.erase(slot)
			_s.match_server.call("leave", slot)   # délai de grâce dépassé : parti
			_s.peer_left.emit(slot, "timeout")
		if not bool(_s.registry.call("awaiting_rejoin")):
			(_s.multiplayer as SceneMultiplayer).refuse_new_connections = true
	var period: int = _s.TICKS_PER_SECOND / maxi(_s.snapshot_hz, 1)
	if period > 0 and tick % period == 0:
		_send_world(tick)
		if _s._replicator != null:
			_s._resume._send_marks()
	if tick % _s.SLOT_STATE_EVERY == 0:
		_send_slot_states()
		if _s.match_server.has_method("wave_run") and int(_s.match_server.get("run_stats").get("wave")) > 1:
			_s._resume._note_progress(_s.match_server.call("wave_run", SlotRegistry.HOST_SLOT))


## Hôte : état de chaque invité (relances, portefeuille, forge) s'il a changé depuis le dernier envoi.
func _send_slot_states() -> void:
	if not _s.match_server.has_method("remote_slot_state"):
		return
	for slot: int in _s.registry.call("guest_slots"):
		var pid := int(_s.registry.call("peer_of", slot))
		if pid <= 0 or not _s.multiplayer.get_peers().has(pid):
			continue
		var st: Dictionary = _s.match_server.call("remote_slot_state", slot)
		var director: Node = _s._requests._events_director()
		var hero: Node = _s.match_server.call("hero_in_slot", slot)
		if director != null and hero != null:
			st["pacts"] = int(director.call("pacts_of", hero))   # coût du prochain pacte (invite de l'autel)
		if hero != null and hero.has_method("motion_stats"):
			st["motion"] = hero.call("motion_stats")   # vitesses de l'hôte pour le héros prédit de l'invité (E19)
		if _s.pvp_rewind != null and hero != null and hero.get("net_input_tick") is int and int(hero.get("net_input_tick")) >= 0:
			# Débordement : avance du compte de ticks de l'invité sur l'hôte (sa trame G est jouée au tick H de l'hôte :
			# G − H ; lue ici avant le pas du tick, d'où le − 1). L'invité date avec elle les Brèches annoncées
			# (`_predicted_host_tick`). Renvoyée seulement si elle bouge d'au moins LEAD_STEP ticks.
			var lead := int(hero.get("net_input_tick")) - (int(_s.match_server.get("tick")) - 1)
			var known: Variant = (_s._slot_states.get(slot, {}) as Dictionary).get("lead")
			st["lead"] = int(known) if known is int and absi(lead - int(known)) < LEAD_STEP else lead
		var delta := SlotDelta.diff(_s._slot_states.get(slot, {}), st)   # seules les clés changées (mesure 2026-12-06)
		if not delta.is_empty():
			_s._slot_states[slot] = st
			_s._rpc_slot.rpc_id(pid, delta)


## Hôte : accusé de prédiction (E19) à chaque invité : dernier tick de SES entrées appliqué, position, vitesse,
## étourdissement, sol, coup du combo, recharges du dash et de la compétence, blocage et préparation de l'ultime de son
## héros après ce tick, profondeur moyenne de son tampon d'entrées et ticks sans trame
## depuis l'accusé précédent (l'invité règle son avance avec, `Prediction.on_depth`).
func _send_acks() -> void:
	for slot: int in _s.registry.call("guest_slots"):
		var pid := int(_s.registry.call("peer_of", slot))
		var hero: Node = _s.match_server.call("hero_in_slot", slot)
		if pid <= 0 or not _s.multiplayer.get_peers().has(pid) or not (hero is CharacterBody3D) or not hero.has_method("net_lock_ticks"):
			continue
		var body := hero as CharacterBody3D
		var d: Array = _s._depth.get(slot, [0, 0, 0])
		_s._depth[slot] = [0, 0, 0]
		var flags := (Prediction.ACK_FLOOR if body.is_on_floor() else 0) | (Prediction.ACK_DEAD if bool(hero.get("_dead")) else 0) \
			| (Prediction.ACK_CONNECTED if bool(hero.get("_dash_strike_connected")) else 0)
		_s._rpc_ack.rpc_id(pid, Prediction.encode_ack(int(hero.get("net_input_tick")), body.global_position, body.velocity,
			int(hero.get("_stagger_ticks")), flags, float(d[0]) / maxf(float(d[1]), 1.0), int(d[2]), int(hero.get("_combo_step")),
			int(hero.get("_dash_cd_ticks")), int(hero.get("_skill_cd_ticks")), int(hero.call("net_lock_ticks")),
			int(hero.get("_ult_windup_ticks"))))


## Invité, au départ de la partie : le héros local passe en prédiction s'il est listé dans net.json >
## prediction_heroes (E19 ; les autres restent placés par l'hôte, comme en J1).
func _enable_prediction() -> void:
	if not is_instance_valid(_s._local_hero) or not _s._local_hero.has_method("enable_prediction"):
		return
	var listed: Variant = _s.config.get("prediction_heroes", [])
	if not (listed is Array and (listed as Array).has(str(_s._local_hero.get("hero_id")))):
		return
	_s._local_hero.call("enable_prediction", _s.config)
	if _s._bot_input != null:
		_s._local_hero.set("frame_source", Callable(_s._bot_input, "next_frame"))
	if _s._world != null:
		_s._world.set("predicted_slot", int(_s._local_hero.get("slot")))


## Latence simulée : vrai si le message (`deliver`, déjà lié à ses arguments) est retenu ou jeté au lieu d'être livré
## tout de suite. `unreliable` : il peut être perdu (part `sim_loss`).
func _lagged(deliver: Callable, unreliable: bool) -> bool:
	if _s.sim_lag_ms <= 0 and _s.sim_loss <= 0.0:
		return false
	if unreliable and _s.sim_loss > 0.0:
		if _s._loss == null:
			_s._loss = LossModel.new(_s.sim_loss, _s.sim_burst, _s.sim_burst_min, _s.sim_burst_max, 2211)
		if bool(_s._loss.call("next_lost")):
			return true   # perdu
	if _s.sim_lag_ms <= 0:
		return false
	_s._lag_queue.append([Time.get_ticks_msec() + _s.sim_lag_ms / 2, deliver])
	return true


## Livre, dans l'ordre d'arrivée, les messages retenus dont l'heure est venue.
func _flush_lag(now_ms: int) -> void:
	while not _s._lag_queue.is_empty() and int(_s._lag_queue[0][0]) <= now_ms:
		var entry: Array = _s._lag_queue.pop_front()
		(entry[1] as Callable).call()


## Hôte : lot d'événements puis instantané du tick `tick`, à tous les invités.
func _send_world(tick: int) -> void:
	if _s._replicator == null:
		return
	var b: Dictionary = _s._replicator.call("build", tick)
	var peers := not _s.multiplayer.get_peers().is_empty()
	# Un lot part aussi, même vide, au tick d'une empreinte : l'invité la compare à l'état de CE tick
	if peers and (not (b["events"] as Array).is_empty() or not (b["hits"] as PackedByteArray).is_empty() or int(b["hash"]) >= 0):
		_s._rpc_events.rpc(tick, b["hits"], b["events"])
		# Mesure estimée (pas de seconde sérialisation par envoi) : ~EVENT_BYTES_EST octets par événement, plus les coups
		_s._stat_acc["event_bytes"] = int(_s._stat_acc["event_bytes"]) + (b["events"] as Array).size() * _s.EVENT_BYTES_EST \
			+ (b["hits"] as PackedByteArray).size()
	if peers:
		_s._rpc_snapshot.rpc(b["snapshot"])
		_send_acks()
	_s._stat_acc["snap_bytes"] = int(_s._stat_acc["snap_bytes"]) + (b["snapshot"] as PackedByteArray).size()
	_s._stat_acc["snaps"] = int(_s._stat_acc["snaps"]) + 1
	_s._stat_acc["entities"] = int(b["count"])
	_s.hero_state_sent.emit(tick, b["heroes"])   # états calculés une fois par HostReplicator.build
	if int(b["hash"]) >= 0:
		_s._stat_acc["hash"] = int(b["hash"])


## Trame du héros local (signal `replica_frame`, une par tick) : envoyée à l'hôte (celle du bot si `bot`).
func _on_local_frame(frame: RefCounted) -> void:
	if _s.role != "guest" or _s.state != _s.State.RUNNING or _s._sender == null or _s._reconnecting or _s._awaiting_resume:
		return
	# Héros prédit (E19) : la trame reçue est celle qu'il vient de simuler (celle du bot si `bot`), envoyée telle quelle
	var predicted := is_instance_valid(_s._local_hero) and bool(_s._local_hero.get("predicted"))
	var f: RefCounted = _s._bot_input.call("next_frame") if _s._bot_input != null and not predicted else frame
	_s._rpc_input.rpc_id(1, _s._sender.call("push", f))


func _rpc_input(packet: PackedByteArray) -> void:
	var slot: int = _s._verified_slot("input")
	if slot < 1 or _s.state != _s.State.RUNNING or not _s._receivers.has(slot):
		return   # hors partie, aucune trame n'est consommée : rien n'est gardé (relecture SEC-002)
	if _lagged(_receive_input.bind(slot, packet), true):
		return
	_receive_input(slot, packet)


func _receive_input(slot: int, packet: PackedByteArray) -> void:
	if _s.state == _s.State.RUNNING and _s._receivers.has(slot):
		var tick := int(_s.match_server.get("tick")) if is_instance_valid(_s.match_server) else -1
		(_s._receivers[slot] as RefCounted).call("receive", packet, tick)   # trames trop en avance rejetées (audit point 11)


func _rpc_snapshot(packet: PackedByteArray) -> void:
	if _s.role != "guest" or packet.size() > 1200:
		return
	if _lagged(_rpc_snapshot_now.bind(packet), true):
		return
	_rpc_snapshot_now(packet)


func _rpc_snapshot_now(packet: PackedByteArray) -> void:
	if _s.role != "guest":
		return
	_s._stat_acc["snap_bytes"] = int(_s._stat_acc["snap_bytes"]) + packet.size()
	_s._stat_acc["snaps"] = int(_s._stat_acc["snaps"]) + 1
	if _s.state != _s.State.RUNNING or _s._world == null:
		_s._pending_snapshot = packet
		return
	if bool(_s._world.call("on_snapshot", packet, Time.get_ticks_msec())):
		var snap: Dictionary = _s._world.get("last_snapshot")   # décodé une fois, par le monde
		_s.hero_state_applied.emit(int(snap["tick"]), snap["heroes"])


func _rpc_events(tick: int, hits: PackedByteArray, events: Array) -> void:
	if _lagged(_rpc_events_now.bind(tick, hits, events), false):
		return
	_rpc_events_now(tick, hits, events)


func _rpc_events_now(tick: int, hits: PackedByteArray, events: Array) -> void:
	if _s.role != "guest" or _s._world == null or _s.state != _s.State.RUNNING:
		return
	_s._stat_acc["event_bytes"] = int(_s._stat_acc["event_bytes"]) + hits.size()
	_s._world.call("on_events", tick, hits, events)


## Invité (audit point 51) : ses PV d'entités diffèrent de ceux de l'hôte `hash_resync_after` fois de suite ; il
## demande une image complète (une par série de `hash_resync_after` écarts : une demande perdue ou refusée est refaite
## à la série suivante ; aucune pendant une reconnexion, dont la reprise en apporte une).
func _on_world_resync() -> void:
	if _s.role != "guest" or _s.state != _s.State.RUNNING or _s._awaiting_resume or _s._reconnecting:
		return
	_s._awaiting_image = true
	_s._rpc_request_image.rpc_id(1)


## Hôte (audit point 51) : un invité demande une image complète des entités. Accordée au plus une fois toutes les
## `image_request_cooldown_s` par emplacement (au-delà : ignorée et comptée) ; l'hôte reste seul juge de l'état.
func _rpc_request_image() -> void:
	var slot: int = _s._verified_slot("reliable")
	if slot < 1 or _s.state != _s.State.RUNNING or _s._replicator == null or _s._cold_slots.has(slot):
		return
	var now := Time.get_ticks_msec()
	var cooldown_ms := int(float(_s.config.get("image_request_cooldown_s", 5.0)) * 1000.0)
	if _s._image_sent_ms.has(slot) and now - int(_s._image_sent_ms[slot]) < cooldown_ms:
		_s.counters["images_refused"] = int(_s.counters.get("images_refused", 0)) + 1
		return
	_s._image_sent_ms[slot] = now
	var tick := int(_s.match_server.get("tick")) if is_instance_valid(_s.match_server) else 0
	_s.counters["images_sent"] = int(_s.counters.get("images_sent", 0)) + 1
	_s._rpc_image.rpc_id(_s.multiplayer.get_remote_sender_id(), {"tick": tick, "image": _s._replicator.call("full_image", tick)})


## Hôte → invité (audit point 51) : image complète demandée ; même canal fiable que les lots d'événements, donc
## appliquée dans l'ordre (retard simulé compris).
func _rpc_image(info: Dictionary) -> void:
	if _lagged(_rpc_image_now.bind(info), false):
		return
	_rpc_image_now(info)


func _rpc_image_now(info: Dictionary) -> void:
	if _s.role != "guest" or _s.state != _s.State.RUNNING or _s._world == null or not _s._awaiting_image or _s._awaiting_resume \
			or not (info.get("tick") is int and info.get("image") is Array):
		return
	_s._awaiting_image = false
	_s._world.call("apply_image", int(info["tick"]), info["image"])


## Hôte → invité : accusé de prédiction (E19, `Prediction.encode_ack`) de SON héros, envoyé avec chaque instantané.
func _rpc_ack(packet: PackedByteArray) -> void:
	if _s.role != "guest" or packet.size() != Prediction.ACK_BYTES:
		return
	if _lagged(_rpc_ack_now.bind(packet), true):
		return
	_rpc_ack_now(packet)


func _rpc_ack_now(packet: PackedByteArray) -> void:
	if _s.role != "guest" or _s.state != _s.State.RUNNING:
		return
	var ack := Prediction.decode_ack(packet)
	if ack.is_empty():
		_s.counters["bad_state"] = int(_s.counters["bad_state"]) + 1
		return
	if is_instance_valid(_s._local_hero) and bool(_s._local_hero.get("predicted")):
		_s._local_hero.call("queue_net_ack", ack)


# --- Aller-retour mesuré par l'application (lot 10 : rembobinage PvP, outil de mesure) ------------------------------

## Hôte, en partie de Débordement ou sous l'outil de mesure : un `_rpc_ping` numéroté par invité toutes les
## `pvp_ping_ms`. L'heure d'envoi reste chez l'hôte (`_pings`) : l'invité ne renvoie que le numéro.
func _send_pings(now: int) -> void:
	if _s.role != "host" or _s.state != _s.State.RUNNING or (_s.pvp_rewind == null and _s.pvp_probe == null) \
			or now < _s._ping_next_ms:
		return
	_s._ping_next_ms = now + maxi(int(_s.config.get("pvp_ping_ms", 250)), 16)
	_ping_seq = (_ping_seq + 1) & 0xFFFF
	for slot: int in _s.registry.call("guest_slots"):
		var pid := int(_s.registry.call("peer_of", slot))
		if pid > 0 and _s.multiplayer.get_peers().has(pid):
			var sent: Dictionary = _pings.get(slot, {})
			sent[_ping_seq] = now
			for old: int in sent.keys():
				if now - int(sent[old]) > PING_KEEP_MS:
					sent.erase(old)
			_pings[slot] = sent
			_s._rpc_ping.rpc_id(pid, _ping_seq, int(roundf(float(_s.app_rtt_ms.get(slot, 0.0)))))


## Invité : le numéro `seq` est renvoyé tel quel ; `rtt_ms` = dernier aller-retour que l'hôte a mesuré pour cet invité
## (gardé dans `my_rtt_ms`).
func _rpc_ping(seq: int, rtt_ms: int) -> void:
	if _s.role != "guest" or _s.state != _s.State.RUNNING:
		return
	if _lagged(_ping_now.bind(seq, rtt_ms), true):
		return
	_ping_now(seq, rtt_ms)


func _ping_now(seq: int, rtt_ms: int) -> void:
	if _s.role != "guest" or _s.state != _s.State.RUNNING or _s._reconnecting:
		return
	_s.my_rtt_ms = float(clampi(rtt_ms, 0, 5000))
	_s.rtt_measured.emit(0, _s.my_rtt_ms)
	_s._rpc_pong.rpc_id(1, seq)


## Hôte : écho d'un invité (limite de débit à part des entrées : une rafale de rattrapage ne jette pas les échos).
## L'hôte en tire l'aller-retour de CET invité (borné, lissé) et son rembobinage PvP.
func _rpc_pong(seq: int) -> void:
	var slot: int = _s._verified_slot("pong")
	if slot < 1 or _s.state != _s.State.RUNNING:
		return
	if _lagged(_pong_now.bind(slot, seq), true):
		return
	_pong_now(slot, seq)


## Un écho ne compte que pour un ping que l'hôte a VRAIMENT envoyé à cet invité et pas encore vu revenir : un numéro
## inconnu, rejoué ou trop vieux est ignoré (compteur `bad_pong`). Un invité ne peut donc pas inventer un aller-retour ;
## il peut seulement retarder ses échos, ce qui ne lui donne rien au-delà de `pvp_rewind_max_ms`.
func _pong_now(slot: int, seq: int) -> void:
	if _s.role != "host" or _s.state != _s.State.RUNNING:
		return
	var sent: Dictionary = _pings.get(slot, {})
	if not sent.has(seq):
		_s.counters["bad_pong"] = int(_s.counters.get("bad_pong", 0)) + 1
		return
	var rtt := float(Time.get_ticks_msec() - int(sent[seq]))
	sent.erase(seq)
	if rtt < 0.0 or rtt > float(PING_KEEP_MS):
		return
	_s.app_rtt_ms[slot] = lerpf(float(_s.app_rtt_ms[slot]), rtt, 0.2) if _s.app_rtt_ms.has(slot) else rtt
	if _s.pvp_rewind != null:
		_s.pvp_rewind.call("set_rtt", slot, float(_s.app_rtt_ms[slot]), int(_s.snapshot_hz))
	_s.rtt_measured.emit(slot, rtt)


## Invité : tick de l'hôte auquel sera joué le PROCHAIN pas de son héros local. Héros prédit dont l'hôte a donné
## l'avance (`pvp_tick_lead`) : compte exact, son tick suivant − avance. Sinon estimation : tick des instantanés (en
## retard du trajet descendant) + aller-retour mesuré. Sert à dater les Brèches annoncées (juge P0-2).
func _predicted_host_tick() -> float:
	var hero: Variant = _s._local_hero
	if is_instance_valid(hero) and bool(hero.get("predicted")) and _s.pvp_tick_lead != _s.NO_LEAD:
		return float(int(hero.get("_sim_tick")) + 1 - _s.pvp_tick_lead)
	if _s._world == null:
		return 0.0
	return float((_s._world.get("clock") as RefCounted).call("server_tick", Time.get_ticks_msec())) + _s.my_rtt_ms / TICK_MS


## Hôte, Débordement : trame du bot qui remplace l'invité coupé de `slot` (`pvp_bot_pilot.gd`, le même que les bots des
## places libres) ; null sans directeur du mode ou sans héros (le héros reste alors immobile).
func _relief_frame(slot: int) -> RefCounted:
	var hero: Node = _s.match_server.call("hero_in_slot", slot)
	var director: Node = _s.get_tree().get_first_node_in_group(&"pvp_director") if _s.is_inside_tree() else null
	if not (hero is Node3D) or director == null or not director.has_method("breach_open"):
		return null
	hero.set("net_hold", false)
	hero.set("net_extra_step", false)
	if not _relief.has(slot):
		_relief[slot] = PvpBotPilot.new()
	return (_relief[slot] as RefCounted).call("next_frame", hero, _s.match_server, director)
