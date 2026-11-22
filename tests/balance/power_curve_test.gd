extends GdUnitTestSuite
## Équilibrage : courbes de puissance par héros, solo (GDD Multijoueur PVE, A1, B10, CA-16, F13).
## Modèle : `tests/balance/balance_model.gd` (Failles, Autels, forge, Uniques comptés ; vrai code des offres et des stats).

const BalanceModel := preload("res://tests/balance/balance_model.gd")

const SEEDS := 40
## CA-16 : à build moyen réel et 20 min, DPS de chaque héros dans [0,85 ; 1,15] × moyenne des quatre.
const PARITY_MINUTE := 20.0
const PARITY_LOW := 0.85
const PARITY_HIGH := 1.15
const REPORT_MINUTES: Array[float] = [5.0, 10.0, 15.0, 20.0, 25.0]


## Observation : tableau DPS / EHP par héros et par build (copié dans le GDD, A1 et F13).
func test_power_curves_report_prints_every_hero_and_build() -> void:
	for hero: String in BalanceModel.HEROES:
		for policy: String in [BalanceModel.MOYEN_TEST, BalanceModel.MOYEN_REEL, BalanceModel.OPTIMISE]:
			var runs := BalanceModel.runs(hero, policy, SEEDS)
			var cells: Array[String] = []
			for m: float in REPORT_MINUTES:
				cells.append("%d min %.0f (p90 %.0f) / %.0f" % [int(m), BalanceModel.mean(runs, m, "dps"),
					BalanceModel.quantile(runs, m, "dps", 0.9), BalanceModel.mean(runs, m, "ehp")])
			print("[balance] %s %s | %s | 20 min : objets %.1f, Uniques %.2f, Failles %.1f, Autels %.1f, forge %.1f" % [
				hero, policy, " | ".join(cells), BalanceModel.mean(runs, 20.0, "items"),
				BalanceModel.mean(runs, 20.0, "uniques"), BalanceModel.mean(runs, 20.0, "rifts"),
				BalanceModel.mean(runs, 20.0, "altars"), BalanceModel.mean(runs, 20.0, "forge_rank")])
			assert_float(BalanceModel.mean(runs, 20.0, "dps")).is_greater(0.0)


## CA-16 (B10) : parité des héros à 20 min, build moyen réel.
func test_hero_parity_at_twenty_minutes_stays_within_band() -> void:
	var dps := {}
	var total := 0.0
	for hero: String in BalanceModel.HEROES:
		dps[hero] = BalanceModel.mean(BalanceModel.runs(hero, BalanceModel.MOYEN_REEL, SEEDS), PARITY_MINUTE, "dps")
		total += float(dps[hero])
	var avg := total / float(BalanceModel.HEROES.size())
	var report: Array[String] = []
	for hero: String in BalanceModel.HEROES:
		report.append("%s %.0f (×%.2f)" % [hero, dps[hero], float(dps[hero]) / avg])
	print("[balance] parité 20 min, moyen réel : %s, moyenne %.0f" % [", ".join(report), avg])
	for hero: String in BalanceModel.HEROES:
		assert_float(float(dps[hero]) / avg).override_failure_message("%s hors parité : %s" % [hero, ", ".join(report)]).is_between(PARITY_LOW, PARITY_HIGH)
