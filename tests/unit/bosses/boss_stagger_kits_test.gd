extends GdUnitTestSuite
## Audit du 2026-12-04, point 8 — la jauge de déséquilibre ne doit pas favoriser un seul kit (GDD Boss scriptés R6, F2).
##
## Rythme d'étourdissement d'un héros = gain de jauge par seconde sur une rotation à une cible, niveau 1 sans objet,
## sans ultime ni renvoi (banc d'essai `heroes/<id>.json > balance > measured`). Pour chaque pièce du kit (combo,
## compétence) : coups par seconde = DPS mesuré ÷ dégâts moyens d'un coup, puis × gain moyen par coup
## (`BossStagger.gain_for`, donc `bosses.json > stagger`). Avant le correctif, seuls la lame, le finisher et le renvoi
## avaient un gain : le Fantassin remplissait la jauge ~12/s, les trois autres 8 à 9/s (×0,68 à ×0,77).

const Stagger := preload("res://src/gameplay/bosses/boss_stagger.gd")
const GameData := preload("res://src/core/game_data.gd")
const BalanceModel := preload("res://tests/balance/balance_model.gd")

## Écart toléré au Fantassin (référence : ses gains sont ceux du GDD F2).
const RATIO_MIN := 0.85
const RATIO_MAX := 1.15


func _gauge() -> RefCounted:
	return Stagger.new(GameData.get_domain("bosses")["stagger"], 1, 0.0)


## Coups d'une compétence lancée une fois : {"hits": {étiquette: nombre}, "damage": dégâts totaux}, mêmes hypothèses
## que `balance_model.gd > raw_rotation_dps` (niveau 1, sans objet).
func _skill_cast(hero_id: String, hero: Dictionary) -> Dictionary:
	var sk: Dictionary = hero["skill"]
	match hero_id:
		"fantassin":
			# Aller + retour une fois sur deux ; le coup de rappel et l'arrachement des marques s'ajoutent aux coups de lame
			var blades := 1.0 + BalanceModel.RETURN_HIT_SHARE
			var p: Dictionary = hero["passive"]
			return {"hits": {"blade": blades}, "damage": float(sk["damage"]) * blades
				+ BalanceModel.RETURN_HIT_SHARE * float(sk["return_cut_bonus"])
				+ float(p["max_marks"]) * float(p["rip_damage_per_mark"])}
		"breche":
			return {"hits": {"remparts": BalanceModel.BRECHE_SKILL_HITS},
				"damage": float(sk["damage"]) * BalanceModel.BRECHE_SKILL_HITS}
		"severe":
			var pulses := float(sk["pulses"])
			return {"hits": {"braise": pulses, "detonation_braise": 1.0},
				"damage": pulses * float(sk["damage"]) + float(sk["detonation_damage"])
					+ float(sk.get("detonation_per_pulse", 0.0)) * (pulses - 1.0)}
		_:
			return {"hits": {"retour_marque": 1.0}, "damage": float(sk["damage"]) + float(sk["mark_bonus"])}


## Gain de jauge par seconde (rotation mesurée au banc, sans ultime).
func _stagger_per_second(hero_id: String) -> float:
	var hero: Dictionary = GameData.get_domain("hero_%s" % hero_id)
	var measured: Dictionary = hero["balance"]["measured"]
	var st := _gauge()
	# Combo : deux coups « combo » puis le finisher
	var combo_dmg := 0.0
	for d: Variant in hero["attack"]["combo_damage"]:
		combo_dmg += float(d)
	var combo_gain := 2.0 * float(st.gain_for("combo", false)) + float(st.gain_for("finisher", false))
	var rate := float(measured["boss_melee_dps_l1"]) * combo_gain / combo_dmg
	# Compétence
	var cast := _skill_cast(hero_id, hero)
	var cast_gain := 0.0
	for tag: String in cast["hits"]:
		cast_gain += float(cast["hits"][tag]) * float(st.gain_for(tag, false))
	rate += float(measured["boss_skill_dps_l1"]) * cast_gain / float(cast["damage"])
	return rate


func test_each_hero_fills_the_stagger_gauge_at_a_rate_comparable_to_fantassin() -> void:
	# Arrange
	var reference := _stagger_per_second("fantassin")
	# Act / Assert
	for hero_id: String in ["breche", "severe", "demain_9"]:
		var ratio := _stagger_per_second(hero_id) / reference
		assert_float(ratio).override_failure_message("%s : %.2f de jauge/s, ×%.2f le Fantassin (%.2f/s)"
			% [hero_id, _stagger_per_second(hero_id), ratio, reference]).is_between(RATIO_MIN, RATIO_MAX)


func test_kit_tag_gain_comes_from_data_and_unknown_tag_stays_normal() -> void:
	# Arrange
	var cfg: Dictionary = (GameData.get_domain("bosses")["stagger"] as Dictionary).duplicate(true)
	cfg["tag_gains"] = {"remparts": 7.0}
	var st: RefCounted = Stagger.new(cfg, 1, 0.0)
	# Act / Assert
	assert_float(st.gain_for("remparts", false)).is_equal(7.0)
	assert_float(st.gain_for("etiquette_inconnue", false)).is_equal(float(cfg["gain_normal"]))
	# Les gains du GDD F2 ne changent pas
	assert_float(st.gain_for("finisher", false)).is_equal(float(cfg["gain_finisher"]))
	assert_float(st.gain_for("blade", true)).is_equal(float(cfg["gain_blade_back"]))
	assert_float(st.gain_for("reflect", false)).is_equal(float(cfg["gain_reflect"]))
