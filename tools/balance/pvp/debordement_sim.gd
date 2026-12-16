extends RefCounted
## Simulateur déterministe du mode Débordement 2v2 (GDD multijoueur-pvp.md D2, D5, F-P9 à F-P13), au niveau des RÈGLES :
## aucune scène, aucun nœud. Il réutilise les fonctions pures du jeu (`debordement_rules.gd` : Brèches, débordement F-P9,
## coque, coups sur la Foreuse F-P10, boss commun, réapparition ; `pvp_match_state.gd` / `pvp_economy.gd` : Rancune F-P11,
## prix, plafonds, rattrapage ; `wave_composer.gd` / `wave_schedule.gd` : vagues et plafond de vivants ;
## `match_math.gd` : réapparition F-P13) et y ajoute un MODÈLE des équipes (`modele_equipes.json` : vitesse de
## nettoyage, taux de mort, duels, stratégie d'envoi et d'invasion). Outil d'observation : il ne modifie rien.
##
## Exemple :
##   var ctx := Sim.load_context()
##   var r := Sim.play(ctx, {"seed": 7, "rouge": {"profile": "moyen", "invade": "un"},
##       "bleu": {"profile": "moyen", "invade": "un"}})
##   r["reason"]   # "foreuse", "sudden" (Foreuse tombée en mort subite) ou "timeout" ; r["t_end"] en secondes

const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const Eco := preload("res://src/gameplay/pvp/pvp_economy.gd")
const MatchState := preload("res://src/gameplay/pvp/pvp_match_state.gd")
const MatchMath := preload("res://src/gameplay/match/match_math.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const WaveSchedule := preload("res://src/gameplay/waves/wave_schedule.gd")

const MODEL_PATH := "res://tools/balance/pvp/modele_equipes.json"
const TEAMS: Array[String] = ["rouge", "bleu"]
const TEAM_SIZE := 2
## Les 4 profils de l'étude : [nom, profil rouge, profil bleu].
const MATCHUPS := [["egales_fortes", "fort", "fort"], ["egales_moyennes", "moyen", "moyen"],
	["forte_contre_faible", "fort", "faible"], ["faible_contre_faible", "faible", "faible"]]
## Stratégies d'invasion : combien de héros passent à chaque Brèche ; le suffixe « _foreuse » = aux Brèches du boss
## commun, ils ignorent le boss et vont frapper la Foreuse adverse (sinon ils vont au boss).
const STRATEGIES: Array[String] = ["deux", "un", "aucun", "deux_foreuse", "un_foreuse"]
## Décalages de graine des flux d'une partie (vagues, apparitions, hasard du modèle).
const SEED_WAVES := 1
const SEED_SPAWNS := 2
const SEED_MODEL := 3
const SEED_STRIDE := 7919
## La fosse du boss commun est à mi-chemin de la Foreuse adverse.
const CENTRE_TRAVEL_SHARE := 0.5


## Charge les données du jeu et le modèle des équipes : {deb, waves, enemies, model, rules}. `rules` : variantes de code
## pour rejouer l'état d'avant le lot 2 ({"keep_backlog": false, "send_room": false}).
static func load_context() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var model: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(MODEL_PATH))
	return {"deb": (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {}),
		"waves": GameData.get_domain("arena_waves"), "enemies": GameData.get_domain("enemies"), "model": model,
		"rules": {"keep_backlog": true, "send_room": true}}


## Valeur d'une courbe [[x, y], …] en `x` (interpolation linéaire, prolongée par la dernière pente).
static func curve(points: Array, x: float) -> float:
	for i in range(1, points.size()):
		var a: Array = points[i - 1]
		var b: Array = points[i]
		if x <= float(b[0]) or i == points.size() - 1:
			return float(a[1]) + (float(b[1]) - float(a[1])) * (x - float(a[0])) / (float(b[0]) - float(a[0]))
	return float((points[0] as Array)[1])


## DPS utile sur cible unique d'un héros du profil `profile` à l'horloge `t` (s).
static func hero_dps(ctx: Dictionary, profile: String, t: float) -> float:
	var model: Dictionary = ctx["model"]
	return curve(model["dps_by_minute"], t / 60.0) * float(model["profiles"][profile]["dps_mult"])


## Niveau d'un héros du profil `profile` à l'horloge `t` (s).
static func hero_level(ctx: Dictionary, profile: String, t: float) -> int:
	var model: Dictionary = ctx["model"]
	return maxi(1, roundi(curve(model["level_by_minute"], t / 60.0) * float(model["profiles"][profile]["level_mult"])))


## Durée de vague à l'horloge (s) et numéro de la vague en cours à `t` (0 pendant la préparation).
static func wave_period(waves: Dictionary) -> float:
	return float(waves.get("wave_duration", 65.0)) + float(waves.get("break_time", 6.0))


static func wave_at(t: float, waves: Dictionary) -> int:
	var prep := float(waves.get("prep_time", 5.0))
	return 0 if t < prep else 1 + int(floor((t - prep) / wave_period(waves)))


## Plafond d'ennemis vivants d'une moitié à `t` (même formule que `wave_manager.gd > max_alive_per_half`).
static func half_cap(t: float, waves: Dictionary) -> int:
	var mode: Dictionary = (waves.get("modes", {}) as Dictionary).get("debordement", {})
	return mini(WaveSchedule.max_alive(t / 60.0, TEAM_SIZE, 1.0, waves), int(mode.get("max_alive_per_half", 30)))


## Secondes que mettent `heroes` héros du profil `profile` à tuer le boss commun de la Brèche n° `slot`
## (`boss_breaches_s`) ; `with_travel` ajoute le trajet jusqu'à la fosse (la moitié de `travel_s`) : c'est alors le temps
## écoulé depuis l'ouverture de la Brèche. INF si le boss n'existe pas.
static func boss_kill_seconds(ctx: Dictionary, profile: String, slot: int, heroes: int, with_travel := false) -> float:
	var deb: Dictionary = ctx["deb"]
	var times: Array = deb.get("boss_breaches_s", [])
	if slot < 0 or slot >= times.size():
		return INF
	var t := float(times[slot])
	var hp := Rules.centre_boss_hp(WaveComposer.health_multiplier(maxi(wave_at(t, ctx["waves"]), 1), ctx["waves"], 1), deb)
	var left := hp
	var s := float((ctx["model"] as Dictionary).get("travel_s", 7.0)) * CENTRE_TRAVEL_SHARE if with_travel else 0.0
	var step := float((ctx["model"] as Dictionary).get("step_s", 1.0))
	while left > 0.0 and s < 600.0:
		left -= hero_dps(ctx, profile, t + s) * float(heroes) * step
		s += step
	return s


## Joue une partie. `setup` = {seed, rouge: {profile, invade}, bleu: {profile, invade}} ; `invade` ∈ STRATEGIES.
## Option `lead` = {at_s, team, hp} : à l'horloge `at_s`, les deux Foreuses sont ramenées à leur moyenne puis `team`
## reçoit `hp` PV d'avance (essai « l'avance acquise compte »).
## Renvoie {winner (« » = nul), reason ("foreuse" avant la mort subite, "sudden" pendant, "timeout" aux %),
## t_end (s), ratio {rouge, bleu} (PV de Foreuse en part), ratio_at_sudden {rouge, bleu}, spent {rouge, bleu} (Rancune
## dépensée), sends {rouge, bleu}, refused_full / refused_cap {rouge, bleu} (envois refusés : moitié pleine, plafonds),
## deaths {rouge, bleu}, clean {rouge, bleu} (vagues propres), dropped {rouge, bleu} (monstres retenus abandonnés),
## bosses [{slot, killed, winner, seconds, partial {rouge, bleu}}], overflow_loss / hit_loss {rouge, bleu} (PV perdus)}.
static func play(ctx: Dictionary, setup: Dictionary) -> Dictionary:
	var g := _Game.new()
	g.start(ctx, setup)
	while not g.over:
		g.step()
	return g.result()


## Joue `count` parties de `rouge_profile` contre `bleu_profile` (graines `first_seed`…). Stratégies : celles données, ou
## pour « mixte » un tirage par équipe et par partie dans `mixed_strategies`. Renvoie `summarize` de ces parties.
static func batch(ctx: Dictionary, rouge_profile: String, bleu_profile: String, count: int, first_seed := 1,
		rouge_invade := "mixte", bleu_invade := "mixte", lead := {}) -> Dictionary:
	var results: Array = []
	var mixed: Array = (ctx["model"] as Dictionary).get("mixed_strategies", STRATEGIES)
	for i in count:
		var game_seed := first_seed + i
		var pick := GameRng.new(game_seed * SEED_STRIDE)
		var ri := str(mixed[pick.int_range(0, mixed.size() - 1)]) if rouge_invade == "mixte" else rouge_invade
		var bi := str(mixed[pick.int_range(0, mixed.size() - 1)]) if bleu_invade == "mixte" else bleu_invade
		var setup := {"seed": game_seed, "rouge": {"profile": rouge_profile, "invade": ri},
			"bleu": {"profile": bleu_profile, "invade": bi}}
		if not lead.is_empty():
			setup["lead"] = lead
		results.append(play(ctx, setup))
	return summarize(results)


## Statistiques d'un lot de parties : {games, median_s, p10_s, p90_s, foreuse (part des fins par Foreuse avant la mort
## subite), sudden, timeout, draws, rouge_wins, in_15_20 (part des parties où une Foreuse tombe entre 15 et 20 min),
## in_9_15, boss_killed (part des boss sortis qui sont tués), boss_seen, spent (Rancune dépensée moyenne par équipe),
## refused_full / refused_cap (secondes par équipe et par partie où un envoi voulu est refusé : moitié adverse pleine,
## plafonds d'envois), sends (envois partis, idem), ratio_at_sudden (PV moyens des Foreuses à la mort subite),
## boss2_reached (part des parties encore en cours à l'heure du 2e boss commun), mean_s}.
static func summarize(results: Array) -> Dictionary:
	var times: Array[float] = []
	var out := {"games": results.size(), "foreuse": 0.0, "sudden": 0.0, "timeout": 0.0, "draws": 0.0, "rouge_wins": 0.0,
		"in_15_20": 0.0, "in_9_15": 0.0, "boss_killed": 0.0, "boss_seen": 0, "spent": 0.0, "refused_full": 0.0,
		"refused_cap": 0.0, "sends": 0.0, "boss2_reached": 0.0, "mean_s": 0.0, "ratio_at_sudden": 0.0}
	var n := maxf(float(results.size()), 1.0)
	var bosses := 0
	var killed := 0
	var reached := 0
	for r: Dictionary in results:
		var t := float(r["t_end"])
		times.append(t)
		out[str(r["reason"])] = float(out[str(r["reason"])]) + 1.0 / n
		var fell := str(r["reason"]) != "timeout"
		if str(r["winner"]) == "":
			out["draws"] = float(out["draws"]) + 1.0 / n
		elif str(r["winner"]) == "rouge":
			out["rouge_wins"] = float(out["rouge_wins"]) + 1.0 / n
		if fell and t >= 900.0 and t <= 1200.0:
			out["in_15_20"] = float(out["in_15_20"]) + 1.0 / n
		if fell and t >= 540.0 and t <= 900.0:
			out["in_9_15"] = float(out["in_9_15"]) + 1.0 / n
		for b: Dictionary in r["bosses"]:
			bosses += 1
			killed += 1 if bool(b["killed"]) else 0
		out["spent"] = float(out["spent"]) + (float(r["spent"]["rouge"]) + float(r["spent"]["bleu"])) * 0.5 / n
		for key: String in ["refused_full", "refused_cap", "sends"]:
			out[key] = float(out[key]) + (float(r[key]["rouge"]) + float(r[key]["bleu"])) * 0.5 / n
		if not (r["ratio_at_sudden"] as Dictionary).is_empty():
			reached += 1
			out["ratio_at_sudden"] = float(out["ratio_at_sudden"]) + (float(r["ratio_at_sudden"]["rouge"])
				+ float(r["ratio_at_sudden"]["bleu"])) * 0.5
		out["mean_s"] = float(out["mean_s"]) + t / n
		if bool(r["boss2_reached"]):
			out["boss2_reached"] = float(out["boss2_reached"]) + 1.0 / n
	times.sort()
	out["median_s"] = quantile(times, 0.5)
	out["p10_s"] = quantile(times, 0.1)
	out["p90_s"] = quantile(times, 0.9)
	out["ratio_at_sudden"] = float(out["ratio_at_sudden"]) / float(reached) if reached > 0 else 0.0
	out["boss_seen"] = bosses
	out["boss_killed"] = float(killed) / float(bosses) if bosses > 0 else 0.0
	return out


## Quantile `q` d'une liste triée (interpolation linéaire) ; 0 si elle est vide.
static func quantile(sorted: Array[float], q: float) -> float:
	if sorted.is_empty():
		return 0.0
	var pos := q * float(sorted.size() - 1)
	var lo := int(floor(pos))
	var hi := mini(lo + 1, sorted.size() - 1)
	return sorted[lo] + (sorted[hi] - sorted[lo]) * (pos - float(lo))


## Une partie en cours (état et pas de simulation).
class _Game:
	extends RefCounted

	var ctx: Dictionary
	var deb: Dictionary
	var waves: Dictionary
	var model: Dictionary
	var types: Dictionary
	var elite_cfg: Dictionary
	var state: MatchState
	var rng: GameRng
	var rng_waves: GameRng
	var rng_spawns: GameRng
	var dt := 1.0
	var t := 0.0
	var over := false
	var winner := ""
	var reason := ""
	var sudden := false
	var wave := 0
	var queue: Array = []
	var spawn_timer := 0.0
	var breach := {"open": false, "index": -1}
	## Par équipe : profil, stratégie, PV de Foreuse, héros, monstres de sa moitié, file retenue, compteurs.
	var team := {}
	var max_hp := 1200.0
	var boss := {}
	var bosses: Array = []
	var spawned_slots: Array[int] = []
	## Horloge de chute de chaque Foreuse tombée (fenêtre de nul : `Rules.fall_verdict`).
	var fell_at := {}
	var lead := {}
	var ratio_at_sudden := {}
	var wave_closed := false

	func start(p_ctx: Dictionary, setup: Dictionary) -> void:
		ctx = p_ctx
		deb = ctx["deb"]
		waves = ctx["waves"]
		model = ctx["model"]
		types = (ctx["enemies"] as Dictionary).get("types", {})
		elite_cfg = (ctx["enemies"] as Dictionary).get("elite", {})
		dt = float(model.get("step_s", 1.0))
		var game_seed := int(setup.get("seed", 1))
		rng_waves = GameRng.new(game_seed * SEED_STRIDE + SEED_WAVES)
		rng_spawns = GameRng.new(game_seed * SEED_STRIDE + SEED_SPAWNS)
		rng = GameRng.new(game_seed * SEED_STRIDE + SEED_MODEL)
		state = MatchState.new(deb, waves)
		max_hp = float((deb.get("foreuse", {}) as Dictionary).get("health", 1200.0))
		lead = (setup.get("lead", {}) as Dictionary).duplicate()
		for name: String in TEAMS:
			var s: Dictionary = setup[name]
			var heroes: Array = []
			for i in TEAM_SIZE:
				heroes.append({"alive": true, "respawn_at": 0.0, "loc": "home", "arrive_at": 0.0})
			var plan := str(s.get("invade", "un"))
			team[name] = {"profile": str(s["profile"]), "invade": plan.trim_suffix("_foreuse"),
				"skip_boss": plan.ends_with("_foreuse"), "hp": max_hp, "refused_cap": 0, "dropped": 0,
				"heroes": heroes, "enemies": [], "backlog": [], "kill_credit": 0.0, "last_send": -INF, "cursor": 0,
				"spent": 0.0, "sends": 0, "refused_full": 0, "deaths": 0, "clean": 0, "track": {},
				"overflow_loss": 0.0, "hit_loss": 0.0}

	func result() -> Dictionary:
		var out := {"winner": winner, "reason": reason, "t_end": t, "bosses": bosses}
		for key: String in ["spent", "sends", "refused_full", "refused_cap", "deaths", "clean", "dropped",
				"overflow_loss", "hit_loss"]:
			out[key] = {"rouge": team["rouge"][key], "bleu": team["bleu"][key]}
		out["ratio"] = {"rouge": float(team["rouge"]["hp"]) / max_hp, "bleu": float(team["bleu"]["hp"]) / max_hp}
		out["ratio_at_sudden"] = ratio_at_sudden
		var boss_times: Array = deb.get("boss_breaches_s", [])
		out["boss2_reached"] = boss_times.size() > 1 and t >= float(boss_times[1])
		return out

	func step() -> void:
		t += dt
		state.advance_clock(t)
		var end: Dictionary = deb.get("end", {})
		var was_sudden := sudden
		sudden = t >= float(end.get("sudden_death_s", 1200.0))
		if sudden and not was_sudden:
			ratio_at_sudden = {"rouge": _ratio("rouge"), "bleu": _ratio("bleu")}
		if not lead.is_empty() and t >= float(lead["at_s"]):
			_apply_lead()
		_respawns()
		_breaches()
		_waves()
		_spawning()
		_sends()
		_petards()
		for name: String in TEAMS:
			_clear_half(name)
		_duels_and_deaths()
		_centre_boss()
		for name: String in TEAMS:
			_overflow(name)
			_foreuse_hits(name)
		state.update_tiers(_ratio("rouge") * 100.0, _ratio("bleu") * 100.0, float(_level("rouge")), float(_level("bleu")))
		_check_end(float(end.get("timeout_s", 1500.0)))

	## Essai « l'avance compte » : les deux Foreuses à leur moyenne, puis `hp` PV d'écart en faveur de `team`.
	func _apply_lead() -> void:
		var gap := float(lead["hp"])
		var mean := clampf((float(team["rouge"]["hp"]) + float(team["bleu"]["hp"])) * 0.5, gap * 0.5 + 1.0, max_hp - gap * 0.5)
		var ahead := str(lead["team"])
		team[ahead]["hp"] = mean + gap * 0.5
		team[Rules.other(ahead)]["hp"] = mean - gap * 0.5
		lead = {}

	func _ratio(name: String) -> float:
		return float(team[name]["hp"]) / max_hp

	func _level(name: String) -> int:
		return maxi(1, roundi(_curve(model["level_by_minute"], t / 60.0) * float(_profile(name)["level_mult"])))

	func _profile(name: String) -> Dictionary:
		return model["profiles"][str(team[name]["profile"])]

	func _curve(points: Array, x: float) -> float:
		for i in range(1, points.size()):
			var a: Array = points[i - 1]
			var b: Array = points[i]
			if x <= float(b[0]) or i == points.size() - 1:
				return float(a[1]) + (float(b[1]) - float(a[1])) * (x - float(a[0])) / (float(b[0]) - float(a[0]))
		return float((points[0] as Array)[1])

	func _dps(name: String) -> float:
		return _curve(model["dps_by_minute"], t / 60.0) * float(_profile(name)["dps_mult"])

	## Héros vivants de `name` à l'endroit `loc` ("home", "away", "centre") et arrivés.
	func _present(name: String, loc: String) -> int:
		var n := 0
		for h: Dictionary in team[name]["heroes"]:
			if bool(h["alive"]) and str(h["loc"]) == loc and t >= float(h["arrive_at"]):
				n += 1
		return n

	func _kill_hero(name: String, h: Dictionary) -> void:
		h["alive"] = false
		h["loc"] = "home"
		var p: Dictionary = waves.get("pvp_respawn", {})
		var wait := MatchMath.pvp_respawn_seconds(_level(name), t / 60.0, float(p.get("base", 6.0)),
			float(p.get("per_level", 0.6)), float(p.get("per_minute", 0.3)), float(p.get("max", 30.0))) \
			* Rules.respawn_mult(sudden, bool(breach["open"]), deb)
		h["respawn_at"] = t + wait
		team[name]["deaths"] = int(team[name]["deaths"]) + 1

	func _respawns() -> void:
		for name: String in TEAMS:
			for h: Dictionary in team[name]["heroes"]:
				if not bool(h["alive"]) and t >= float(h["respawn_at"]):
					h["alive"] = true
					h["loc"] = "home"
					h["arrive_at"] = t

	# --- Brèches : qui envahit, qui va au boss -----------------------------------------------------
	func _breaches() -> void:
		var b := Rules.breach_state(t, deb)
		var was_open := bool(breach["open"])
		breach = b
		if bool(b["open"]) and not was_open:
			var slot := Rules.centre_boss_slot(float(b["opens_at"]), deb)
			if slot >= 0 and not spawned_slots.has(slot):
				spawned_slots.append(slot)
				var hp := Rules.centre_boss_hp(WaveComposer.health_multiplier(maxi(wave, 1), waves, 1), deb)
				boss = {"slot": slot, "hp": hp, "max": hp, "damage": {"rouge": 0.0, "bleu": 0.0}, "last": "", "born": t}
			for name: String in TEAMS:
				var going := {"deux": 2, "un": 1}.get(str(team[name]["invade"]), 0) as int
				var to_boss := not boss.is_empty() and not bool(team[name]["skip_boss"])
				for h: Dictionary in team[name]["heroes"]:
					if going > 0 and bool(h["alive"]):
						h["loc"] = "centre" if to_boss else "away"
						h["arrive_at"] = t + float(model.get("travel_s", 7.0)) * (CENTRE_TRAVEL_SHARE if to_boss else 1.0)
						going -= 1
		elif was_open and not bool(b["open"]):
			if not boss.is_empty():
				_boss_withdraws()
			for name: String in TEAMS:
				for h: Dictionary in team[name]["heroes"]:
					if str(h["loc"]) != "home":
						h["loc"] = "home"   # renvoyé chez lui à la fermeture (pas de mort)
						h["arrive_at"] = t

	# --- Vagues et apparitions (mêmes compositions pour les deux moitiés) ---------------------------
	## Comme `wave_manager.gd` : une vague dure `wave_duration` (apparitions), puis `break_time` de pause où rien ne sort,
	## ni la file commune (vidée à la fin de la vague) ni les monstres retenus ; la suivante part à l'horloge.
	func _waves() -> void:
		var w := _wave_now()
		if w != wave:
			wave = w
			wave_closed = false
			queue = WaveComposer.compose(w, "", TEAM_SIZE, waves, ctx["enemies"], rng_waves, rng_spawns)
			spawn_timer = 0.0
			for name: String in TEAMS:
				(team[name]["track"] as Dictionary)[w] = {"alive": 0, "sum": 0.0, "start": t, "done": false}
		if wave >= 1 and not wave_closed and _in_break():
			wave_closed = true   # `_end_wave` > `_cancel_spawns`
			queue.clear()
			for name: String in TEAMS:
				var held: Array = team[name]["backlog"]
				var kept: Array = []
				if bool((ctx["rules"] as Dictionary).get("keep_backlog", true)):
					# borne : une vague de retard au plus (`_trim_versus_backlog`)
					kept = held.filter(func(h: Dictionary) -> bool: return int(h["wave"]) >= wave)
				team[name]["dropped"] = int(team[name]["dropped"]) + held.size() - kept.size()
				team[name]["backlog"] = kept

	func _wave_now() -> int:
		var prep := float(waves.get("prep_time", 5.0))
		if t < prep:
			return 0
		return 1 + int(floor((t - prep) / (float(waves.get("wave_duration", 65.0)) + float(waves.get("break_time", 6.0)))))

	func _in_break() -> bool:
		var period := float(waves.get("wave_duration", 65.0)) + float(waves.get("break_time", 6.0))
		return fposmod(t - float(waves.get("prep_time", 5.0)), period) >= float(waves.get("wave_duration", 65.0))

	func _cap() -> int:
		var mode: Dictionary = (waves.get("modes", {}) as Dictionary).get("debordement", {})
		return mini(WaveSchedule.max_alive(t / 60.0, TEAM_SIZE, 1.0, waves), int(mode.get("max_alive_per_half", 30)))

	func _room(name: String) -> int:
		return maxi(_cap() - (team[name]["enemies"] as Array).size(), 0)

	## `born_wave` : vague d'origine d'un monstre retenu (il sort avec SES PV) ; 0 = la vague en cours.
	func _make_enemy(entry: Dictionary, sent_by := "", share := 0.0, tier := 0, born_wave := 0) -> Dictionary:
		var type := str(entry["type"])
		var def: Dictionary = types.get(type, types.get("faucheur", {}))
		var elite := bool(entry.get("elite", false))
		var from_wave := born_wave if born_wave > 0 else maxi(wave, 1)
		var hp := float(def.get("health", 30.0)) * WaveComposer.health_multiplier(from_wave, waves, TEAM_SIZE)
		if elite:
			hp *= float(elite_cfg.get("health_mult", 5.0))
		if sent_by != "":
			hp *= float((deb.get("catchup_hp_mult", [1.0, 1.25, 1.5]) as Array)[clampi(tier, 0, 2)])
		return {"hp": hp, "xp": float(def.get("xp", 1)), "elite": elite, "born": t, "wave": from_wave, "sent_by": sent_by,
			"share": share, "tier": tier, "petard": type == "petard",
			"weight": Rules.overflow_weight(elite, false, deb)}

	func _spawn_native(name: String, entry: Dictionary, born_wave := 0) -> void:
		var e := _make_enemy(entry, "", 0.0, 0, born_wave)
		(team[name]["enemies"] as Array).append(e)
		var tr: Dictionary = (team[name]["track"] as Dictionary).get(int(e["wave"]), {})
		if not tr.is_empty():
			tr["alive"] = int(tr["alive"]) + 1

	func _spawning() -> void:
		if wave < 1 or _in_break():
			return
		for name: String in TEAMS:
			var held: Array = team[name]["backlog"]
			while not held.is_empty() and _room(name) > 0:
				var h: Dictionary = held.pop_front()
				_spawn_native(name, h["entry"], int(h["wave"]))
		if queue.is_empty():
			return
		spawn_timer += dt
		var interval := float(waves.get("group_interval", 0.7))
		while spawn_timer >= interval and not queue.is_empty():
			spawn_timer -= interval
			var room := maxi(_room("rouge") - (team["rouge"]["backlog"] as Array).size(),
				_room("bleu") - (team["bleu"]["backlog"] as Array).size())
			if room <= 0:
				break
			var first: Dictionary = queue[0]
			var size := 1 if bool(first["elite"]) else rng_spawns.int_range(1, int(waves.get("group_size_max", 4)))
			size = mini(size, room)
			var placed := 0
			while placed < size and not queue.is_empty():
				var entry: Dictionary = queue[0]
				if placed > 0 and (bool(entry["elite"]) or str(entry["type"]) != str(first["type"])):
					break
				queue.pop_front()
				for name: String in TEAMS:
					if _room(name) > 0 and (team[name]["backlog"] as Array).is_empty():
						_spawn_native(name, entry)
					else:
						(team[name]["backlog"] as Array).append({"entry": entry, "wave": wave})
				placed += 1

	# --- Envois (vraies règles : `PvpMatchState.try_send`) -------------------------------------------
	func _sends() -> void:
		var cycle: Array = model.get("send_cycle", [])
		if cycle.is_empty() or wave < 1:
			return
		for name: String in TEAMS:
			var tm: Dictionary = team[name]
			if t - float(tm["last_send"]) < float(deb.get("troll_cooldown_s", 10.0)):
				continue
			var target := Rules.other(name)
			var room := _room(target) if bool((ctx["rules"] as Dictionary).get("send_room", true)) else -1
			var why := {}
			for k in cycle.size():
				var kind := str(cycle[(int(tm["cursor"]) + k) % cycle.size()])
				var r: Dictionary = state.try_send(name, kind, t, wave, room)
				if not bool(r["ok"]):
					why[str(r.get("reason", ""))] = true
					if k == cycle.size() - 1:
						# secondes où l'équipe voulait envoyer et n'a rien pu envoyer, par motif (hors manque de Rancune)
						for key: String in ["full", "cap"]:
							if why.has(key):
								tm["refused_" + key] = float(tm["refused_" + key]) + dt
					continue
				tm["cursor"] = int(tm["cursor"]) + k + 1
				tm["last_send"] = t
				tm["spent"] = float(tm["spent"]) + float(r["price"])
				tm["sends"] = int(tm["sends"]) + 1
				var entries := Rules.send_entries(kind, int(r["units"]), deb)
				for i in maxi(int(r["units"]) - entries.size(), 0):
					state.release_sent(name)
				var share := float(r["price"]) / float(maxi(entries.size(), 1))
				for e: Dictionary in entries:
					(team[target]["enemies"] as Array).append(_make_enemy(e, name, share, int(r.get("tier", 0))))
				break

	## Pétards : ils explosent seuls après `petard_life_s` (aucun kill : ni Rancune ni prime ; la place est rendue).
	func _petards() -> void:
		var life := float(model.get("petard_life_s", 6.0))
		for name: String in TEAMS:
			var list: Array = team[name]["enemies"]
			for i in range(list.size() - 1, -1, -1):
				var e: Dictionary = list[i]
				if bool(e["petard"]) and t - float(e["born"]) >= life:
					list.remove_at(i)
					_enemy_gone(name, e, false)

	func _enemy_gone(name: String, e: Dictionary, killed: bool) -> void:
		if str(e["sent_by"]) != "":
			if killed:
				state.on_sent_killed(str(e["sent_by"]), float(e["share"]), int(e["tier"]))
			else:
				state.release_sent(str(e["sent_by"]))
			return
		var value := 0.0
		if killed:
			state.add_kill(name, float(e["xp"]), bool(e["elite"]), t - float(e["born"]))
			value = float(e["xp"]) * (float(deb.get("rancune_elite_mult", 8.0)) if bool(e["elite"]) else 1.0)
		var track: Dictionary = team[name]["track"]
		if not track.has(int(e["wave"])):
			return
		var tr: Dictionary = track[int(e["wave"])]
		tr["alive"] = maxi(int(tr["alive"]) - 1, 0)
		tr["sum"] = float(tr["sum"]) + value
		if int(tr["alive"]) == 0 and queue.is_empty() and (team[name]["backlog"] as Array).is_empty() \
				and not bool(tr["done"]) and wave == int(e["wave"]):
			tr["done"] = true
			var before := float(state.rancune[name])
			state.add_clean_wave(name, float(tr["sum"]), t - float(tr["start"]))
			if float(state.rancune[name]) > before:
				team[name]["clean"] = int(team[name]["clean"]) + 1

	# --- Nettoyage de sa moitié ----------------------------------------------------------------------
	func _clear_half(name: String) -> void:
		var tm: Dictionary = team[name]
		var home := _present(name, "home")
		var list: Array = tm["enemies"]
		if home == 0 or list.is_empty():
			tm["kill_credit"] = minf(float(tm["kill_credit"]), 1.0)
			return
		var p := _profile(name)
		var busy := float(model.get("defender_clear_share", 0.4)) if _present(Rules.other(name), "away") > 0 else 1.0
		var pool := _dps(name) * float(p["clear_eff"]) * float(home) * busy * dt
		tm["kill_credit"] = minf(float(tm["kill_credit"]) + float(p["kills_per_s"]) * float(home) * busy * dt,
			float(p["kills_per_s"]) * float(home) * 2.0)
		while pool > 0.0 and not list.is_empty() and float(tm["kill_credit"]) >= 1.0:
			var e: Dictionary = list[0]
			var hit := minf(pool, float(e["hp"]))
			e["hp"] = float(e["hp"]) - hit
			pool -= hit
			if float(e["hp"]) <= 0.0:
				list.pop_front()
				tm["kill_credit"] = float(tm["kill_credit"]) - 1.0
				_enemy_gone(name, e, true)

	# --- Morts : monstres chez soi, duels pendant une invasion -----------------------------------------
	func _duels_and_deaths() -> void:
		for name: String in TEAMS:
			var p := _profile(name)
			var pressure := float((team[name]["enemies"] as Array).size()) / float(model.get("ref_alive", 12.0))
			var home_risk := float(p["death_per_min"]) / 60.0 * pressure * dt
			for h: Dictionary in team[name]["heroes"]:
				if bool(h["alive"]) and str(h["loc"]) == "home" and rng.float01() < home_risk:
					_kill_hero(name, h)
		for name: String in TEAMS:   # moitié de `name` : ses défenseurs contre les envahisseurs adverses
			var foe := Rules.other(name)
			var defenders := _present(name, "home")
			var invaders := _present(foe, "away")
			if invaders == 0:
				continue
			var ttk := float(model.get("duel_ttk_s", 9.0))
			var ratio := float(_profile(name)["duel"]) / float(_profile(foe)["duel"])
			var harass := float((team[name]["enemies"] as Array).size()) * float(model.get("monster_harass_per_s", 0.0006))
			var invader_risk := (float(defenders) / float(invaders) * ratio / ttk + harass) * dt
			var defender_risk := (float(invaders) / float(maxi(defenders, 1)) / ratio / ttk) * dt
			for h: Dictionary in team[foe]["heroes"]:
				if bool(h["alive"]) and str(h["loc"]) == "away" and t >= float(h["arrive_at"]) and rng.float01() < invader_risk:
					_kill_hero(foe, h)
			if defenders > 0:
				for h: Dictionary in team[name]["heroes"]:
					if bool(h["alive"]) and str(h["loc"]) == "home" and rng.float01() < defender_risk:
						_kill_hero(name, h)

	# --- Boss commun ------------------------------------------------------------------------------------
	func _centre_boss() -> void:
		if boss.is_empty():
			return
		var risk := float(model.get("boss_death_per_s", 0.004)) * dt
		# les deux équipes frappent pendant le même pas : dégâts ramenés aux PV restants au prorata, et dernier coup tiré
		# au prorata des dégâts du pas (aucun avantage à l'équipe traitée en premier)
		var want := {"rouge": _dps("rouge") * float(_present("rouge", "centre")) * dt,
			"bleu": _dps("bleu") * float(_present("bleu", "centre")) * dt}
		var total := float(want["rouge"]) + float(want["bleu"])
		if total > 0.0:
			var scale := minf(1.0, float(boss["hp"]) / total)
			for name: String in TEAMS:
				(boss["damage"] as Dictionary)[name] = float(boss["damage"][name]) + float(want[name]) * scale
			boss["hp"] = float(boss["hp"]) - total * scale
			boss["last"] = "rouge" if rng.float01() < float(want["rouge"]) / total else "bleu"
		for name: String in TEAMS:
			for h: Dictionary in team[name]["heroes"]:
				if bool(h["alive"]) and str(h["loc"]) == "centre" and t >= float(h["arrive_at"]) and rng.float01() < risk:
					_kill_hero(name, h)
		if float(boss["hp"]) > 0.0001:
			return
		var who := Rules.centre_boss_winner(boss["damage"], str(boss["last"]), deb)
		if who != "":
			var lead := Eco.lead_index(_ratio("rouge") * 100.0, _ratio("bleu") * 100.0, float(_level("rouge")),
				float(_level("bleu")), deb) * (1.0 if who == "rouge" else -1.0)
			var reward := Rules.centre_boss_reward(Eco.scale(maxi(wave, 1), waves), int(state.tier[who]), lead, deb)
			state.rancune[who] = float(state.rancune[who]) + float(reward["rancune"])
			team[who]["hp"] = minf(max_hp, float(team[who]["hp"]) + float(reward["repair"]) * max_hp)
		bosses.append({"slot": boss["slot"], "killed": true, "winner": who, "seconds": t - float(boss["born"]),
			"partial": {"rouge": 0.0, "bleu": 0.0}})
		boss = {}
		for name: String in TEAMS:   # le boss tombé, ceux de la fosse finissent la Brèche en invasion
			for h: Dictionary in team[name]["heroes"]:
				if str(h["loc"]) == "centre":
					h["loc"] = "away"
					h["arrive_at"] = t + float(model.get("travel_s", 7.0)) * 0.5

	func _boss_withdraws() -> void:
		var paid := Rules.centre_boss_partial(boss["damage"], float(boss["max"]), Eco.scale(maxi(wave, 1), waves), deb)
		for name: String in TEAMS:
			state.rancune[name] = float(state.rancune[name]) + float(paid[name])
		bosses.append({"slot": boss["slot"], "killed": false, "winner": "", "seconds": t - float(boss["born"]),
			"partial": paid})
		boss = {}

	# --- Foreuses : débordement (F-P9), coups d'envahisseurs (F-P10), coque --------------------------------
	func _lose(name: String, loss: float, key: String) -> void:
		var tm: Dictionary = team[name]
		var after := Rules.apply_loss(float(tm["hp"]), loss, max_hp, t, deb)
		tm[key] = float(tm[key]) + float(tm["hp"]) - after
		tm["hp"] = after
		if after <= 0.0 and not fell_at.has(name):
			fell_at[name] = t

	func _overflow(name: String) -> void:
		var weighted := 0.0
		for e: Dictionary in team[name]["enemies"]:
			weighted += float(e["weight"])
		var since := t - float((deb.get("end", {}) as Dictionary).get("sudden_death_s", 1200.0))
		var loss := Rules.overflow_loss_per_s(weighted, sudden, deb, since) * dt
		if loss > 0.0:
			_lose(name, loss, "overflow_loss")

	func _foreuse_hits(name: String) -> void:
		if not bool(breach["open"]):
			return
		var invaders := _present(Rules.other(name), "away")
		if invaders == 0:
			return
		var defended := _present(name, "home") > 0
		var f: Dictionary = deb.get("foreuse", {})
		var uptime := float(model.get("foreuse_uptime_fought" if defended else "foreuse_uptime_free", 0.5))
		var hits := float(invaders) * float(f.get("hits_per_s", 3)) * uptime * dt
		_lose(name, hits * Rules.hero_hit_loss(defended, deb), "hit_loss")

	func _check_end(timeout_s: float) -> void:
		var verdict := Rules.fall_verdict(fell_at, t, deb)
		if bool(verdict["decided"]):
			over = true
			winner = str(verdict["winner"])
			reason = "sudden" if sudden else "foreuse"
		elif t >= timeout_s:
			over = true
			winner = Rules.winner_on_timeout(_ratio("rouge"), _ratio("bleu"))
			reason = "timeout"
