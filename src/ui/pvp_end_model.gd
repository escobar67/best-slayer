extends RefCounted
## Écran de fin PvP du Débordement (plan PvP lot 6), partie pure : résultat du poste, raison, bilan par équipe et par
## joueur. Les équipes sont nommées du point de vue du joueur local (« Votre équipe », « Équipe adverse »), la sienne
## en premier. Par joueur : dégâts aux héros, héros mis à terre, K.O. subis, dégâts au Fanal, monstres tués (la
## meilleure valeur de chaque colonne, toutes équipes confondues, est marquée). Par équipe : Fanal restante, Rancune
## dépensée, envois, boss communs remportés (un envoi se décide pour l'équipe).
## Exemple : `PvpEndModel.build("rouge", "fanal", false, "rouge", 754.0, players, teams)` →
## `{result: "won", title, reason, time, teams: [{mine: true, won: true, players: [...]}, {...}]}`

const CombatHudModel := preload("res://src/ui/combat_hud_model.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const TEAMS := ["rouge", "bleu"]
## Colonnes chiffrées d'un joueur, dans l'ordre affiché. « deaths » : le moins est le mieux.
const COLUMNS := ["hero_damage", "kos", "deaths", "fanal_damage", "kills"]
const LOWER_IS_BETTER := ["deaths"]


static func _t(msgid: String) -> String:
	return TranslationServer.translate(msgid)


## Résultat pour l'équipe `local_team` : "won", "lost" ou "draw" (`winner` vide = égalité).
static func result(winner: String, local_team: String) -> String:
	if winner == "":
		return "draw"
	return "won" if winner == local_team else "lost"


## Clé du titre : victoire, défaite ou égalité.
static func title_key(res: String) -> String:
	return "pvp.end.title.%s" % (res if res in ["won", "lost"] else "draw")


## Clé de la raison (`reason` du directeur : « fanal », « timeout », « abandoned ») selon le résultat du poste.
static func reason_key(res: String, reason: String) -> String:
	if reason in ["fanal", "timeout", "rounds"]:
		return "pvp.end.reason.%s_%s" % [reason, res]
	if reason in ["abandon", "abandoned"]:
		return "pvp.end.reason.abandoned"
	return "pvp.end.reason.other"


## Texte de la raison ; en mort subite, un Fanal détruit le dit.
static func reason_text(res: String, reason: String, sudden: bool) -> String:
	var text := _t(reason_key(res, reason))
	if sudden and reason == "fanal":
		text = _t("pvp.end.sudden") + " " + text
	return text


## Pourcentages affichés des deux Fanaux (`ratio_a`, `ratio_b` de 0 à 1) : entiers, jamais « 0 » tant qu'il reste
## des PV, et une décimale quand les deux entiers seraient égaux alors que les Fanaux ne le sont pas (au temps
## écoulé, « 62 % » contre « 62 % » contredirait « la moins abîmée »).
static func fanal_texts(ratio_a: float, ratio_b: float) -> Array:
	var a := clampf(ratio_a, 0.0, 1.0) * 100.0
	var b := clampf(ratio_b, 0.0, 1.0) * 100.0
	var ia := maxi(1, roundi(a)) if a > 0.0 else 0
	var ib := maxi(1, roundi(b)) if b > 0.0 else 0
	if ia == ib and not is_equal_approx(a, b):
		return [("%.1f" % a).replace(".", ","), ("%.1f" % b).replace(".", ",")]
	return [str(ia), str(ib)]


## Bilan complet. `players` : [{slot, hero_id, name, is_local, bot, kills, hero_damage, kos, deaths, fanal_damage}] ;
## `teams` : {rouge: {spent, sends, bosses, fanal (0 à 1)}, bleu: {...}}. Équipe du joueur local d'abord, joueurs par
## emplacement. `forced_result` (« won », « lost ») : la partie s'est terminée sans décision du mode (le serveur l'a
## close) : le titre suit ce résultat et aucune équipe n'est dite victorieuse sans gagnante connue.
static func build(winner: String, reason: String, sudden: bool, local_team: String, time_s: float, players: Array,
		teams: Dictionary, forced_result := "") -> Dictionary:
	var res := forced_result if forced_result != "" else result(winner, local_team)
	var other := "bleu" if local_team == "rouge" else "rouge"
	var order: Array = [local_team, other]
	var pct := fanal_texts(float((teams.get(local_team, {}) as Dictionary).get("fanal", 0.0)),
		float((teams.get(other, {}) as Dictionary).get("fanal", 0.0)))
	var best := best_values(players)
	# Manches de la Faille (GDD multijoueur-pvp D7) : manches gagnées au lieu du Fanal, pas de colonne « dégâts au Fanal »
	var manches := (teams.get(local_team, {}) as Dictionary).has("rounds")
	var columns: Array = COLUMNS.filter(func(c: String) -> bool: return not (manches and c == "fanal_damage"))
	var out_teams: Array = []
	for i in order.size():
		var team: String = order[i]
		var t: Dictionary = teams.get(team, {})
		var rows: Array = []
		for p: Dictionary in players:
			if PvpHeroCombat.team_for_slot(int(p.get("slot", 0))) != team:
				continue
			var who := _t("pvp.lobby.you") if bool(p.get("is_local", false)) else (
				_t("pvp.lobby.bot") if bool(p.get("bot", false)) else "")
			var row := {"slot": int(p.get("slot", 0)), "hero_id": str(p.get("hero_id", "")),
				"name": str(p.get("name", p.get("hero_id", ""))), "who": who, "is_local": bool(p.get("is_local", false)),
				"best": []}
			for col: String in COLUMNS:
				row[col] = int(p.get(col, 0))
				if best.has(col) and int(best[col]) == int(row[col]):
					(row["best"] as Array).append(col)
			rows.append(row)
		rows.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return int(a["slot"]) < int(b["slot"]))
		var entry := {"id": team, "mine": team == local_team, "won": winner == team,
			"name": _t("pvp.team.mine") if team == local_team else _t("pvp.team.theirs"),
			"fanal": clampf(float(t.get("fanal", 0.0)), 0.0, 1.0), "fanal_text": str(pct[i]),
			"spent": int(t.get("spent", 0)), "sends": int(t.get("sends", 0)), "bosses": int(t.get("bosses", 0)),
			"players": rows, "columns": columns}
		if manches:
			var need := maxi(int(t.get("need", 4)), 1)
			entry["rounds"] = int(t.get("rounds", 0))
			entry["need"] = need
			entry["fanal"] = clampf(float(entry["rounds"]) / float(need), 0.0, 1.0)   # jauge : manches gagnées
			for key: String in ["elimination", "braise", "timeout"]:
				entry[key] = int(t.get(key, 0))
		out_teams.append(entry)
	return {"result": res, "winner": winner, "reason_id": reason, "title": _t(title_key(res)),
		"reason": reason_text(res, reason, sudden),
		"time": _t("pvp.end.time") % CombatHudModel.format_clock(time_s), "teams": out_teams}


## Meilleure valeur de chaque colonne parmi tous les joueurs : {colonne: valeur}. Une colonne où personne n'a rien
## fait (tout à 0) n'a pas de meilleure valeur ; pour les K.O. subis, le moins est le mieux et il faut qu'au moins un
## joueur en ait subi un (sinon rien ne distingue personne).
static func best_values(players: Array) -> Dictionary:
	var out := {}
	for col: String in COLUMNS:
		var values: Array = players.map(func(p: Dictionary) -> int: return int(p.get(col, 0)))
		if values.is_empty() or int(values.max()) <= 0:
			continue
		out[col] = int(values.min()) if LOWER_IS_BETTER.has(col) else int(values.max())
	return out


## Libellé du Fanal d'une équipe : « Fanal 62 % ».
static func fanal_line(team: Dictionary) -> String:
	if team.has("rounds"):
		return _t("pvp.end.rounds") % [int(team["rounds"]), int(team.get("need", 4))]   # « Manches 4 / 4 »
	return _t("pvp.end.fanal") % str(team.get("fanal_text", "0"))


## Ligne d'équipe : « Rancune dépensée 140  ·  Envois 6  ·  Boss communs 1 ».
static func team_line(team: Dictionary) -> String:
	if team.has("rounds"):
		return _t("pvp.end.rounds_line") % [int(team.get("elimination", 0)), int(team.get("braise", 0)), int(team.get("timeout", 0))]
	return _t("pvp.end.team_line") % [int(team.get("spent", 0)), int(team.get("sends", 0)), int(team.get("bosses", 0))]
