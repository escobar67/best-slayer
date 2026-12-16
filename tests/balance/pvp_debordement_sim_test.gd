extends GdUnitTestSuite
## Équilibrage du Débordement par simulation (Story PVP-LOT2, GDD multijoueur-pvp.md D2, F-P9, Tuning Knobs). Le
## simulateur de règles `tools/balance/pvp/debordement_sim.gd` joue des parties à graine fixe avec les réglages livrés
## (`pvp.json`) et le modèle d'équipes (`modele_equipes.json`, lu sur disque : d'où ce dossier). Chaque test prouve une
## propriété de la fin de partie ; l'étude chiffrée complète est dans `tools/balance/pvp/RESULTATS.md`.

const Sim := preload("res://tools/balance/pvp/debordement_sim.gd")

## Graine et tailles de lot : fixes, pour un résultat identique à chaque lancement.
const FIRST_SEED := 1
const LEAD_GAMES := 16
const GAMES := 12
const LEAD_HP := 300.0
const MIN_9 := 540.0
const MIN_15 := 900.0
const MIN_17 := 1020.0
const MIN_19 := 1140.0

var ctx: Dictionary


func before() -> void:
	ctx = Sim.load_context()


func _medium(invade_rouge: String, invade_bleu: String, game_seed := FIRST_SEED) -> Dictionary:
	return {"seed": game_seed, "rouge": {"profile": "moyen", "invade": invade_rouge},
		"bleu": {"profile": "moyen", "invade": invade_bleu}}


func test_same_seed_gives_the_same_match() -> void:
	var setup := {"seed": 7, "rouge": {"profile": "moyen", "invade": "un"}, "bleu": {"profile": "fort", "invade": "deux"}}
	var a := Sim.play(ctx, setup)
	assert_str(JSON.stringify(Sim.play(ctx, setup))).is_equal(JSON.stringify(a))
	setup["seed"] = 8
	assert_str(JSON.stringify(Sim.play(ctx, setup))).is_not_equal(JSON.stringify(a))


# L'avance acquise compte : 300 PV de Foreuse d'avance à l'entrée en mort subite → victoire dans ≥ 65 % des parties,
# quel que soit le côté (le modèle est symétrique : la même avance donnée à bleu renverse le résultat).
func test_a_300_hp_lead_at_sudden_death_wins_at_least_65_percent() -> void:
	var at := float(ctx["deb"]["end"]["sudden_death_s"])
	var red := Sim.batch(ctx, "moyen", "moyen", LEAD_GAMES, FIRST_SEED, "mixte", "mixte", {"at_s": at, "team": "rouge", "hp": LEAD_HP})
	var blue := Sim.batch(ctx, "moyen", "moyen", LEAD_GAMES, FIRST_SEED, "mixte", "mixte", {"at_s": at, "team": "bleu", "hp": LEAD_HP})
	assert_float(float(red["rouge_wins"])).is_greater_equal(0.65)
	assert_float(1.0 - float(blue["rouge_wins"]) - float(blue["draws"])).is_greater_equal(0.65)


# Sans avance, deux équipes qui ne font rien (personne n'envahit) finissent à égalité ou presque : l'usure de mort subite
# est la même pour les deux, elle ne désigne pas un vainqueur au hasard de l'ordre de traitement.
func test_sudden_death_wear_is_the_same_for_both_teams() -> void:
	var r := Sim.play(ctx, _medium("aucun", "aucun", 3))
	assert_str(str(r["reason"])).is_equal("sudden")
	assert_float(absf(float(r["ratio"]["rouge"]) - float(r["ratio"]["bleu"]))).is_less(0.15)


# Cibles des parties égales : médiane entre 17 et 19 min, 2e boss commun (17:30) atteint dans ≥ 60 % des parties,
# moins de 10 % décidées au chronomètre.
func test_equal_medium_games_end_between_17_and_19_minutes_after_the_second_boss() -> void:
	var s := Sim.batch(ctx, "moyen", "moyen", GAMES, FIRST_SEED)
	assert_float(float(s["median_s"])).is_between(MIN_17, MIN_19)
	assert_float(float(s["boss2_reached"])).is_greater_equal(0.6)
	assert_float(float(s["timeout"])).is_less(0.1)


func test_equal_strong_games_do_not_reach_the_final_clock() -> void:
	var s := Sim.batch(ctx, "fort", "fort", GAMES, FIRST_SEED)
	assert_float(float(s["median_s"])).is_between(MIN_17, MIN_19)
	assert_float(float(s["timeout"])).is_less(0.1)


# Cible : forte contre faible → fin entre 9 et 15 min, toujours gagnée par l'équipe forte.
func test_strong_against_weak_ends_between_9_and_15_minutes() -> void:
	var s := Sim.batch(ctx, "fort", "faible", GAMES, FIRST_SEED)
	assert_float(float(s["median_s"])).is_between(MIN_9, MIN_15)
	assert_float(float(s["rouge_wins"])).is_equal(1.0)


# Une mort seule ne fait pas perdre la Foreuse : en mort subite, la partie jouée la plus défavorable (les deux héros
# d'une équipe absents toute une Brèche, « deux » contre « aucun ») ne fait jamais tomber une Foreuse en moins de temps
# que ne le permet le plafond de perte par seconde.
func test_a_drill_never_falls_faster_than_the_sudden_death_cap_allows() -> void:
	var f: Dictionary = ctx["deb"]["foreuse"]
	var cap_per_s := float(f["sudden_cap_per_min"]) * float(f["health"]) / 60.0
	var hits_per_s := 2.0 * float(f["hits_per_s"]) * float(f["hero_hit_loss"])   # deux envahisseurs sans défense
	for game_seed in [1, 2, 3, 4]:
		var r := Sim.play(ctx, _medium("deux", "aucun", game_seed))
		if str(r["reason"]) != "sudden":
			continue
		var at := float(ctx["deb"]["end"]["sudden_death_s"])
		for team: String in Sim.TEAMS:
			if float(r["ratio"][team]) > 0.0:
				continue
			var lost := float(r["ratio_at_sudden"][team]) * float(f["health"])
			assert_float(float(r["t_end"]) - at).is_greater_equal(lost / (cap_per_s + hits_per_s) - 1.0)


# Boss commun : deux héros moyens qui y vont seuls le tuent dans la Brèche, en 25 à 30 s depuis son ouverture.
func test_two_medium_heroes_kill_the_centre_boss_in_25_to_30_seconds() -> void:
	var killed := 0
	var seen := 0
	var seconds: Array[float] = []
	for game_seed in [1, 2, 3, 4, 5, 6]:
		var r := Sim.play(ctx, _medium("deux", "aucun", game_seed))
		for b: Dictionary in r["bosses"]:
			seen += 1
			if bool(b["killed"]):
				killed += 1
				seconds.append(float(b["seconds"]))
	seconds.sort()
	assert_int(seen).is_greater_equal(6)
	assert_float(float(killed) / float(seen)).is_greater_equal(0.75)
	assert_float(Sim.quantile(seconds, 0.5)).is_between(25.0, 30.0)
	assert_float(Sim.quantile(seconds, 0.5)).is_less(float(ctx["deb"]["breaches"]["duration_s"]))


# Le simulateur suit le jeu : pendant la pause entre deux vagues rien ne sort (ni file commune, ni monstres retenus).
func test_nothing_spawns_during_the_break_between_two_waves() -> void:
	var g := Sim._Game.new()
	g.start(ctx, {"seed": 5, "rouge": {"profile": "faible", "invade": "aucun"}, "bleu": {"profile": "faible", "invade": "aucun"}})
	var natives := func() -> int:
		var born := 0
		for name: String in Sim.TEAMS:
			for e: Dictionary in g.team[name]["enemies"]:
				if str(e["sent_by"]) == "" and is_equal_approx(float(e["born"]), g.t):
					born += 1
		return born
	var breaks := 0
	while g.t < 700.0 and not g.over:
		g.step()
		if g.wave >= 1 and g._in_break():
			breaks += 1
			assert_int(int(natives.call())).is_equal(0)
			assert_int(g.queue.size()).is_equal(0)
	assert_int(breaks).is_greater(20)


# File retenue bornée à une vague de retard, et un retenu sort avec les PV de sa vague d'origine (comme le jeu :
# `wave_manager.gd > _trim_versus_backlog`, `_spawn_enemy`).
func test_held_monsters_are_bounded_and_keep_their_wave_health() -> void:
	var g := Sim._Game.new()
	g.start(ctx, {"seed": 2, "rouge": {"profile": "fort", "invade": "aucun"}, "bleu": {"profile": "fort", "invade": "aucun"}})
	while g.wave < 3 or g._in_break():
		g.step()
	var faucheur := {"type": "faucheur", "elite": false, "affix": ""}
	var held: Array = g.team["bleu"]["backlog"]
	assert_int(held.size()).is_equal(0)
	# un retenu de la vague d'avant sort maintenant, avec les PV de la vague d'avant
	held.append({"entry": faucheur, "wave": g.wave - 1})
	var before: int = (g.team["bleu"]["enemies"] as Array).size()
	g._spawning()
	var out: Dictionary = (g.team["bleu"]["enemies"] as Array)[before]
	var base := float(ctx["enemies"]["types"]["faucheur"]["health"])
	assert_int(int(out["wave"])).is_equal(g.wave - 1)
	assert_float(float(out["hp"])).is_equal_approx(base * Sim.WaveComposer.health_multiplier(g.wave - 1, ctx["waves"], Sim.TEAM_SIZE), 0.001)
	assert_float(float(out["hp"])).is_less(base * Sim.WaveComposer.health_multiplier(g.wave, ctx["waves"], Sim.TEAM_SIZE))
	# à la fin de la vague : le retenu de la vague d'avant est abandonné, celui de la vague en cours reste dû
	var current := g.wave
	g.team["bleu"]["backlog"] = [{"entry": faucheur, "wave": current - 1}, {"entry": faucheur, "wave": current}]
	g.team["bleu"]["enemies"] = []
	for i in 40:
		(g.team["bleu"]["enemies"] as Array).append(g._make_enemy(faucheur))   # moitié pleine : rien ne sort
	while not g._in_break():
		g.step()
		for i in maxi(40 - (g.team["bleu"]["enemies"] as Array).size(), 0):
			(g.team["bleu"]["enemies"] as Array).append(g._make_enemy(faucheur))
	assert_int(g.wave).is_equal(current)
	var kept: Array = g.team["bleu"]["backlog"]
	assert_bool(kept.all(func(h: Dictionary) -> bool: return int(h["wave"]) == current)).is_true()
	assert_int(kept.size()).is_greater_equal(1)
	assert_int(int(g.team["bleu"]["dropped"])).is_equal(1)


func test_curve_and_quantile_helpers() -> void:
	assert_float(Sim.curve([[0.0, 10.0], [10.0, 30.0]], 5.0)).is_equal(20.0)
	assert_float(Sim.curve([[0.0, 10.0], [10.0, 30.0]], 20.0)).is_equal(50.0)
	var list: Array[float] = [1.0, 2.0, 3.0, 4.0, 5.0]
	assert_float(Sim.quantile(list, 0.5)).is_equal(3.0)
	assert_float(Sim.quantile([] as Array[float], 0.5)).is_equal(0.0)
