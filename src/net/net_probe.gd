extends Node
## Sonde du harnais réseau (plan multijoueur E10b-E10c ; `tools/net/run_two.sh`, `run_bots.sh`) : écrit sur la sortie
## standard des lignes « NETPROBE … » que le harnais compare entre l'hôte et les invités, puis quitte le jeu.
## Builds de debug seulement (créée par `net_launch.gd` avec `--quit-after=S`) ; aucun effet sur la partie.
##   NETPROBE accepted slot=2                       invité accepté
##   NETPROBE refused code=data_version guest=27 host=29
##   NETPROBE running role=guest                    la partie a démarré
##   NETPROBE roster 1:fantassin,2:breche           héros présents dans l'arène de ce poste
##   NETPROBE pos tick=240 1:0.00,0.10,3.00 2:…     état des héros envoyé (hôte) ou appliqué (invité), toutes les secondes
##   NETPROBE result role=host code=0 reason=done … dernière ligne (code de sortie du processus)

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

var session: Node
var quit_after := 10.0
var _boot_ms := 0
var _running_ms := -1
var _done := false


## Pose la sonde à la racine (différé) et l'abonne aux signaux de `s`.
static func attach(s: Node, seconds: float) -> Node:
	var probe: Node = (load("res://src/net/net_probe.gd") as GDScript).new()
	probe.name = "NetProbe"
	probe.set("session", s)
	probe.set("quit_after", seconds)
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
	session.connect("state_changed", func(st: int) -> void:
		if st == NetSession.State.OFFLINE and _running_ms >= 0 and not _done:
			_finish(CLOSED, "session_closed"))


func _on_running() -> void:
	_running_ms = Time.get_ticks_msec()
	_say("running role=%s" % str(session.get("role")))
	_say("roster %s" % ",".join(session.call("hero_roster")))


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
		return
	var limit := quit_after + (HOST_EXTRA_S if str(session.get("role")) == "host" else 0.0)
	if now - _running_ms >= int(limit * 1000.0):
		_finish(OK_CODE, "done")


func _finish(code: int, reason: String) -> void:
	if _done:
		return
	_done = true
	_say("result role=%s code=%d reason=%s counters=%s" % [str(session.get("role")), code, reason,
		JSON.stringify(session.get("counters"))])
	get_tree().quit(code)


func _say(text: String) -> void:
	print("NETPROBE ", text)
