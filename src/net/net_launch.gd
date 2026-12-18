extends RefCounted
## Lancement d'une coop en réseau par la ligne de commande (plan multijoueur E10a-E10c), lu par le menu principal quand
## il est la scène du jeu. Arguments après `--` :
##   --net=host[:port]          héberger (port de net.json sinon) ;   --expect=N   lancer seul dès N invités acceptés
##   --net=join:IP[:port]       rejoindre l'hôte à cette adresse
##   --bot                      le héros de ce poste est joué par le bot scripté (`scripted_input.gd`)
##   --mode=tranche|complete|debordement   mode de la partie (hôte ; tranche par défaut). « debordement » : PvP 2v2 sur
##                              l'arène Débordement, emplacements libres tenus par des bots de l'hôte (lot 10)
##   --hero=<id>                héros de ce poste (fantassin, breche, severe, demain_9)
##   --map=<id>                 carte de la partie (hôte ; `arena_maps.json`, jouable en ligne ; Cour par défaut)
## Harnais seulement (builds de debug, `tools/net/run_two.sh`) :
##   --quit-after=S             sonde : journal « NETPROBE », quitte S secondes après le départ de la partie
##   --net-fake-data-version=N  le bonjour annonce cette data_version (pour voir le refus de l'hôte)
##   --net-stress=N             hôte : garde N ennemis de charge vivants (mesure du débit à pleine charge)
##   --net-boss=<id>            hôte : fait venir ce boss 3 s après le départ (réplique du boss et de ses télégraphes)
##   --net-lag=MS               latence simulée : ce poste retarde de MS / 2 ce qu'il reçoit (les deux postes : ping + MS)
##   --net-loss=P               perte simulée : part P (0 à 0,5) des messages non fiables reçus jetée
##   --net-burst[=MIN-MAX]      ces pertes arrivent en rafales de MIN à MAX messages (3-8 par défaut, Gilbert-Elliott)
##   --net-cut=T:D              invité : coupe sa liaison T s après le départ, pendant D s, puis revient (reconnexion E26)
##   --net-replay=S             « Rejouer ensemble » : S s après le départ, l'hôte perd la partie ; chacun appuie sur
##                              « Rejouer », se retrouve au salon, l'invité se remet prêt, l'hôte relance une seconde partie
##
## Exemple : `godot --path . -- --net=host --expect=1 --bot`, puis `godot --path . -- --net=join:127.0.0.1 --bot`

const NetSession := preload("res://src/net/net_session.gd")
const NetLobby := preload("res://src/net/net_lobby.gd")
const NetProbe := preload("res://src/net/net_probe.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")


## Options lues dans `args` (OS.get_cmdline_user_args()). `net` vide = aucun lancement réseau. Fonction pure.
static func parse_args(args: PackedStringArray) -> Dictionary:
	var out := {"net": "", "port": 0, "address": "", "bot": false, "expect": 0, "quit_after": 0.0,
		"fake_data_version": -1, "mode": "tranche", "map": "", "hero": "", "stress": 0, "boss": "", "lag_ms": 0, "loss": 0.0,
		"burst": false, "burst_min": 3, "burst_max": 8, "cut_at": 0.0, "cut_for": 0.0, "replay_after": 0.0}
	for a in args:
		if a == "--net=host" or a.begins_with("--net=host:"):
			out["net"] = "host"
			var p := a.substr(len("--net=host:")) if a.begins_with("--net=host:") else ""
			out["port"] = int(p) if p.is_valid_int() else 0
		elif a.begins_with("--net=join:"):
			out["net"] = "join"
			out["address"] = a.substr(len("--net=join:"))
		elif a == "--bot":
			out["bot"] = true
		elif a.begins_with("--expect=") and a.substr(len("--expect=")).is_valid_int():
			out["expect"] = maxi(int(a.substr(len("--expect="))), 0)
		elif a.begins_with("--quit-after=") and a.substr(len("--quit-after=")).is_valid_float():
			out["quit_after"] = maxf(float(a.substr(len("--quit-after="))), 0.0)
		elif a.begins_with("--net-fake-data-version=") and a.substr(len("--net-fake-data-version=")).is_valid_int():
			out["fake_data_version"] = int(a.substr(len("--net-fake-data-version=")))
		elif a.begins_with("--net-stress=") and a.substr(len("--net-stress=")).is_valid_int():
			out["stress"] = clampi(int(a.substr(len("--net-stress="))), 0, 120)
		elif a.begins_with("--net-boss="):
			var b := a.substr(len("--net-boss="))
			out["boss"] = b if b.is_valid_identifier() else ""
		elif a.begins_with("--net-lag=") and a.substr(len("--net-lag=")).is_valid_int():
			out["lag_ms"] = clampi(int(a.substr(len("--net-lag="))), 0, 1000)
		elif a.begins_with("--net-loss=") and a.substr(len("--net-loss=")).is_valid_float():
			out["loss"] = clampf(float(a.substr(len("--net-loss="))), 0.0, 0.5)
		elif a == "--net-burst" or a.begins_with("--net-burst="):
			out["burst"] = true
			var span := a.substr(len("--net-burst=")).split("-") if a.begins_with("--net-burst=") else PackedStringArray()
			if span.size() == 2 and span[0].is_valid_int() and span[1].is_valid_int():
				out["burst_min"] = clampi(int(span[0]), 1, 30)
				out["burst_max"] = clampi(int(span[1]), int(out["burst_min"]), 30)
		elif a.begins_with("--net-cut="):
			var cut := a.substr(len("--net-cut=")).split(":")
			if cut.size() == 2 and cut[0].is_valid_float() and cut[1].is_valid_float():
				out["cut_at"] = clampf(float(cut[0]), 0.0, 3600.0)
				out["cut_for"] = clampf(float(cut[1]), 0.0, 120.0)
		elif a.begins_with("--net-replay=") and a.substr(len("--net-replay=")).is_valid_float():
			out["replay_after"] = clampf(float(a.substr(len("--net-replay="))), 0.0, 3600.0)
		elif a.begins_with("--mode="):
			var m := a.substr(len("--mode="))
			out["mode"] = m if m in ["tranche", "complete", NetLobby.PVP_MODE] else "tranche"
		elif a.begins_with("--map="):
			var id := a.substr(len("--map="))
			out["map"] = id if id.is_valid_identifier() else ""
		elif a.begins_with("--hero="):
			out["hero"] = Roster.valid_id(a.substr(len("--hero=")))
	return out


## Lance la session décrite par `opts` (voir `parse_args`) dans `tree`. Renvoie la session, ou null si `opts` ne demande
## rien. À appeler hors `_ready` (la session s'ajoute à la racine).
static func start(tree: SceneTree, opts: Dictionary) -> Node:
	if str(opts.get("net", "")) == "":
		return null
	var session := NetSession.ensure(tree)
	session.set("bot", bool(opts.get("bot", false)))
	var settings := tree.root.get_node_or_null("MatchSettings")
	if settings != null and str(opts.get("hero", "")) != "":
		settings.set("hero", str(opts["hero"]))
	if settings != null and str(opts.get("map", "")) != "":
		settings.set("map", str(opts["map"]))   # le salon de l'hôte part de la carte du menu (`net_lobby_panel.open_host`)
	if OS.is_debug_build():
		if int(opts.get("fake_data_version", -1)) >= 0:
			session.set("hello_override", {"data_version": int(opts["fake_data_version"])})
		session.set("sim_lag_ms", int(opts.get("lag_ms", 0)))
		session.set("sim_loss", float(opts.get("loss", 0.0)))
		session.set("sim_burst", bool(opts.get("burst", false)))
		session.set("sim_burst_min", int(opts.get("burst_min", 3)))
		session.set("sim_burst_max", int(opts.get("burst_max", 8)))
		if float(opts.get("quit_after", 0.0)) > 0.0:
			var probe := NetProbe.attach(session, float(opts["quit_after"]), int(opts.get("stress", 0)))
			probe.set("boss_id", str(opts.get("boss", "")))
			probe.set("cut_at", float(opts.get("cut_at", 0.0)))
			probe.set("cut_for", float(opts.get("cut_for", 0.0)))
			probe.set("replay_after", float(opts.get("replay_after", 0.0)))
	if str(opts["net"]) == "host":
		session.call("host", int(opts.get("port", 0)), str(settings.get("hero")) if settings != null else "")
		var expect := int(opts.get("expect", 0))
		if expect > 0:
			var mode := str(opts.get("mode", "tranche"))
			var difficulty := str(settings.get("difficulty")) if settings != null else "normal"
			var started := [false]   # la PREMIÈRE partie seulement (après elle, le salon gardé attend « prêt »)
			session.connect("lobby_changed", func() -> void:
				if not started[0] and int(session.get("state")) == NetSession.State.HOSTING \
						and (session.call("lobby_players") as Array).size() >= expect + 1:
					started[0] = true
					session.call("start_match", mode, difficulty))
	else:
		session.call("join", str(opts.get("address", "")))
	return session
