extends Node
## Sonde du harnais réseau (plan multijoueur E10b-E10c ; `tools/net/run_two.sh`, `run_bots.sh`) : écrit sur la sortie
## standard des lignes « NETPROBE … » que le harnais compare entre l'hôte et les invités, puis quitte le jeu.
## Builds de debug seulement (créée par `net_launch.gd` avec `--quit-after=S`) ; aucun effet sur la partie.
##   NETPROBE accepted slot=2                       invité accepté
##   NETPROBE refused code=data_version guest=27 host=29
##   NETPROBE running role=guest                    la partie a démarré
##   NETPROBE roster 1:fantassin,2:breche           héros présents dans l'arène de ce poste
##   NETPROBE scene res://src/levels/radome/…       scène de partie chargée par ce poste (carte de l'hôte, `--map`)
##   NETPROBE pos tick=240 1:0.00,0.10,3.00 2:…     état des héros envoyé (hôte) ou appliqué (invité), toutes les secondes
##   NETPROBE stats {…}                             mesures de la seconde (débits, instantanés, empreintes)
##   NETPROBE result role=host code=0 reason=done … dernière ligne (code de sortie du processus)
## `--net-stress=N` (hôte) : garde N ennemis de charge vivants (Faucheurs et Tireurs, sans dégâts) pour mesurer le débit
## à pleine charge ; avec `--net-boss=<id>`, un boss vient en plus.
## `--net-replay=S` (« Rejouer ensemble ») : S s après le départ, l'hôte perd la partie ; chaque poste appuie sur
## « Rejouer » de son écran de fin (accueil, salon rouvert), l'invité se remet prêt, l'hôte relance ; la seconde partie
## dure ensuite `quit_after` s.
##   NETPROBE replay lobby role=guest / replay pressed / replay ready / replay start / round n=2

const NetSession := preload("res://src/net/net_session.gd")

## Codes de sortie.
const OK_CODE := 0
const STARTUP_TIMEOUT := 2
const REFUSED := 3
const FAILED := 4
const CLOSED := 5
## Délai pour que la partie démarre (connexion, chargements), en secondes.
const STARTUP_LIMIT_S := 90.0
## L'hôte reste un peu plus longtemps que ses invités (ils quittent d'abord : pas de faux « hôte parti »).
const HOST_EXTRA_S := 3.0

## Délai avant le boss de `--net-boss` (ms après le départ de la partie).
const BOSS_AFTER_MS := 3000

var session: Node
var quit_after := 10.0
## Ennemis de charge gardés vivants chez l'hôte (0 : aucun).
var stress := 0
## Harnais : boss à faire venir chez l'hôte (`--net-boss=<id>`), 3 s après le départ ; "" : aucun.
var boss_id := ""
var _boss_done := false
## Invité (E26) : coupure simulée `cut_at` s après le départ, pendant `cut_for` s (0 : aucune).
var cut_at := 0.0
var cut_for := 0.0
var _cut_done := false
var _stress_ms := 0
var _boot_ms := 0
var _running_ms := -1
var _done := false
## « Rejouer ensemble » (`--net-replay=S`) : délai avant la fin de la première partie (0 : aucun), manche en cours,
## instant où appuyer sur « Rejouer » (−1 hors retour au salon) et étapes déjà faites.
var replay_after := 0.0
var _round := 0
var _replay_ms := -1
var _replay_steps := {}


## Pose la sonde à la racine (différé) et l'abonne aux signaux de `s`.
static func attach(s: Node, seconds: float, stress_enemies := 0) -> Node:
	var probe: Node = (load("res://src/net/net_probe.gd") as GDScript).new()
	probe.name = "NetProbe"
	probe.set("session", s)
	probe.set("quit_after", seconds)
	probe.set("stress", stress_enemies)
	s.get_tree().root.add_child.call_deferred(probe)
	return probe


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	_boot_ms = Time.get_ticks_msec()
	session.connect("accepted", func(slot: int) -> void: _say("accepted slot=%d" % slot))
	session.connect("refused", func(code: String, guest: String, host: String) -> void:
		_say("refused code=%s guest=%s host=%s" % [code, guest, host])
		_finish(REFUSED, "refused_" + code))
	session.connect("failed", func(code: String) -> void:
		_say("failed code=%s" % code)
		_finish(FAILED, "failed_" + code))
	session.connect("peer_joined", func(slot: int) -> void: _say("peer_joined slot=%d" % slot))
	session.connect("peer_left", func(slot: int, reason: String) -> void: _say("peer_left slot=%d reason=%s" % [slot, reason]))
	session.connect("peer_refused", func(_id: int, code: String) -> void: _say("peer_refused code=%s" % code))
	session.connect("match_running", _on_running)
	session.connect("hero_state_sent", _on_state)
	session.connect("hero_state_applied", _on_state)
	session.connect("stats_updated", func(st: Dictionary) -> void: _say("stats " + JSON.stringify(st)))
	session.connect("reconnect_changed", func(active: bool) -> void: _say("reconnect active=%s" % str(active).to_lower()))
	session.connect("state_changed", func(st: int) -> void:
		if st == NetSession.State.OFFLINE and _running_ms >= 0 and not _done:
			_finish(CLOSED, "session_closed")
		elif (st == NetSession.State.HOSTING or st == NetSession.State.LOBBY) and _running_ms >= 0 and not _done:
			if replay_after > 0.0 and _round == 1:
				_say("replay lobby role=%s" % str(session.get("role")))
				_running_ms = -1
				_boot_ms = Time.get_ticks_msec()   # délai de démarrage de la seconde partie
				_replay_ms = _boot_ms + REPLAY_PRESS_MS
			else:
				_finish(CLOSED, "back_in_lobby"))   # partie finie, session gardée (« Rejouer ensemble »)


func _on_running() -> void:
	_running_ms = Time.get_ticks_msec()
	_round += 1
	_replay_ms = -1
	if _round > 1:
		_say("round n=%d" % _round)
	_say("running role=%s" % str(session.get("role")))
	_say("roster %s" % ",".join(session.call("hero_roster")))
	var scene := get_tree().current_scene
	_say("scene %s" % (scene.scene_file_path if scene != null else ""))


func _on_state(tick: int, heroes: Array) -> void:
	if tick % 60 != 0:
		return
	var parts: Array[String] = []
	var sorted := heroes.duplicate()
	sorted.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return int(a["slot"]) < int(b["slot"]))
	for h: Dictionary in sorted:
		var p: Vector3 = h["pos"]
		parts.append("%d:%.2f,%.2f,%.2f" % [int(h["slot"]), p.x, p.y, p.z])
	_say("pos tick=%d %s" % [tick, " ".join(parts)])


func _process(_delta: float) -> void:
	if _done:
		return
	var now := Time.get_ticks_msec()
	if _running_ms < 0:
		if now - _boot_ms > int(STARTUP_LIMIT_S * 1000.0):
			_finish(STARTUP_TIMEOUT, "startup_timeout")
		elif _replay_ms >= 0:
			_drive_replay(now)
		return
	if replay_after > 0.0 and _round == 1 and str(session.get("role")) == "host" \
			and now - _running_ms >= int(replay_after * 1000.0) and not _replay_steps.has("lost"):
		_replay_steps["lost"] = true
		var server := get_tree().current_scene.get_node_or_null("MatchServer") if get_tree().current_scene else null
		if server != null:
			_say("replay end round=1")
			server.call("lose", "replay_test")
		return
	if boss_id != "" and not _boss_done and str(session.get("role")) == "host" and now - _running_ms >= BOSS_AFTER_MS:
		_boss_done = true
		var wm := get_tree().current_scene.get_node_or_null("WaveManager") if get_tree().current_scene else null
		if wm != null:
			wm.call("_spawn_boss", boss_id, 1.0, 0.0)   # sans dégâts : on regarde les télégraphes, on ne meurt pas
			_say("boss %s" % boss_id)
	if cut_for > 0.0 and not _cut_done and str(session.get("role")) == "guest" and now - _running_ms >= int(cut_at * 1000.0):
		_cut_done = true
		_say("cut for=%.1f" % cut_for)
		session.call("simulate_cut", cut_for)
	if stress > 0 and str(session.get("role")) == "host" and now - _stress_ms >= 1000:
		_stress_ms = now
		_top_up_enemies()
	if replay_after > 0.0 and _round == 1:
		return   # « Rejouer ensemble » : la première partie finit par la défaite de l'hôte, pas par le délai
	var limit := quit_after + (HOST_EXTRA_S if str(session.get("role")) == "host" else 0.0)
	if now - _running_ms >= int(limit * 1000.0):
		_finish(OK_CODE, "done")


## Délai entre le retour au salon et l'appui sur « Rejouer » de l'écran de fin (verrou de l'écran : 2,5 s au plus).
const REPLAY_PRESS_MS := 3000


## « Rejouer ensemble » (`--net-replay`) : comme un joueur, appuie sur « Rejouer » de l'écran de fin, puis, au salon
## rouvert à l'accueil, se remet prêt (invité) ou relance quand tout le monde l'est (hôte).
func _drive_replay(now: int) -> void:
	var scene := get_tree().current_scene
	var role := str(session.get("role"))
	if scene == null or scene.scene_file_path != NetSession.MENU:
		var hud := scene.get_node_or_null("HUD") if scene != null else null
		if now >= _replay_ms and hud != null and hud.has_method("_replay") and not _replay_steps.has("pressed"):
			_replay_steps["pressed"] = true
			_say("replay pressed role=%s" % role)
			hud.call("_replay")
		return
	if not bool(session.call("is_in_lobby")):
		return
	if role == "guest" and not _replay_steps.has("ready"):
		_replay_steps["ready"] = true
		_say("replay ready")
		session.call("set_ready", true)
	elif role == "host" and not _replay_steps.has("start") and bool(session.call("all_guests_ready")) \
			and (session.call("lobby_players") as Array).size() >= 2:
		_replay_steps["start"] = true
		var opts: Dictionary = session.get("lobby_options")
		_say("replay start")
		session.call("start_match", str(opts["mode"]), str(opts["difficulty"]))


## Harnais : garde `stress` ennemis vivants dans l'arène de l'hôte (Faucheurs sans dégâts, en anneau).
func _top_up_enemies() -> void:
	var arena := get_tree().current_scene
	if arena == null or arena.get_node_or_null("MatchServer") == null:
		return
	var alive := get_tree().get_nodes_in_group("enemy").size()
	# Un Tireur sur trois (orbes : événements fiables en plus), le reste en Faucheurs
	var scenes: Array[PackedScene] = [load("res://src/gameplay/enemies/enemy.tscn"), load("res://src/gameplay/enemies/enemy.tscn"),
		load("res://src/gameplay/enemies/enemy_ranged.tscn")]
	var wm := arena.get_node_or_null("WaveManager")
	for i in range(alive, stress):
		var e := scenes[i % scenes.size()].instantiate() as Node3D
		var a := TAU * float(i) / float(maxi(stress, 1))
		e.position = Vector3(cos(a) * 14.0, 0.5, sin(a) * 14.0)
		# Comme un ennemi de vague : enfant du directeur, sa mort compte (éliminations, gemmes, butin)
		(wm if wm != null else arena).add_child(e)
		if wm != null and wm.has_method("_on_enemy_died"):
			e.connect("died", Callable(wm, "_on_enemy_died"))
		e.set("damage", 0.0)


func _finish(code: int, reason: String) -> void:
	if _done:
		return
	_done = true
	_say("result role=%s code=%d reason=%s counters=%s stats=%s" % [str(session.get("role")), code, reason,
		JSON.stringify(session.get("counters")), JSON.stringify(session.get("net_stats"))])
	get_tree().quit(code)


func _say(text: String) -> void:
	print("NETPROBE ", text)
