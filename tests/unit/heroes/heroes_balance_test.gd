extends GdUnitTestSuite
## Couvre : GDD Héros & compétences R6, R7, F1 — CA-10 (bandes de stats par rôle) et CA-09 (score de puissance).
## Story heros-et-competences-004.

const HeroPower := preload("res://src/gameplay/player/hero_power.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const GameData := preload("res://src/core/game_data.gd")

## Héros connus HORS de la fenêtre [0,95 ; 1,05] au 2026-11-12, en attente d'un arbitrage de Juan David.
## Ce test échoue si un AUTRE héros sort de la fenêtre, ou si l'un d'eux y revient (le retirer alors de la liste).
## Brèche : P ≈ 1,36 (PV effectifs ×1,98 pour un DPS de rotation ≈ référence) — voir story-004.
const KNOWN_OUT_OF_BAND := ["breche"]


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


## CA-09 : P ∈ [0,95 ; 1,05] pour chaque héros, sauf la liste d'attente ci-dessus (qui doit rester exacte).
func test_every_hero_power_score_is_in_band() -> void:
	var cfg: Dictionary = _roles()["power"]
	var outside: Array = []
	var report: Array[String] = []
	for id in Roster.IDS:
		var p := _score(id)
		report.append("%s P=%.3f" % [id, p])
		if not HeroPower.in_band(p, cfg):
			outside.append(id)
	assert_array(outside).override_failure_message("Hors fenêtre F1 : %s (%s)" % [outside, ", ".join(report)]) \
			.is_equal(KNOWN_OUT_OF_BAND)
