extends GdUnitTestSuite
## Équilibrage : courbes de puissance par héros, solo (GDD Multijoueur PVE, A1, B10, CA-16, F13).
## Modèle : `tests/balance/balance_model.gd` (Failles, Autels, forge, Uniques comptés ; vrai code des offres et des stats).

const BalanceModel := preload("res://tests/balance/balance_model.gd")
const GameData := preload("res://src/core/game_data.gd")

const SEEDS := 40
## CA-16 : à build moyen réel et 20 min, DPS de chaque héros rapporté au Fantassin dans la bande « boss » de son rôle.
const PARITY_MINUTE := 20.0
## Tolérance autour des bandes du profil par rôle à 20 min (objets et niveaux).
const PROFILE_DRIFT := 0.1
## Écarts connus au 2026-12-02 (liste EXACTE) : à 20 min le modèle voit Demain-9 sous sa bande (ses objets la font moins
## monter que le Fantassin) ; à traiter par les objets (rapport production/qa/equilibrage-roles-2026-12-02.md).
## 2026-12-03 (Faille Instable, décision de Juan David) : Sévère était déjà à ×0.99 pour une bande 0.80-0.90 (limite
## 1.00 avec la tolérance) ; un 5e événement rebat les tirages des 40 graines (l'or des coffres n'y change rien,
## vérifié à 0) et le passe à ×1.07. Écart réel du kit, noté comme connu ; le réglage de Sévère reste à faire.
## 2026-12-09 (banc du 2026-12-08 sur les kits corrigés par l'audit des héros : Éventail, Sceau, Consumé) : le modèle
## recalé met Sévère à ×0.99, de nouveau à la limite de sa bande sans la dépasser ; seul Demain-9 reste hors bande.
const KNOWN_LATE_GAPS := {"demain_9": "bas"}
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


## CA-16 (B10), profil par rôle (décision de Juan David, 2026-12-02) : à 20 min, build moyen réel, le DPS sur cible
## unique de chaque héros rapporté à celui du Fantassin reste dans la bande « boss » de son rôle élargie de
## PROFILE_DRIFT (les objets n'agissent pas pareil sur chaque kit), sauf les écarts connus (liste EXACTE). Avant : tous
## les héros à ±15 % de la moyenne.
func test_hero_damage_at_twenty_minutes_follows_role_profile() -> void:
	var profile: Dictionary = GameData.get_domain("hero_roles")["damage_profile"]
	var dps := {}
	for hero: String in BalanceModel.HEROES:
		dps[hero] = BalanceModel.mean(BalanceModel.runs(hero, BalanceModel.MOYEN_REEL, SEEDS), PARITY_MINUTE, "dps")
	var ref := float(dps["fantassin"])
	var report: Array[String] = []
	var gaps := {}
	for hero: String in BalanceModel.HEROES:
		var ratio := float(dps[hero]) / ref
		var role := str(GameData.get_domain("hero_%s" % hero).get("role_id", ""))
		var band: Array = ((profile["roles"] as Dictionary).get(role, {}) as Dictionary).get("boss", [1.0, 1.0])
		report.append("%s %.0f (×%.2f, rôle %.2f-%.2f)" % [hero, dps[hero], ratio, band[0], band[1]])
		if ratio < float(band[0]) - PROFILE_DRIFT:
			gaps[hero] = "bas"
		elif ratio > float(band[1]) + PROFILE_DRIFT:
			gaps[hero] = "haut"
	print("[balance] profil à 20 min, moyen réel : %s" % ", ".join(report))
	assert_dict(gaps).override_failure_message("Écarts : %s (%s)" % [gaps, ", ".join(report)]).is_equal(KNOWN_LATE_GAPS)
