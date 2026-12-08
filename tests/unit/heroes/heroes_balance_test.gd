extends GdUnitTestSuite
## Couvre : GDD Héros & compétences R6, R7, F1 — CA-10 (bandes de stats par rôle) et CA-09 (score de puissance).
## Story heros-et-competences-004.

const HeroPower := preload("res://src/gameplay/player/hero_power.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const GameData := preload("res://src/core/game_data.gd")

## Profil de dégâts par rôle (décision de Juan David, 2026-12-02) : écarts connus, à garder EXACTS (le test échoue si un
## autre écart apparaît ou si l'un d'eux disparaît : le retirer alors). Banc relancé le 2026-12-08 (meute qui converge,
## vraie vague chronométrée, axe « wave » = vitesse de nettoyage, `roles.json > damage_profile > wave_metric`) :
## Brèche, Rempart, nettoie la vague 1,7 fois plus vite que le Fantassin pour 0,9 à 1,0 visé (finisher de zone) ;
## Sévère, Arcaniste, fait 0,79 du Fantassin sur boss pour 0,8 visé (son nettoyage, 1,28, est dans la bande).
## Rien n'est changé dans les kits : ces écarts sont à trancher par Juan David.
const KNOWN_PROFILE_GAPS := {"breche": ["wave"], "severe": ["boss"]}


func _roles() -> Dictionary:
	return GameData.get_domain("hero_roles")


func _crit_damage() -> float:
	return float(GameData.get_domain("stats")["stats"]["crit_damage"]["base"])


func _score(id: String) -> float:
	var cfg: Dictionary = _roles()["power"]
	return HeroPower.power_score(Roster.data(id), Roster.data(str(cfg["reference_hero"])), cfg, _crit_damage())


## CA-10 : chaque fiche est dans les bandes de son rôle.
func test_every_hero_sheet_is_inside_its_role_bands() -> void:
	for id in Roster.IDS:
		var violations := HeroPower.role_violations(Roster.data(id), _roles()["roles"])
		assert_array(violations).override_failure_message("\n".join(violations)).is_empty()


func test_out_of_band_stat_is_reported_with_hero_and_stat() -> void:
	var data := (Roster.data("fantassin") as Dictionary).duplicate(true)
	data["stats"]["max_health"] = 150.0
	var violations := HeroPower.role_violations(data, _roles()["roles"])
	assert_int(violations.size()).is_equal(1)
	assert_str(violations[0]).contains("fantassin").contains("max_health")


func test_unknown_role_is_reported() -> void:
	var data := (Roster.data("fantassin") as Dictionary).duplicate(true)
	data["role_id"] = "barde"
	assert_array(HeroPower.role_violations(data, _roles()["roles"])).is_not_empty()


## F1, référence : EHP_ref = 100 / (1 − 10/110) = 110 et P(Fantassin) = 1.
func test_reference_hero_scores_exactly_one() -> void:
	assert_float(HeroPower.effective_health(Roster.data("fantassin")["stats"])).is_equal_approx(110.0, 0.001)
	assert_float(_score("fantassin")).is_equal_approx(1.0, 0.0001)


## F1, exemple du GDD : Rempart à 180 PV et 35 armure. Le GDD annonce ≈ 277, mais sa propre formule donne
## 180 / (1 − 35/135) ≈ 243 (277 correspondrait à 35 % de réduction) : le test suit la formule.
func test_rampart_example_effective_health() -> void:
	assert_float(HeroPower.effective_health({"max_health": 180.0, "armor": 35.0})).is_equal_approx(243.0, 0.5)


func test_control_bonus_raises_the_score() -> void:
	var cfg: Dictionary = _roles()["power"]
	var ref: Dictionary = Roster.data("fantassin")
	var data := ref.duplicate(true)
	data["balance"]["control_bonus"] = 0.05
	assert_float(HeroPower.power_score(data, ref, cfg, _crit_damage())).is_equal_approx(1.05, 0.0001)


## CA-09 : F1 est INDICATIF depuis le 2026-12-02 (décision de Juan David : le profil par rôle fait la règle). Le score
## est calculé et affiché pour chaque héros, sans exiger la fenêtre [0,95 ; 1,05].
func test_every_hero_power_score_is_reported() -> void:
	var report: Array[String] = []
	for id in Roster.IDS:
		var p := _score(id)
		report.append("%s P=%.3f" % [id, p])
		assert_float(p).override_failure_message("%s : score F1 non calculable" % id).is_greater(0.0)
	print("[balance] F1 indicatif : %s" % ", ".join(report))


## Profil de dégâts par rôle (2026-12-02) : chaque héros mesuré au banc est dans les bandes de son rôle, sauf les écarts
## connus ci-dessus (liste exacte).
func test_every_hero_measured_damage_fits_its_role_profile() -> void:
	var profile: Dictionary = _roles()["damage_profile"]
	var ref: Dictionary = Roster.data(str(_roles()["power"]["reference_hero"]))
	var gaps := {}
	var report: Array[String] = []
	for id in Roster.IDS:
		var hero: Dictionary = Roster.data(id)
		report.append("%s boss ×%.2f vague ×%.2f (DPS groupe ×%.2f)" % [id, HeroPower.measured_ratio(hero, ref, "boss_dps_l1"),
				HeroPower.axis_ratio(hero, ref, profile, "wave"), HeroPower.measured_ratio(hero, ref, "wave_dps_l1")])
		var v := HeroPower.profile_violations(hero, ref, profile)
		if not v.is_empty():
			gaps[id] = v
	print("[balance] profil par rôle : %s" % ", ".join(report))
	assert_dict(gaps).override_failure_message("Écarts au profil : %s (%s)" % [gaps, ", ".join(report)]) \
			.is_equal(KNOWN_PROFILE_GAPS)


func test_profile_violations_reports_each_axis_out_of_band() -> void:
	var profile := {"roles": {"assassin": {"boss": [1.2, 1.35], "wave": [0.8, 0.9]}}}
	var ref := {"balance": {"measured": {"boss_dps_l1": 100.0, "wave_dps_l1": 400.0}}}
	var hero := {"role_id": "assassin", "balance": {"measured": {"boss_dps_l1": 100.0, "wave_dps_l1": 340.0}}}
	assert_array(HeroPower.profile_violations(hero, ref, profile)).is_equal(["boss"])
	hero["balance"]["measured"]["boss_dps_l1"] = 125.0
	assert_array(HeroPower.profile_violations(hero, ref, profile)).is_empty()
	hero["balance"]["measured"]["wave_dps_l1"] = 300.0
	assert_array(HeroPower.profile_violations(hero, ref, profile)).is_equal(["wave"])
	assert_array(HeroPower.profile_violations({"role_id": "soutien"}, ref, profile)).is_empty()
	assert_array(HeroPower.profile_violations({"role_id": "assassin"}, ref, profile)).is_equal(["mesure"])


## Axe « wave » au temps de nettoyage (banc du 2026-12-08) : rapport = temps de la référence / temps du héros.
func test_wave_axis_reads_clear_time_when_the_profile_says_so() -> void:
	var ref := {"balance": {"measured": {"boss_dps_l1": 100.0, "wave_dps_l1": 400.0, "clear_s_l1": 8.0}}}
	var hero := {"role_id": "arcaniste", "balance": {"measured": {"boss_dps_l1": 85.0, "wave_dps_l1": 300.0, "clear_s_l1": 6.4}}}
	var profile := {"roles": {"arcaniste": {"boss": [0.8, 0.9], "wave": [1.2, 1.35]}}}
	# Au DPS de groupe : 0,75, hors bande
	assert_array(HeroPower.profile_violations(hero, ref, profile)).is_equal(["wave"])
	profile["wave_metric"] = "clear"
	assert_float(HeroPower.clear_ratio(hero, ref)).is_equal_approx(1.25, 0.0001)
	assert_array(HeroPower.profile_violations(hero, ref, profile)).is_empty()
	# Sans temps de nettoyage mesuré : « mesure »
	(hero["balance"]["measured"] as Dictionary).erase("clear_s_l1")
	assert_array(HeroPower.profile_violations(hero, ref, profile)).is_equal(["mesure"])
