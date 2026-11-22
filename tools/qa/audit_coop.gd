extends SceneTree
## Audit de parties COMPLÈTES en coop locale (2026-11-22, objectif « coop équilibrée, aucun bug ») : la vraie arène,
## N héros (1 à 4) tous joués par le bot déterministe (`bot_driver.gd`, le même qu'en réseau), en mode et difficulté
## donnés, jusqu'à la fin de la partie (victoire, défaite) ou la limite de temps. Relève les erreurs du moteur
## (« SCRIPT ERROR », « ERROR ») et, par joueur : héros, niveau, éliminations, dégâts, morts, réanimations reçues et
## données, objets, or gagné ; pour la partie : vague atteinte, durée, durée du boss. Le bot ne joue pas « bien » :
## l'audit compare des parties à 1, 2, 3 et 4 joueurs du MÊME bot (même graine), et cherche les erreurs.
## Linux : <godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/qa/audit_coop.gd
##   -- <joueurs 1-4> [tranche|complete] [normal|difficile|…] [graine] [secondes de partie au plus, 900]
##      [mutateurs : off (défaut), auto (tirage de la graine) ou liste « a,b »]
##      [invulnerables : héros invulnérables (« hub_mode »), pour aller jusqu'au boss et au-delà avec des bots faibles]
## Dernière ligne : « AUDIT {json} » ; code de sortie 0, ou 1 s'il y a eu une erreur du moteur.

const ARENA := "res://src/levels/arena/arena.tscn"
const BotDriver := preload("res://src/gameplay/player/bot_driver.gd")
const HEROES := ["fantassin", "breche", "severe", "demain_9"]


class Catcher extends Logger:
	var errors: Array[String] = []
	var _mutex := Mutex.new()

	func _log_error(function: String, file: String, line: int, code: String, rationale: String,
			_editor_notify: bool, error_type: int, _script_backtraces: Array[ScriptBacktrace]) -> void:
		if error_type == ERROR_TYPE_WARNING or error_type == ERROR_TYPE_SHADER:
			return
		if file.begins_with("servers/rendering/dummy"):
			return   # rendu factice sans écran (« Parameter "material" is null ») : connu, sans effet sur la partie
		_mutex.lock()
		errors.append("%s (%s:%d %s)" % [rationale if rationale != "" else code, file.get_file(), line, function])
		_mutex.unlock()

	func _log_message(_message: String, _error: bool) -> void:
		pass


var _catcher := Catcher.new()
var _deaths := {}
var _revived := {}
var _rescues := {}
var _boss_from := -1.0
var _boss_to := -1.0


func _initialize() -> void:
	OS.add_logger(_catcher)
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var n := clampi(int(args[0]) if args.size() > 0 else 4, 1, 4)
	var mode := args[1] if args.size() > 1 else "tranche"
	var difficulty := args[2] if args.size() > 2 else "normal"
	var seed_value := int(args[3]) if args.size() > 3 else 20261122
	var limit_s := float(args[4]) if args.size() > 4 else 900.0
	var mutators := args[5] if args.size() > 5 else "off"
	var invulnerable := args.size() > 6 and args[6] == "invulnerables"
	var settings := root.get_node("MatchSettings")
	settings.set("hero", HEROES[0])
	settings.set("mode", mode)
	settings.set("difficulty", difficulty)
	settings.set("seed", seed_value)
	settings.set("mutators", mutators)
	if n >= 2:
		var players: Array = [{"slot": 1, "hero_id": HEROES[0], "is_local": true, "bot": false}]
		for k in range(1, n):
			players.append({"slot": k + 1, "hero_id": HEROES[k], "is_local": false, "bot": true})
		settings.set("players", players)
		settings.set("team_mode", "coop")
	change_scene_to_file(ARENA)
	for i in 10:
		await process_frame
	var server := current_scene.get_node("MatchServer")
	var local := current_scene.get_node("Player")
	BotDriver.attach(local, server, 1)   # le joueur 1 aussi est le bot
	if invulnerable:
		for h: Node in server.call("heroes"):
			h.set("hub_mode", true)
	server.connect("hero_died", func(h: Node3D) -> void:
		var s := int(h.get("slot"))
		_deaths[s] = int(_deaths.get(s, 0)) + 1)
	if server.has_signal("hero_revived"):
		server.connect("hero_revived", func(h: Node3D, rescuer: int) -> void:
			_revived[int(h.get("slot"))] = int(_revived.get(int(h.get("slot")), 0)) + 1
			_rescues[rescuer] = int(_rescues.get(rescuer, 0)) + 1)
	var wm := current_scene.get_node_or_null("WaveManager")
	if wm != null and wm.has_signal("boss_spawned"):
		wm.connect("boss_spawned", func(_b: Node) -> void:
			if _boss_from < 0.0:
				_boss_from = float(server.call("clock")))
	var waves: Array = []
	var last_wave := 0
	while int(server.get("outcome")) == 0 and float(server.call("clock")) < limit_s:
		for i in 60:
			await physics_frame
		var w := int(server.get("run_stats").get("wave"))
		if w != last_wave:
			last_wave = w
			waves.append([w, snappedf(float(server.call("clock")), 0.1)])
		_take_offers(server)
	if _boss_from >= 0.0:
		_boss_to = float(server.call("clock"))
	var players_out: Array = []
	for h: Node in server.call("heroes"):
		var s := int(h.get("slot"))
		var st: Dictionary = server.call("player_stats", s)
		var earned: Dictionary = (server.call("wallet", s).snapshot() as Dictionary).get("earned", {})
		players_out.append({"slot": s, "hero": str(h.get("hero_id")), "level": int(h.get("level")),
			"kills": int(st["kills"]), "damage": int(st["damage"]), "deaths": int(_deaths.get(s, 0)),
			"revived": int(_revived.get(s, 0)), "rescues": int(_rescues.get(s, 0)),
			"items": (h.get("picked_items") as Array).size(), "earned": earned})
	var report := {"players": n, "mode": mode, "difficulty": difficulty, "seed": seed_value,
		"mutators": Array((server.get("mutators") as RefCounted).get("ids")),
		"outcome": int(server.get("outcome")), "duration_s": snappedf(float(server.call("clock")), 0.1),
		"wave": int(server.get("run_stats").get("wave")), "waves": waves, "kills": int(server.get("kills")),
		"boss_s": snappedf(_boss_to - _boss_from, 0.1) if _boss_from >= 0.0 else -1.0,
		"respawns_used": int(server.get("respawns_used")), "per_player": players_out, "invulnerable": invulnerable,
		"errors": _catcher.errors.size(), "first_errors": _catcher.errors.slice(0, 8)}
	print("AUDIT ", JSON.stringify(report))
	OS.remove_logger(_catcher)
	quit(1 if not _catcher.errors.is_empty() else 0)


## Les offres du joueur 1 (le bot de l'emplacement 1 les prend déjà ; sécurité si une offre reste en attente).
func _take_offers(server: Node) -> void:
	if not server.has_method("offer_queue"):
		return
	for slot in [1, 2, 3, 4]:
		for id: int in server.call("offer_queue", slot):
			server.call("request_offer_choice", slot, id, 0)
