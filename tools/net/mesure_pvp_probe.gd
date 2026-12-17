extends Node
## Corps de l'outil de mesure réseau du PvP Débordement (lot 10 du plan PvP) : voir `tools/net/mesure_pvp.gd`, qui le
## charge une fois les autoloads du jeu en place (un script lancé par `-s` est compilé avant eux). Réservé à l'outil.

const NetSession := preload("res://src/net/net_session.gd")
const NetLobby := preload("res://src/net/net_lobby.gd")
const GameData := preload("res://src/core/game_data.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Brain := preload("res://src/gameplay/pvp/pvp_bot_brain.gd")
const PvpBotPilot := preload("res://src/gameplay/pvp/pvp_bot_pilot.gd")
const PvpRewind := preload("res://src/net/pvp_rewind.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")

const TICK_MS := 1000.0 / 60.0
## Graine fixe : même partie à chaque passage (les profils se comparent).
const SEED := 20261216
## Délai pour que la partie démarre (connexion, chargements), en secondes.
const STARTUP_LIMIT_S := 240.0
## L'hôte attend les derniers relevés des invités après la mesure.
const HOST_EXTRA_S := 4.0
## Période des relevés envoyés par un invité à l'hôte (ms) et nombre de coups au plus par relevé.
const REPORT_MS := 500
const REPORT_MAX := 48
## Appariement par IDENTIFIANT de coup (juge P1-7), sans fenêtre de temps : un coup prédit par l'invité porte le numéro
## de sa trame d'entrée (tick de l'invité) ; l'hôte note, pour chaque coup appliqué, la trame de cet invité qu'il jouait
## (`net_input_tick`). Même coup = même attaquant, même victime, même trame, à ID_SLACK ticks près (un coup a plusieurs
## ticks actifs : l'hôte peut toucher un ou deux ticks avant ou après l'invité). ID_SLACK reste sous la moitié de
## l'écart entre deux coups du pilote (18 ticks) : un coup ne prend jamais la confirmation du suivant.
const ID_SLACK := 8
## Un coup prédit sans confirmation revenue après GHOST_MS est compté fantôme chez l'invité (affichage seulement : le
## décompte exact des coups refusés est fait chez l'hôte, par identifiant).
const GHOST_MS := 1500
## Secondes avant l'ouverture forcée des Brèches (sans --free-breach).
const BREACH_LEAD_S := 3.0
## Ping de l'outil (ms) : plus serré que celui du jeu, pour des centiles stables.
const PING_MS := 100


## Pilote d'un invité pendant la mesure : va au héros adverse le plus proche par les Brèches et l'attaque.
class DuelDriver extends RefCounted:
	var hero: Node3D
	var server: Node
	var mirror: Node
	var tick := 0
	var _yaw := 0.0
	var _obstacles: Array = []
	var _pilot := PvpBotPilot.new()
	const ATTACK_EVERY := 18

	func next_frame() -> RefCounted:
		var t := tick
		tick += 1
		if not is_instance_valid(hero) or not is_instance_valid(mirror) or bool(hero.get("_dead")) or bool(mirror.get("finished")):
			return InputFrame.make(t, Vector2.ZERO, _yaw, 0)
		var deb: Dictionary = mirror.get("deb")
		var cfg: Dictionary = deb.get("bots", {})
		var layout: Dictionary = mirror.get("layout")
		if _obstacles.is_empty():
			_obstacles = Brain.obstacles(GameData.get_domain("arena_debordement"))
		var pos := hero.global_position
		var target: Node3D = null
		for h: Node3D in server.call("heroes"):
			if is_instance_valid(h) and str(h.get("pvp_team")) != str(hero.get("pvp_team")) and not bool(h.get("_dead")) \
					and (target == null or Brain.flat_distance(pos, h.global_position) < Brain.flat_distance(pos, target.global_position)):
				target = h
		if target == null or not bool(mirror.call("breach_open")):
			return InputFrame.make(t, Vector2.ZERO, _yaw, 0)
		var reach := float(_pilot.call("_attack_range", hero, cfg)) + float(_pilot.call("_radius", target, layout))
		var dist := Brain.flat_distance(pos, target.global_position)
		var dir := Vector2.ZERO
		if dist > reach * 0.8:
			var waypoint := Brain.next_waypoint(pos, target.global_position, layout, cfg)
			dir = Brain.steer(pos, waypoint, _obstacles, float((cfg.get("move", {}) as Dictionary).get("avoid_margin", 1.0)))
		if dist <= reach * 2.0:
			_yaw = Brain.yaw_to(pos, target.global_position, _yaw)
		elif dir.length() > 0.001:
			_yaw = atan2(-dir.x, -dir.y)
		var buttons := InputFrame.ATTACK if dist <= reach and t % ATTACK_EVERY == 0 else 0
		return InputFrame.make(t, Brain.move_for(dir, _yaw), _yaw, buttons)


## Reçoit chez l'hôte les relevés des invités (`net_requests.gd`, demande « pvp_probe »).
## hits : [victime, trame de l'invité, tick de l'hôte estimé, heure locale ms, x vu, z vu] ;
## confirms : [victime, heure locale ms] (confirmations de SES coups revenues, dans l'ordre) ;
## taken : [attaquant, tick de l'hôte estimé].
class Sink extends RefCounted:
	var hits := {}
	var confirms := {}
	var taken := {}
	var finals := {}
	const SHAPES := {"hits": 6, "confirms": 2, "taken": 2}

	func on_guest_report(slot: int, args: Dictionary) -> void:
		for key: String in SHAPES:
			var got: Variant = args.get(key)
			if not (got is Array) or (got as Array).size() > 64:
				continue
			var into: Dictionary = get(key)
			for row: Variant in got:
				if row is Array and (row as Array).size() == int(SHAPES[key]) and _numbers(row):
					if not into.has(slot):
						into[slot] = []
					(into[slot] as Array).append(row)
		if args.get("final") is Dictionary:
			finals[slot] = args["final"]

	static func _numbers(row: Array) -> bool:
		for v: Variant in row:
			if not (v is int or v is float) or not is_finite(float(v)):
				return false
		return true


var opts := {}
var session: Node
var sink := Sink.new()
var _boot_ms := 0
var _run_ms := -1
var _done := false
var _started := false
var _director: Node
var _free_breach := false
var _driver: DuelDriver
## Hôte : coups héros → héros appliqués [attaquant, victime, tick, trame de l'invité attaquant (−1 : hôte ou bot),
## x et z de la victime rembobinée, x et z de la victime au présent, rembobiné (0 / 1)].
## Invité : coups prédits en attente de confirmation.
var _host_hits: Array = []
var _pending_confirms: Array = []
## Hôte : ticks de recul appliqués à chaque invité, relevés à chaque aller-retour mesuré.
var _rewind_ticks := {}
## Invité : trame du dernier coup prédit par victime (un seul relevé par coup).
var _last_predicted := {}
var _rtt := {}
var _seconds: Array = []
var _packets := {"in": 0, "out": 0, "in_bytes": 0, "out_bytes": 0}
var _pending_hits: Array = []
var _pending_taken: Array = []
var _open_hits: Array = []
var _ghosts := 0
var _predicted := 0
var _report_ms := 0
var _ended_early := ""


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	_start()


static func parse_args(args: PackedStringArray) -> Dictionary:
	var out := {"role": "", "ip": "127.0.0.1", "port": 0, "clients": 1, "seconds": 60.0, "lag": 0, "loss": 0.0, "out": "",
		"hero": "", "rewind_max": -1, "interp": -1, "free_breach": false, "no_fallback": false}
	for a in args:
		var kv := a.split("=", true, 1)
		var v := kv[1] if kv.size() > 1 else ""
		match kv[0]:
			"host", "join": out["role"] = kv[0]   # rôle nu (lanceur Windows : `mesure_pvp.bat host --clients=3`)
			"--role": out["role"] = v if v in ["host", "join"] else ""
			"--ip": out["ip"] = v
			"--port": out["port"] = clampi(int(v), 0, 65535)
			"--clients": out["clients"] = clampi(int(v), 1, 3)
			"--seconds": out["seconds"] = clampf(float(v), 5.0, 3600.0)
			"--lag": out["lag"] = clampi(int(v), 0, 1000)
			"--loss": out["loss"] = clampf(float(v), 0.0, 0.5)
			"--out": out["out"] = v
			"--hero": out["hero"] = Roster.valid_id(v)
			"--rewind-max": out["rewind_max"] = clampi(int(v), 0, 1000)
			"--interp": out["interp"] = clampi(int(v), 0, 500)
			"--free-breach": out["free_breach"] = true
			"--no-fallback": out["no_fallback"] = true
	return out


func _start() -> void:
	opts = parse_args(OS.get_cmdline_user_args())
	if str(opts["role"]) == "":
		print("MESUREPVP usage : --role=host|join [--ip=A] [--port=N] [--clients=1..3] [--seconds=S] [--lag=MS] [--loss=P] [--out=F] [--rewind-max=MS] [--interp=MS] [--hero=ID] [--free-breach] [--no-fallback]")
		get_tree().quit(2)
		return
	_boot_ms = Time.get_ticks_msec()
	_free_breach = bool(opts["free_breach"])
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = (GameData.get_domain("net") as Dictionary).duplicate(true)
	cfg["upnp_enabled"] = false
	cfg["pvp_ping_ms"] = PING_MS
	if int(opts["rewind_max"]) >= 0:
		cfg["pvp_rewind_max_ms"] = int(opts["rewind_max"])
	if bool(opts["no_fallback"]):
		# le repli à 15 instantanés/s ne se déclenche plus (seuils hors d'atteinte) : mesure à débit constant
		cfg["snapshot_fallback_loss"] = 2.0
		cfg["snapshot_fallback_rtt_ms"] = 1000000
	if int(opts["interp"]) >= 0:
		cfg["pvp_interp_delay_ms"] = int(opts["interp"])
	session = NetSession.ensure(get_tree())
	session.set("config", cfg)
	session.set("bot", true)
	session.set("sim_lag_ms", int(opts["lag"]))
	session.set("sim_loss", float(opts["loss"]))
	session.set("pvp_probe", sink)
	var settings := get_tree().root.get_node_or_null("MatchSettings")
	if settings != null and str(opts["hero"]) != "":
		settings.set("hero", str(opts["hero"]))
	session.connect("match_running", _on_running)
	session.connect("rtt_measured", _on_rtt)
	session.connect("stats_updated", _on_stats)
	session.connect("refused", func(code: String, g: String, h: String) -> void: _fail("refuse_%s_%s_%s" % [code, g, h]))
	session.connect("failed", func(code: String) -> void: _fail("echec_" + code))
	session.connect("state_changed", func(st: int) -> void:
		if _run_ms >= 0 and not _done and st != NetSession.State.RUNNING:
			_ended_early = "partie_finie" if st != NetSession.State.OFFLINE else "session_fermee"
			_finish())
	Combat.events().damage_taken.connect(_on_damage)
	Combat.events().hit_predicted.connect(_on_predicted)
	if str(opts["role"]) == "host":
		var err := int(session.call("host", int(opts["port"]), str(settings.get("hero")) if settings != null else ""))
		if err != OK:
			_fail("port_occupe")
			return
		session.connect("lobby_changed", func() -> void:
			if not _started and int(session.get("state")) == NetSession.State.HOSTING \
					and (session.call("lobby_players") as Array).size() >= int(opts["clients"]) + 1:
				_started = true
				session.call("start_match", NetLobby.PVP_MODE, "normal", SEED))
		print("MESUREPVP hote en attente de %d invite(s), port %d" % [int(opts["clients"]), int((session.get("config") as Dictionary).get("port", 0)) if int(opts["port"]) == 0 else int(opts["port"])])
	else:
		var target := str(opts["ip"]) + (":%d" % int(opts["port"]) if int(opts["port"]) > 0 else "")
		session.call("join", target)
		print("MESUREPVP invite vers %s" % target)


func _fail(reason: String) -> void:
	if _done:
		return
	_done = true
	print("MESUREPVP ECHEC %s" % reason)
	get_tree().quit(3)


func _role() -> String:
	return str(session.get("role"))


func _on_running() -> void:
	_run_ms = Time.get_ticks_msec()
	_report_ms = _run_ms
	print("MESUREPVP partie lancee role=%s heros=%s" % [_role(), ",".join(session.call("hero_roster"))])
	if _role() == "host":
		var server: Node = session.get("match_server")
		_director = server.get_parent().get_node_or_null("DebordementDirector") if is_instance_valid(server) else null
		if _director == null:
			_fail("pas_de_directeur")
		var rw: RefCounted = session.get("pvp_rewind")
		if rw != null:
			rw.set("trace", [])   # chaque héros adverse rejugé est noté : justesse du rembobinage
		return
	# Invité : le pilote de duel remplace le motif scripté (mêmes numéros de trames, à la suite)
	var hero: Node3D = session.get("_local_hero")
	var world: RefCounted = session.get("_world")
	var wm: Node = world.get("wave_manager") if world != null else null
	_driver = DuelDriver.new()
	_driver.hero = hero
	_driver.server = session.get("_guest_server")
	_driver.mirror = wm.get("versus_mirror") if is_instance_valid(wm) else null
	var old: RefCounted = session.get("_bot_input")
	_driver.tick = int(old.get("tick")) if old != null else 0
	session.set("_bot_input", _driver)
	if is_instance_valid(hero) and bool(hero.get("predicted")):
		hero.set("frame_source", Callable(_driver, "next_frame"))
	if _driver.mirror == null:
		_fail("pas_de_miroir")


func _physics_process(_delta: float) -> void:
	if _done or session == null:
		return
	var now := Time.get_ticks_msec()
	if _run_ms < 0:
		if float(now - _boot_ms) / 1000.0 > STARTUP_LIMIT_S:
			_fail("demarrage_trop_long")
		return
	if _role() == "host":
		_hold_breach()
	else:
		_guest_report(now, false)
	var limit := float(opts["seconds"]) + (HOST_EXTRA_S if _role() == "host" else 0.0)
	if float(now - _run_ms) / 1000.0 >= limit:
		_finish()


## Hôte : sans --free-breach, l'horloge du mode saute à l'ouverture suivante dès que les Brèches sont fermées (elle ne
## recule jamais) : les héros peuvent se battre pendant toute la mesure.
func _hold_breach() -> void:
	if _free_breach or not is_instance_valid(_director) or bool(_director.get("finished")) or bool(_director.call("breach_open")):
		return
	var left := float(_director.call("breach_seconds_left"))
	if left > BREACH_LEAD_S:
		_director.set("clock_offset_s", float(_director.get("clock_offset_s")) + left - BREACH_LEAD_S)


func _hero_slot(n: Variant) -> int:
	if n == null or not is_instance_valid(n) or not (n is Node) or (n as Node).get("pvp_team") == null \
			or (n as Node).get("slot") == null or (n as Node).get("hero_id") == null:
		return 0
	return int((n as Node).get("slot"))


## Tick de l'hôte à l'heure locale `ms` vu de l'invité : horloge des instantanés (en retard du trajet descendant)
## avancée de la moitié de l'aller-retour mesuré.
func _host_tick_at(ms: int) -> float:
	var world: RefCounted = session.get("_world")
	if world == null:
		return 0.0
	var clock: RefCounted = world.get("clock")
	return float(clock.call("server_tick", ms)) + float(session.get("my_rtt_ms")) * 0.5 / TICK_MS


func _on_damage(packet: RefCounted, target: Object) -> void:
	if _run_ms < 0 or _done:
		return
	var victim := _hero_slot(target)
	if victim == 0:
		return
	if _role() == "host":
		var src := packet.get("source") as Node
		var attacker := _hero_slot(src)
		if attacker > 0 and attacker != victim and str(src.get("pvp_team")) != str((target as Node).get("pvp_team")):
			_host_hits.append(_host_hit(attacker, victim, src, target as Node3D))
		return
	var now := Time.get_ticks_msec()
	var my_slot := int(session.get("my_slot"))
	var from := int(packet.get("attacker_slot"))
	if from == my_slot and victim != my_slot:
		_pending_confirms.append([victim, now])
		for i in _open_hits.size():   # affichage local : la confirmation solde le plus ancien coup prédit sur cette victime
			if int(_open_hits[i][0]) == victim:
				_open_hits.remove_at(i)
				break
	elif victim == my_slot and from > 0 and from != my_slot:
		_pending_taken.append([from, _host_tick_at(now)])


## Hôte : fiche d'un coup héros → héros appliqué à ce tick. Si le coup a été rembobiné (`PvpRewind.trace`), position de la
## victime que l'hôte a jugée (passé) ; sinon sa position présente deux fois.
func _host_hit(attacker: int, victim: int, src: Node, target: Node3D) -> Array:
	var tick := int((session.get("match_server") as Node).get("tick"))
	var frame: Variant = src.get("net_input_tick")
	var guest_driven: bool = ((session.get("registry") as RefCounted).call("guest_slots") as Array).has(attacker)
	var now := target.global_position
	var past := now
	var rewound := 0
	var rw: RefCounted = session.get("pvp_rewind")
	var trace: Variant = rw.get("trace") if rw != null else null
	if trace is Array:
		for i in range((trace as Array).size() - 1, -1, -1):
			var e: Dictionary = trace[i]
			if int(e["tick"]) != tick:
				break
			if int(e["attacker"]) == attacker and int(e["victim"]) == victim:
				past = e["past"]
				now = e["current"]
				rewound = 1
				break
		if (trace as Array).size() > 512:
			(trace as Array).clear()
	return [attacker, victim, tick, int(frame) if frame is int and guest_driven else -1, past.x, past.z, now.x, now.z, rewound]


func _on_predicted(packet: RefCounted, target: Object) -> void:
	if _run_ms < 0 or _done or _role() != "guest":
		return
	var hero: Node = session.get("_local_hero")
	var victim := _hero_slot(target)
	if victim == 0 or not is_instance_valid(hero) or packet.get("source") != hero \
			or str((target as Node).get("pvp_team")) == str(hero.get("pvp_team")) or bool((target as Node).get("_dead")):
		return
	var now := Time.get_ticks_msec()
	# un coup a plusieurs ticks actifs : seul le premier contact sur cette victime compte pour ce coup
	if int(hero.get("_sim_tick")) - int(_last_predicted.get(victim, -1000000)) <= ID_SLACK:
		return
	_last_predicted[victim] = int(hero.get("_sim_tick"))
	_predicted += 1
	var seen := (target as Node3D).global_position   # où l'invité VOIT la victime (réplique interpolée)
	_open_hits.append([victim, now, int(hero.get("_sim_tick"))])
	_pending_hits.append([victim, int(hero.get("_sim_tick")), _host_tick_at(now), now, seen.x, seen.z])


func _guest_report(now: int, final: bool) -> void:
	while not _open_hits.is_empty() and now - int(_open_hits[0][1]) > GHOST_MS:
		_open_hits.pop_front()
		_ghosts += 1
	if not final and now - _report_ms < REPORT_MS:
		return
	_report_ms = now
	if not final and _pending_hits.is_empty() and _pending_taken.is_empty() and _pending_confirms.is_empty():
		return
	var args := {"hits": _pending_hits.slice(0, REPORT_MAX), "taken": _pending_taken.slice(0, REPORT_MAX),
		"confirms": _pending_confirms.slice(0, REPORT_MAX)}
	_pending_hits = _pending_hits.slice(REPORT_MAX)
	_pending_taken = _pending_taken.slice(REPORT_MAX)
	_pending_confirms = _pending_confirms.slice(REPORT_MAX)
	if final:
		args["final"] = _guest_summary()
	session.call("send_request", "pvp_probe", args)


func _on_rtt(slot: int, rtt_ms: float) -> void:
	if _run_ms < 0:
		return
	if not _rtt.has(slot):
		_rtt[slot] = []
	(_rtt[slot] as Array).append(rtt_ms)
	var rw: RefCounted = session.get("pvp_rewind")
	if rw != null and slot > 0:   # recul appliqué à cet invité (le dernier relevé : il part avant la fin de la mesure de l'hôte)
		_rewind_ticks[slot] = int((rw.get("rewind_ticks") as Dictionary).get(slot, _rewind_ticks.get(slot, 0)))


func _on_stats(st: Dictionary) -> void:
	if _run_ms < 0:
		return
	_seconds.append(st.duplicate(true))
	var peer: Variant = session.get("_peer")
	if peer is ENetMultiplayerPeer and (peer as ENetMultiplayerPeer).host != null:
		var h := (peer as ENetMultiplayerPeer).host
		_packets["in"] = int(_packets["in"]) + int(h.pop_statistic(ENetConnection.HOST_TOTAL_RECEIVED_PACKETS))
		_packets["out"] = int(_packets["out"]) + int(h.pop_statistic(ENetConnection.HOST_TOTAL_SENT_PACKETS))
		_packets["in_bytes"] = int(_packets["in_bytes"]) + int(st.get("down_Bps", 0))
		_packets["out_bytes"] = int(_packets["out_bytes"]) + int(st.get("up_Bps", 0))


# --- Calculs -------------------------------------------------------------------------------------------------------

## Centile `p` (0 à 1) de `values` (interpolation linéaire) ; 0 si vide. Pure.
static func percentile(values: Array, p: float) -> float:
	if values.is_empty():
		return 0.0
	var s := values.duplicate()
	s.sort()
	var x := clampf(p, 0.0, 1.0) * float(s.size() - 1)
	var lo := int(floor(x))
	var hi := mini(lo + 1, s.size() - 1)
	return lerpf(float(s[lo]), float(s[hi]), x - float(lo))


## Gigue : moyenne des écarts absolus entre deux mesures de suite. Pure.
static func jitter(values: Array) -> float:
	if values.size() < 2:
		return 0.0
	var sum := 0.0
	for i in range(1, values.size()):
		sum += absf(float(values[i]) - float(values[i - 1]))
	return sum / float(values.size() - 1)


static func spread(values: Array) -> Dictionary:
	return {"n": values.size(), "median": snappedf(percentile(values, 0.5), 0.1), "p95": snappedf(percentile(values, 0.95), 0.1),
		"p99": snappedf(percentile(values, 0.99), 0.1), "jitter": snappedf(jitter(values), 0.1)}


func _mean(key: String) -> float:
	var sum := 0.0
	var n := 0
	for st: Dictionary in _seconds:
		if st.has(key):
			sum += float(st[key])
			n += 1
	return sum / float(n) if n > 0 else 0.0


func _max(key: String) -> float:
	var best := 0.0
	for st: Dictionary in _seconds:
		best = maxf(best, float(st.get(key, 0.0)))
	return best


## Hôte : secondes passées au débit de repli des instantanés (`snapshot_hz` sous sa valeur normale).
func _fallback_seconds() -> int:
	var normal := int((session.get("config") as Dictionary).get("snapshot_hz", 20))
	var n := 0
	for st: Dictionary in _seconds:
		if st.has("snapshot_hz") and int(st["snapshot_hz"]) < normal:
			n += 1
	return n


func _traffic() -> Dictionary:
	return {"up_kBps": snappedf(_mean("up_Bps") / 1000.0, 0.01), "down_kBps": snappedf(_mean("down_Bps") / 1000.0, 0.01),
		"packet_out_bytes": snappedf(float(_packets["out_bytes"]) / maxf(float(_packets["out"]), 1.0), 0.1),
		"packet_in_bytes": snappedf(float(_packets["in_bytes"]) / maxf(float(_packets["in"]), 1.0), 0.1),
		"packets_out_per_s": snappedf(float(_packets["out"]) / maxf(float(_seconds.size()), 1.0), 0.1),
		"packets_in_per_s": snappedf(float(_packets["in"]) / maxf(float(_seconds.size()), 1.0), 0.1),
		"snapshot_bytes": snappedf(_mean("snap_bytes"), 0.1), "snapshots_per_s": snappedf(_mean("snaps_per_s"), 0.1),
		"enet_rtt_ms": snappedf(_mean("rtt_ms"), 0.1), "enet_loss": snappedf(_mean("loss"), 0.0001),
		"enet_loss_max": snappedf(_max("loss"), 0.0001), "fallback_seconds": _fallback_seconds()}


func _guest_summary() -> Dictionary:
	var last: Dictionary = _seconds[-1] if not _seconds.is_empty() else {}
	var out := _traffic()
	out.merge({"slot": int(session.get("my_slot")), "predicted_hits": _predicted, "ghost_hits": _ghosts,
		"rtt_ms": spread(_rtt.get(0, [])), "sim_lost": int(last.get("sim_lost", 0)),
		"pred": last.get("pred", {}), "hash_diff": int(last.get("hash_diff", 0)), "seconds": _seconds.size()})
	var world: RefCounted = session.get("_world")
	var wc: Dictionary = world.get("counters") if world != null else {}
	out["interp_stalls"] = int(wc.get("interp_stalls", 0))
	out["interp_stall_ms"] = snappedf(float(wc.get("interp_stall_ticks", 0)) * TICK_MS, 0.1)
	out["interp_delay_ms"] = snappedf(float(world.get("delay_ticks")) * TICK_MS, 0.1) if world != null else 0.0
	return out


## Apparie par identifiant les coups prédits d'un invité (`Sink.hits`) et les coups appliqués par l'hôte (`_host_hits`)
## du même attaquant `slot` : même victime et même trame d'invité, à ID_SLACK ticks près, la plus proche d'abord. Aucune
## fenêtre de temps : un coup appliqué tard reste apparié, et son délai compte.
## Renvoie {"pairs": [[indice prédit, indice appliqué]…] dans l'ordre des coups appliqués, "unmatched": coups prédits
## jamais appliqués (refusés par l'hôte : garde, esquive, Brèche fermée, cible hors du coup), "unpredicted": coups
## appliqués que l'invité n'avait pas prédits}. Pure.
static func pair_by_id(slot: int, predicted: Array, applied: Array) -> Dictionary:
	var used := {}
	var pairs: Array = []
	var unpredicted := 0
	for i in applied.size():
		var h: Array = applied[i]
		if int(h[0]) != slot or int(h[3]) < 0:
			continue
		var best := -1
		var best_gap := ID_SLACK + 1
		for j in predicted.size():
			var g: Array = predicted[j]
			var gap := absi(int(g[1]) - int(h[3]))
			if not used.has(j) and int(g[0]) == int(h[1]) and gap < best_gap:
				best = j
				best_gap = gap
		if best < 0:
			unpredicted += 1
		else:
			used[best] = true
			pairs.append([best, i])
	return {"pairs": pairs, "unmatched": predicted.size() - used.size(), "unpredicted": unpredicted}


## Mesures des coups appariés de l'invité `slot` (`pair_by_id`) : délais « porté chez l'invité → appliqué chez l'hôte »
## (ms, horloge de l'invité ramenée à celle de l'hôte ; un délai négatif ne peut venir que de cette conversion : compté
## dans "negative" et gardé tel quel), allers-retours « porté → confirmation revenue » (ms, deux heures de l'invité,
## la k-ième confirmation revenue = le k-ième coup appliqué), et justesse du rembobinage (cm) : écart entre la position
## où l'invité VOYAIT la victime et celle que l'hôte a jugée ("aim_error_cm"), le même écart sans rembobinage
## ("aim_error_present_cm"), et le chemin fait par la victime entre le passé jugé et le présent ("victim_moved_cm" :
## « touchée alors que déjà partie »). Pure.
static func hit_metrics(slot: int, predicted: Array, applied: Array, confirms: Array) -> Dictionary:
	var paired := pair_by_id(slot, predicted, applied)
	var out := {"delays": [], "negative": 0, "round_trips": [], "round_trips_rejected": 0, "aim_error_cm": [],
		"aim_error_present_cm": [], "victim_moved_cm": [], "unmatched": int(paired["unmatched"]),
		"unpredicted": int(paired["unpredicted"])}
	# confirmations revenues, dans l'ordre des coups appliqués de cet attaquant (prédits ou non)
	var order := {}
	var k := 0
	for i in applied.size():
		if int(applied[i][0]) == slot:
			order[i] = k
			k += 1
	for pair: Array in paired["pairs"]:
		var g: Array = predicted[int(pair[0])]
		var h: Array = applied[int(pair[1])]
		var d := (float(h[2]) - float(g[2])) * TICK_MS
		(out["delays"] as Array).append(d)
		if d < 0.0:
			out["negative"] = int(out["negative"]) + 1
		var seen := Vector2(float(g[4]), float(g[5]))
		(out["aim_error_cm"] as Array).append(seen.distance_to(Vector2(float(h[4]), float(h[5]))) * 100.0)
		(out["aim_error_present_cm"] as Array).append(seen.distance_to(Vector2(float(h[6]), float(h[7]))) * 100.0)
		(out["victim_moved_cm"] as Array).append(Vector2(float(h[4]), float(h[5])).distance_to(Vector2(float(h[6]), float(h[7]))) * 100.0)
		var c := int(order[int(pair[1])])
		if c < confirms.size() and int(confirms[c][0]) == int(h[1]):
			var rt := float(confirms[c][1]) - float(g[3])
			if rt >= 0.0:
				(out["round_trips"] as Array).append(rt)
				continue
		out["round_trips_rejected"] = int(out["round_trips_rejected"]) + 1
	return out


## Délais (ms) entre les coups appliqués par l'hôte sur le héros de l'invité `slot` et leur arrivée chez lui
## [attaquant, tick estimé] : le k-ième coup vu = le k-ième coup appliqué de cet attaquant sur lui (canal fiable et
## ordonné), sans fenêtre de temps. Renvoie {"delays": Array, "negative": int}. Pure.
static func pair_taken(slot: int, seen: Array, applied: Array) -> Dictionary:
	var delays: Array = []
	var negative := 0
	var cursor := {}
	for g: Array in seen:
		var from := int(g[0])
		for i in range(int(cursor.get(from, 0)), applied.size()):
			var h: Array = applied[i]
			if int(h[1]) == slot and int(h[0]) == from:
				cursor[from] = i + 1
				var d := (float(g[1]) - float(h[2])) * TICK_MS
				delays.append(d)
				if d < 0.0:
					negative += 1
				break
	return {"delays": delays, "negative": negative}


func _finish() -> void:
	if _done:
		return
	_done = true
	var report := {"role": _role(), "date": Time.get_datetime_string_from_system(), "seconds": _seconds.size(),
		"ended_early": _ended_early, "lag_ms": int(opts["lag"]), "loss": float(opts["loss"]),
		"pvp_rewind_max_ms": int((session.get("config") as Dictionary).get("pvp_rewind_max_ms", 0)),
		"pvp_interp_delay_ms": int((session.get("config") as Dictionary).get("pvp_interp_delay_ms", 0)),
		"no_fallback": bool(opts["no_fallback"])}
	var lines: Array[String] = []
	if _role() == "host":
		report["host"] = _traffic()
		var rewind: RefCounted = session.get("pvp_rewind")
		report["rewind"] = (rewind.get("counters") as Dictionary).duplicate() if rewind != null else {}
		report["rewind_ticks"] = _rewind_ticks.duplicate()
		report["hero_hits_applied"] = _host_hits.size()
		var clients := {}
		var all_rtt: Array = []
		var all := {"delays": [], "taken": [], "round_trips": [], "aim_error_cm": [], "aim_error_present_cm": [], "victim_moved_cm": []}
		for slot: int in _rtt:
			var m := hit_metrics(slot, sink.hits.get(slot, []), _host_hits, sink.confirms.get(slot, []))
			var taken := pair_taken(slot, sink.taken.get(slot, []), _host_hits)
			all_rtt.append_array(_rtt[slot])
			(all["taken"] as Array).append_array(taken["delays"])
			for key: String in ["delays", "round_trips", "aim_error_cm", "aim_error_present_cm", "victim_moved_cm"]:
				(all[key] as Array).append_array(m[key])
			clients[str(slot)] = {"rtt_ms": spread(_rtt[slot]), "hit_to_victim_ms": spread(m["delays"]),
				"hit_delays_negative": int(m["negative"]), "hits_predicted": (sink.hits.get(slot, []) as Array).size(),
				"hits_refused_by_host": int(m["unmatched"]), "hits_not_predicted": int(m["unpredicted"]),
				"round_trip_ms": spread(m["round_trips"]), "round_trips_rejected": int(m["round_trips_rejected"]),
				"aim_error_cm": spread(m["aim_error_cm"]), "aim_error_present_cm": spread(m["aim_error_present_cm"]),
				"victim_moved_cm": spread(m["victim_moved_cm"]),
				"host_hit_to_guest_ms": spread(taken["delays"]), "host_hit_delays_negative": int(taken["negative"]),
				"rewind_ms": snappedf(float((report["rewind_ticks"] as Dictionary).get(slot, 0)) * TICK_MS, 0.1),
				"rewind_cap_from_rtt_ms": snappedf(PvpRewind.cap_rtt_ms(session.get("config"), int(session.get("snapshot_hz"))), 0.1),
				"guest": sink.finals.get(slot, {})}
		report["clients"] = clients
		report["rtt_ms"] = spread(all_rtt)
		report["hit_to_victim_ms"] = spread(all["delays"])
		report["host_hit_to_guest_ms"] = spread(all["taken"])
		report["round_trip_ms"] = spread(all["round_trips"])
		report["aim_error_cm"] = spread(all["aim_error_cm"])
		report["aim_error_present_cm"] = spread(all["aim_error_present_cm"])
		report["victim_moved_cm"] = spread(all["victim_moved_cm"])
		lines = _host_lines(report)
	else:
		_guest_report(Time.get_ticks_msec(), true)
		report["guest"] = _guest_summary()
		lines = ["MESUREPVP invite emplacement %d : RTT mediane %.1f ms, coups predits %d, sans confirmation %d, arrets d'interpolation %d"
			% [int(session.get("my_slot")), float(report["guest"]["rtt_ms"]["median"]), _predicted, _ghosts,
			int(report["guest"]["interp_stalls"])]]
	for l in lines:
		print(l)
	var out := str(opts["out"])
	if out != "":
		DirAccess.make_dir_recursive_absolute(out.get_base_dir())
		var f := FileAccess.open(out + ".json", FileAccess.WRITE)
		if f != null:
			f.store_string(JSON.stringify(report, "\t"))
			f.close()
		var t := FileAccess.open(out + ".txt", FileAccess.WRITE)
		if t != null:
			t.store_string("\n".join(lines) + "\n")
			t.close()
	print("MESUREPVP fin role=%s code=0" % _role())
	# L'invité laisse partir son dernier relevé avant de fermer ; l'hôte ferme tout de suite
	await get_tree().create_timer(1.0 if _role() == "guest" else 0.1).timeout
	session.call("leave", true)
	get_tree().quit(0)


func _host_lines(r: Dictionary) -> Array[String]:
	var out: Array[String] = []
	out.append("MESUREPVP profil : +%d ms injectes par poste, perte %.1f %%, rembobinage max %d ms, interpolation PvP %d ms, %d s%s"
		% [int(r["lag_ms"]), float(r["loss"]) * 100.0, int(r["pvp_rewind_max_ms"]), int(r["pvp_interp_delay_ms"]), int(r["seconds"]),
		(" (arret : %s)" % str(r["ended_early"])) if str(r["ended_early"]) != "" else ""])
	var rtt: Dictionary = r["rtt_ms"]
	out.append("MESUREPVP RTT (application) : mediane %.1f ms, p95 %.1f, p99 %.1f, gigue %.1f, n=%d"
		% [float(rtt["median"]), float(rtt["p95"]), float(rtt["p99"]), float(rtt["jitter"]), int(rtt["n"])])
	var hit: Dictionary = r["hit_to_victim_ms"]
	out.append("MESUREPVP coup porte (invite) -> applique chez la victime (hote) : mediane %.1f ms, p95 %.1f, p99 %.1f, n=%d"
		% [float(hit["median"]), float(hit["p95"]), float(hit["p99"]), int(hit["n"])])
	var back: Dictionary = r["host_hit_to_guest_ms"]
	out.append("MESUREPVP coup applique (hote) -> vu par l'invite touche : mediane %.1f ms, p95 %.1f, p99 %.1f, n=%d"
		% [float(back["median"]), float(back["p95"]), float(back["p99"]), int(back["n"])])
	var rt: Dictionary = r["round_trip_ms"]
	out.append("MESUREPVP coup porte -> confirmation revenue chez l'attaquant : mediane %.1f ms, p95 %.1f, p99 %.1f, n=%d"
		% [float(rt["median"]), float(rt["p95"]), float(rt["p99"]), int(rt["n"])])
	out.append("MESUREPVP justesse du rembobinage (cm, vu par l'invite / juge par l'hote) : mediane %.1f, p95 %.1f ; sans rembobinage : mediane %.1f, p95 %.1f ; victime deja partie de : mediane %.1f, p95 %.1f (n=%d)"
		% [float(r["aim_error_cm"]["median"]), float(r["aim_error_cm"]["p95"]), float(r["aim_error_present_cm"]["median"]),
		float(r["aim_error_present_cm"]["p95"]), float(r["victim_moved_cm"]["median"]), float(r["victim_moved_cm"]["p95"]),
		int(r["aim_error_cm"]["n"])])
	var host: Dictionary = r["host"]
	out.append("MESUREPVP hote : montant %.2f ko/s, descendant %.2f ko/s, paquet envoye %.0f o, recu %.0f o, instantane %.0f o, %.1f instantanes/s, %d s au debit de repli, perte ENet moyenne %.1f %% (max %.1f %%)"
		% [float(host["up_kBps"]), float(host["down_kBps"]), float(host["packet_out_bytes"]), float(host["packet_in_bytes"]),
		float(host["snapshot_bytes"]), float(host["snapshots_per_s"]), int(host["fallback_seconds"]),
		float(host["enet_loss"]) * 100.0, float(host["enet_loss_max"]) * 100.0])
	out.append("MESUREPVP rembobinage : %s, coups heros -> heros appliques %d" % [JSON.stringify(r["rewind"]), int(r["hero_hits_applied"])])
	for slot: String in r["clients"]:
		var c: Dictionary = r["clients"][slot]
		var g: Dictionary = c["guest"]
		var pred: Dictionary = g.get("pred", {})
		out.append("MESUREPVP invite %s : RTT mediane %.1f / p95 %.1f / p99 %.1f, rembobinage %.0f ms (plafond atteint des %.0f ms d'aller-retour), montant %.2f ko/s, descendant %.2f ko/s"
			% [slot, float(c["rtt_ms"]["median"]), float(c["rtt_ms"]["p95"]), float(c["rtt_ms"]["p99"]), float(c["rewind_ms"]),
			float(c["rewind_cap_from_rtt_ms"]), float(g.get("up_kBps", 0.0)), float(g.get("down_kBps", 0.0))])
		out.append("MESUREPVP invite %s : coups predits %d, refuses par l'hote %d, appliques sans prediction %d, delais negatifs %d + %d, allers-retours ecartes %d, pertes simulees %d"
			% [slot, int(c["hits_predicted"]), int(c["hits_refused_by_host"]), int(c["hits_not_predicted"]),
			int(c["hit_delays_negative"]), int(c["host_hit_delays_negative"]), int(c["round_trips_rejected"]), int(g.get("sim_lost", 0))])
		out.append("MESUREPVP invite %s : interpolation %.0f ms, arrets d'interpolation %d (%.0f ms en tout)"
			% [slot, float(g.get("interp_delay_ms", 0.0)), int(g.get("interp_stalls", 0)), float(g.get("interp_stall_ms", 0.0))])
		out.append("MESUREPVP invite %s : prediction rejouee %d fois, lissee %d, recalee %d, ecart moyen %.2f cm, max %.2f cm"
			% [slot, int(pred.get("replays", 0)), int(pred.get("smooth", 0)), int(pred.get("snaps", 0)),
			float(pred.get("err_mean_cm", 0.0)), float(pred.get("err_max_cm", 0.0))])
	return out
