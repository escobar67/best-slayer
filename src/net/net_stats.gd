extends RefCounted
## Journal et écran F3 de la session (plan multijoueur E17) : mesures de chaque seconde (débit, RTT, pertes,
## instantanés, prédiction), cadence des instantanés de l'hôte, journal `user://logs/net_<rôle>_<date>.log`.
## Sorti de `net_session.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24) : les mesures
## (`net_stats`, `_stat_acc`…) restent sur la session, lues et écrites ici par `_s`.
##
## Exemple (fait par `_process` de la session) :
##   var stats := NetStats.new(session)
##   stats._tick_stats(Time.get_ticks_msec())

const NetDebugOverlay := preload("res://src/ui/net_debug_overlay.gd")

## La session (`net_session.gd`, nœud `/root/NetSession`) : son état est lu et écrit ici.
var _s: Node


func _init(session: Node = null) -> void:
	_s = session


## Partie lancée : écran F3 et journal `user://logs/net_<rôle>_<date>.log` (une ligne par seconde).
func _start_running_tools() -> void:
	_s._stat_ms = Time.get_ticks_msec()
	_s._frame_max_ms = 0   # la plus longue image se mesure en partie (pas pendant le chargement ni le préchauffage)
	_s._frame_last_ms = 0
	_s._overlay = NetDebugOverlay.new()
	_s._overlay.set("session", _s)
	_s.get_tree().root.add_child.call_deferred(_s._overlay)
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path("user://logs"))
	var stamp := Time.get_datetime_string_from_system().replace(":", "-")
	_s._log = FileAccess.open("user://logs/net_%s_%s.log" % [_s.role, stamp], FileAccess.WRITE)


## Mesures de la seconde écoulée (appelé par _process en partie).
func _tick_stats(now: int) -> void:
	if _s.state != _s.State.RUNNING or now - _s._stat_ms < 1000:
		return
	var secs := float(now - _s._stat_ms) / 1000.0
	_s._stat_ms = now
	var traffic: Dictionary = _s.transport.call("traffic", _s._peer) if _s.transport.has_method("traffic") else {}
	var peers := _s.multiplayer.get_peers()
	var link: Dictionary = _s.transport.call("stats", _s._peer, peers)
	var rtt := 0
	var loss := 0.0
	for id: int in link:
		rtt = maxi(rtt, int((link[id] as Dictionary).get("rtt_ms", 0)))
		loss = maxf(loss, float((link[id] as Dictionary).get("packet_loss", 0.0)))
	var snaps := maxi(int(_s._stat_acc["snaps"]), 1)
	_s.net_stats = {"role": _s.role, "down_Bps": roundi(float(traffic.get("in", 0)) / secs),
		"up_Bps": roundi(float(traffic.get("out", 0)) / secs), "rtt_ms": rtt, "loss": loss,
		"snap_bytes": int(_s._stat_acc["snap_bytes"]) / snaps, "snaps_per_s": roundi(float(_s._stat_acc["snaps"]) / secs),
		"event_Bps": roundi(float(_s._stat_acc["event_bytes"]) / secs), "peers": peers.size()}
	_s.net_stats["frame_max_ms"] = _s._frame_max_ms   # plus longue image de la seconde (gel d'un PC lent)
	if _s._loss != null:   # perte simulée (harnais) : messages reçus jetés, rafales ouvertes
		_s.net_stats["sim_lost"] = int(_s._loss.get("lost"))
		_s.net_stats["sim_bursts"] = int(_s._loss.get("bursts"))
	_s._frame_max_ms = 0
	if _s.role == "host":
		var rate: Dictionary = _s.send_rate(_s.snapshot_hz, loss, rtt, _s._link_bad_s, _s._link_good_s, _s.config)
		_s._link_bad_s = int(rate["bad_s"])
		_s._link_good_s = int(rate["good_s"])
		_s.snapshot_hz = int(rate["hz"])
		_s.net_stats["snapshot_hz"] = _s.snapshot_hz
	if _s.role == "host" and _s._replicator != null:
		_s.net_stats["decor_outside"] = int(_s._replicator.get("decor_outside"))
		_s.net_stats["kills"] = int(_s.match_server.get("kills")) if is_instance_valid(_s.match_server) else 0
		_s.net_stats["skipped_decor"] = int(_s._replicator.get("skipped_decor"))
		_s.net_stats["entities"] = int(_s._stat_acc.get("entities", 0))
		_s.net_stats["tracked"] = int(_s._replicator.call("tracked"))
		_s.net_stats["dropped_hits"] = int(_s._replicator.get("dropped_hits"))
		var merged := 0
		var dupes := 0
		var ahead := 0
		var denied := 0
		for slot: int in _s._receivers:
			merged += int((_s._receivers[slot] as RefCounted).get("merged"))
			dupes += int((_s._receivers[slot] as RefCounted).get("duplicates"))
			ahead += int((_s._receivers[slot] as RefCounted).get("ahead"))
			denied += int((_s._receivers[slot] as RefCounted).get("budget_denied"))
		_s.net_stats["in_merged"] = merged   # trames d'invités fusionnées (tampon plein) : appuis décalés d'un tick
		_s.net_stats["in_dupes"] = dupes
		_s.net_stats["in_ahead"] = ahead   # trames trop en avance du tick de l'hôte, rejetées (audit point 11)
		_s.net_stats["in_budget_denied"] = denied   # pas de rattrapage refusés : budget de pas épuisé (audit point 11)
	elif _s._world != null:
		var wc: Dictionary = _s._world.get("counters")
		_s.net_stats["entities"] = int(_s._world.call("replica_count"))
		for k in ["hash_ok", "hash_diff", "hash_skipped", "old", "bad", "bad_events", "replicas_max", "decor"]:
			_s.net_stats[k] = int(wc.get(k, 0))
		_s.net_stats["prewarm_ms"] = int(_s._world.get("prewarm_ms"))
		if is_instance_valid(_s._local_hero) and bool(_s._local_hero.get("predicted")):
			var pred: RefCounted = _s._local_hero.get("prediction")
			var pc: Dictionary = pred.get("counters")
			_s.net_stats["pred"] = {"acks": int(pc["acks"]), "replays": int(pc["replays"]), "smooth": int(pc["smooth"]),
				"snaps": int(pc["snaps"]), "knockbacks": int(pc["knockbacks"]), "aligned": int(pc["aligned"]), "err_mean_cm": snappedf(float(pred.call("mean_error")) * 100.0, 0.01),
				"err_max_cm": snappedf(float(pc["err_max"]) * 100.0, 0.01), "unmatched": int(pc["unmatched"]),
				"starved": int(pc["starved"]), "dilation": snappedf(float(pred.get("dilation")), 0.001),
				"pending": int(pred.call("pending"))}
		var srv: Variant = _s._world.get("server")
		if is_instance_valid(srv):
			_s.net_stats["kills"] = int((srv as Node).get("kills"))
	_s._stat_acc = {"snap_bytes": 0, "snaps": 0, "event_bytes": 0}
	if _s._log != null:
		_s._log.store_line("%d %s" % [now, JSON.stringify(_s.net_stats)])
	_s.stats_updated.emit(_s.net_stats)
