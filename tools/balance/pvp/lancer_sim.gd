extends SceneTree
## Lance le simulateur du Débordement (`debordement_sim.gd`) sans écran et affiche un tableau Markdown par profil, la
## matrice des stratégies d'invasion et le temps pour tuer le boss commun. Observation seulement : n'écrit rien dans le jeu.
##
## Linux : <godot> --headless --path . -s res://tools/balance/pvp/lancer_sim.gd -- [n=60] [graine=1]
##         [pvp=<chemin d'un autre pvp.json>] [regles=lot1] [json=<fichier de sortie>] [essai=cle.sous=valeur;…]
##   n       parties par profil (4 profils : 4 × n parties) et par case de la matrice
##   pvp     rejoue avec un autre fichier de réglages (ex. celui d'avant : git show 990a7c8:assets/data/pvp.json > f)
##   essai   remplace des réglages de modes.debordement le temps du lancement (ex. essai=foreuse.health=900;end.timeout_s=1200)
##   court   court=1 : seulement le tableau des profils
##   regles  « lot1 » = code d'avant le lot 2 (file retenue jetée à chaque vague, envois hors plafond de moitié)

const Sim := preload("res://tools/balance/pvp/debordement_sim.gd")


func _initialize() -> void:
	var opt := {"n": "60", "graine": "1", "pvp": "", "regles": "", "json": "", "essai": "", "court": ""}
	for a: String in OS.get_cmdline_user_args():
		var kv := a.split("=", true, 1)
		if kv.size() == 2 and opt.has(kv[0]):
			opt[kv[0]] = kv[1]
	var ctx := Sim.load_context()
	if str(opt["pvp"]) != "":
		var other: Variant = JSON.parse_string(FileAccess.get_file_as_string(str(opt["pvp"])))
		if not (other is Dictionary):
			printerr("Fichier de réglages illisible : " + str(opt["pvp"]))
			quit(2)
			return
		ctx["deb"] = ((other as Dictionary)["modes"] as Dictionary)["debordement"]
	if str(opt["essai"]) != "":
		var deb: Dictionary = (ctx["deb"] as Dictionary).duplicate(true)
		for pair: String in str(opt["essai"]).split(";", false):
			var kv := pair.rsplit("=", true, 1)
			var keys := kv[0].split(".")
			var node: Dictionary = deb
			for i in keys.size() - 1:
				node = node[keys[i]]
			node[keys[-1]] = JSON.parse_string(kv[1])
		ctx["deb"] = deb
	if str(opt["regles"]) == "lot1":
		ctx["rules"] = {"keep_backlog": false, "send_room": false}
	var n := int(opt["n"])
	var first := int(opt["graine"])
	var report := {"profiles": {}, "matrix": {}, "boss": {}}
	print("| Profil | Parties | Médiane | p10 | p90 | Foreuse | Mort subite | Aux % | Nuls | 15-20 min | 9-15 min | Rouge gagne | Boss tué | Rancune dépensée |")
	print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
	for m: Array in Sim.MATCHUPS:
		var s := Sim.batch(ctx, str(m[1]), str(m[2]), n, first)
		report["profiles"][str(m[0])] = s
		print("| %s | %d | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %.0f |" % [m[0], int(s["games"]),
			_mmss(s["median_s"]), _mmss(s["p10_s"]), _mmss(s["p90_s"]), _pct(s["foreuse"]), _pct(s["sudden"]),
			_pct(s["timeout"]), _pct(s["draws"]), _pct(s["in_15_20"]), _pct(s["in_9_15"]), _pct(s["rouge_wins"]),
			_pct(s["boss_killed"]), float(s["spent"])])
	if str(opt["court"]) != "":
		quit(0)
		return
	print("")
	print("Stratégies d'invasion, équipes moyennes (victoires de la ligne / nuls, médiane) :")
	print("| Ligne \\ Colonne | " + " | ".join(Sim.STRATEGIES) + " |")
	print("|---|---|---|---|")
	for a: String in Sim.STRATEGIES:
		var cells: Array[String] = []
		for b: String in Sim.STRATEGIES:
			var s := Sim.batch(ctx, "moyen", "moyen", n, first, a, b)
			report["matrix"]["%s>%s" % [a, b]] = s
			cells.append("%s / %s, %s" % [_pct(s["rouge_wins"]), _pct(s["draws"]), _mmss(s["median_s"])])
		print("| %s | %s |" % [a, " | ".join(cells)])
	print("")
	print("Boss commun, secondes pour le tuer (hors trajet) :")
	for slot in ((ctx["deb"] as Dictionary).get("boss_breaches_s", []) as Array).size():
		for p: String in ["faible", "moyen", "fort"]:
			var two := Sim.boss_kill_seconds(ctx, p, slot, 2)
			var four := Sim.boss_kill_seconds(ctx, p, slot, 4)
			report["boss"]["%d:%s" % [slot, p]] = {"two": two, "four": four}
			print("  boss %d, %s : 2 héros %.0f s, 4 héros %.0f s" % [slot + 1, p, two, four])
	if str(opt["json"]) != "":
		var f := FileAccess.open(str(opt["json"]), FileAccess.WRITE)
		if f != null:
			f.store_string(JSON.stringify(report, "\t"))
	quit(0)


func _mmss(seconds: float) -> String:
	return "%d:%02d" % [int(seconds) / 60, int(seconds) % 60]


func _pct(share: float) -> String:
	return "%d %%" % roundi(share * 100.0)
