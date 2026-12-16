extends GdUnitTestSuite
## Équilibrage du Débordement par simulation (Story PVP-LOT2, GDD multijoueur-pvp.md D2, Tuning Knobs) : le simulateur
## de règles `tools/balance/pvp/debordement_sim.gd` joue un petit lot de parties à graine fixe avec les réglages livrés
## (`pvp.json`) et vérifie les fourchettes visées. Lot réduit pour rester rapide ; l'étude complète (240 parties) est
## dans `tools/balance/pvp/RESULTATS.md`. Fourchettes plus larges que les cibles : petit échantillon.

const Sim := preload("res://tools/balance/pvp/debordement_sim.gd")

## Graine et taille du lot : fixes, pour un résultat identique à chaque lancement.
const FIRST_SEED := 1
const GAMES := 12
const PAIR_GAMES := 10
const MIN_15 := 900.0
const MIN_9 := 540.0

var ctx: Dictionary


func before() -> void:
	ctx = Sim.load_context()


func test_same_seed_gives_the_same_match() -> void:
	var setup := {"seed": 7, "rouge": {"profile": "moyen", "invade": "un"}, "bleu": {"profile": "fort", "invade": "deux"}}
	var a := Sim.play(ctx, setup)
	var b := Sim.play(ctx, setup)
	assert_str(JSON.stringify(a)).is_equal(JSON.stringify(b))
	setup["seed"] = 8
	assert_str(JSON.stringify(Sim.play(ctx, setup))).is_not_equal(JSON.stringify(a))


func test_a_match_always_ends_with_a_coherent_result() -> void:
	var r := Sim.play(ctx, {"seed": 3, "rouge": {"profile": "moyen", "invade": "aucun"},
		"bleu": {"profile": "moyen", "invade": "aucun"}})
	assert_bool(["foreuse", "sudden", "timeout"].has(str(r["reason"]))).is_true()
	assert_float(float(r["t_end"])).is_less_equal(float(ctx["deb"]["end"]["timeout_s"]))
	for team: String in Sim.TEAMS:
		assert_float(float(r["ratio"][team])).is_between(0.0, 1.0)
	if str(r["reason"]) != "timeout" and str(r["winner"]) != "":
		assert_float(float(r["ratio"][Sim.Rules.other(str(r["winner"]))])).is_equal(0.0)


# Cible : équipes égales → une Foreuse tombe entre 15 et 20 min dans ≥ 60 % des parties, < 10 % finies aux %.
func test_equal_medium_teams_see_a_drill_fall_between_15_and_20_minutes() -> void:
	var s := Sim.batch(ctx, "moyen", "moyen", GAMES, FIRST_SEED)
	assert_float(float(s["in_15_20"])).is_greater_equal(0.6)
	assert_float(float(s["timeout"])).is_less_equal(0.1)
	assert_float(float(s["median_s"])).is_between(MIN_15, float(ctx["deb"]["end"]["timeout_s"]))


func test_equal_strong_teams_do_not_stall_until_the_final_clock() -> void:
	var s := Sim.batch(ctx, "fort", "fort", GAMES, FIRST_SEED)
	assert_float(float(s["in_15_20"])).is_greater_equal(0.6)
	assert_float(float(s["timeout"])).is_less_equal(0.25)


func test_equal_weak_teams_mostly_last_until_15_minutes() -> void:
	var s := Sim.batch(ctx, "faible", "faible", GAMES, FIRST_SEED)
	assert_float(float(s["in_15_20"])).is_greater_equal(0.5)
	assert_float(float(s["timeout"])).is_equal(0.0)
	assert_float(float(s["p10_s"])).is_greater_equal(MIN_9)


# Cible : forte contre faible → fin entre 9 et 15 min, gagnée par l'équipe forte.
func test_strong_against_weak_ends_between_9_and_15_minutes() -> void:
	var s := Sim.batch(ctx, "fort", "faible", GAMES, FIRST_SEED)
	assert_float(float(s["median_s"])).is_between(MIN_9, MIN_15)
	assert_float(float(s["in_9_15"])).is_greater_equal(0.7)
	assert_float(float(s["rouge_wins"])).is_greater_equal(0.9)


# Cible : aucune stratégie d'invasion dominante entre équipes moyennes (aucune ne gagne presque toujours ni jamais).
func test_no_invasion_strategy_dominates_between_medium_teams() -> void:
	for pair: Array in [["deux", "un"], ["deux", "aucun"], ["un", "aucun"]]:
		var s := Sim.batch(ctx, "moyen", "moyen", PAIR_GAMES, FIRST_SEED, str(pair[0]), str(pair[1]))
		var decided := 1.0 - float(s["draws"])
		assert_float(float(s["rouge_wins"])).override_failure_message("%s contre %s : %.0f %% de victoires" % [
			pair[0], pair[1], float(s["rouge_wins"]) * 100.0]).is_between(0.2 * decided, 0.8 * decided)


# Cible : boss commun tuable en 30 à 40 s par deux héros moyens de l'époque (hors trajet), donc dans la Brèche.
func test_centre_boss_takes_two_medium_heroes_30_to_40_seconds() -> void:
	var window := float(ctx["deb"]["breaches"]["duration_s"])
	for slot in (ctx["deb"]["boss_breaches_s"] as Array).size():
		var seconds := Sim.boss_kill_seconds(ctx, "moyen", slot, 2)
		assert_float(seconds).is_between(30.0, 40.0)
		assert_float(seconds).is_less(window)


func test_curve_and_quantile_helpers() -> void:
	assert_float(Sim.curve([[0.0, 10.0], [10.0, 30.0]], 5.0)).is_equal(20.0)
	assert_float(Sim.curve([[0.0, 10.0], [10.0, 30.0]], 20.0)).is_equal(50.0)
	var list: Array[float] = [1.0, 2.0, 3.0, 4.0, 5.0]
	assert_float(Sim.quantile(list, 0.5)).is_equal(3.0)
	assert_float(Sim.quantile([] as Array[float], 0.5)).is_equal(0.0)
