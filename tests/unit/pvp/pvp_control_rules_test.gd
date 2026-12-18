extends GdUnitTestSuite
## Lot 9 : contrôles et invulnérabilités entre héros (GDD multijoueur-pvp.md D3, F-P4 à F-P7 ; audit d'équilibrage du
## 2026-12-13 §5, scénarios T-13 et T-14). Règles pures de `pvp_combat_rules.gd` et état par victime de
## `pvp_hero_combat.gd`. Les valeurs attendues viennent de `pvp.json > combat` (les exemples chiffrés sont ceux du GDD).

const Rules := preload("res://src/gameplay/pvp/pvp_combat_rules.gd")
const Hook := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")
const GameData := preload("res://src/core/game_data.gd")

const TPS := 60
## Réglages du document validé (table §5), figés ici pour les exemples chiffrés du GDD.
const DOC := {"tenacity_window_s": 3.0, "tenacity_factor": 0.5, "tenacity_immune_from": 2, "interrupt_min_share": 0.04,
	"knockback_mult": 0.6, "knockback_max": 17.0, "dash_invuln_ticks": 6, "ult_invuln_windup_max_s": 0.3,
	"ult_invuln_total_max_s": 0.4}
const BASE_STAGGER := 15
## Sur les 200 PV du faux héros : 4 % = 8 PV.
const HEAVY := 10.0
const LIGHT := 6.0


class FakeHero extends Node3D:
	var pvp_team := "bleu"
	var hero_id := "fantassin"
	var max_health := 200.0


func _cfg() -> Dictionary:
	return GameData.get_domain("pvp").get("combat", {})


func _hero() -> FakeHero:
	return auto_free(FakeHero.new())


# --- Ténacité (F-P4, T-13) ---

func test_tenacity_stagger_halves_then_immune() -> void:
	assert_int(Rules.tenacity_ticks(BASE_STAGGER, 0, DOC)).is_equal(15)
	assert_int(Rules.tenacity_ticks(BASE_STAGGER, 1, DOC)).is_equal(8)
	assert_int(Rules.tenacity_ticks(BASE_STAGGER, 2, DOC)).is_equal(0)
	assert_int(Rules.tenacity_ticks(BASE_STAGGER, 9, DOC)).is_equal(0)


func test_tenacity_factor_follows_config() -> void:
	var cfg := {"tenacity_factor": 0.7, "tenacity_immune_from": 3}
	assert_float(Rules.tenacity_factor(1, cfg)).is_equal_approx(0.7, 0.0001)
	assert_float(Rules.tenacity_factor(2, cfg)).is_equal_approx(0.49, 0.0001)
	assert_float(Rules.tenacity_factor(3, cfg)).is_equal(0.0)


func test_controls_leave_the_window() -> void:
	# fenêtre de 3 s = 180 ticks : le contrôle du tick 0 est sorti au tick 180, pas au tick 179
	assert_array(Rules.controls_in_window([0, 100], 179, DOC, TPS)).is_equal([0, 100])
	assert_array(Rules.controls_in_window([0, 100], 180, DOC, TPS)).is_equal([100])


func test_hit_is_heavy_from_the_interrupt_share() -> void:
	# 200 PV : 4 % = 8 PV
	assert_bool(Rules.is_heavy(8.0, 200.0, DOC)).is_true()
	assert_bool(Rules.is_heavy(7.9, 200.0, DOC)).is_false()
	# 76 PV : 4 % = 3,04 PV, lu sur le flottant (pas sur un entier arrondi)
	assert_bool(Rules.is_heavy(3.04, 76.0, DOC)).is_true()
	assert_bool(Rules.is_heavy(3.0, 76.0, DOC)).is_false()


func test_live_tenacity_values_are_the_validated_ones() -> void:
	# Les attentes chiffrées de cette suite (15, 8, 0 ; 4 % ; ×0,6 ; 17) sont celles du document validé : si un réglage
	# change dans pvp.json, ce test le dit et les attentes sont à revoir avec lui.
	var cfg := _cfg()
	for key: String in ["tenacity_window_s", "tenacity_factor", "tenacity_immune_from", "interrupt_min_share", "knockback_mult", "knockback_max"]:
		assert_float(float(cfg[key])).override_failure_message("pvp.json > combat.%s a changé" % key).is_equal_approx(float(DOC[key]), 0.0001)


func test_three_heavy_hits_give_15_8_0_then_recover() -> void:
	var v := _hero()
	var first := Hook.hit_control(v, BASE_STAGGER, 10.0, HEAVY, 0)
	var second := Hook.hit_control(v, BASE_STAGGER, 10.0, HEAVY, 36)
	var third := Hook.hit_control(v, BASE_STAGGER, 10.0, HEAVY, 72)
	assert_int(int(first["stagger"])).is_equal(15)
	assert_int(int(second["stagger"])).is_equal(8)
	assert_bool(bool(first["interrupt"])).is_true()
	assert_bool(bool(second["interrupt"])).is_true()
	# 3e coup : ni étourdissement ni annulation, mais le recul plafonné reste (F-P5), et il ne prolonge pas la fenêtre
	assert_int(int(third["stagger"])).is_equal(0)
	assert_bool(bool(third["interrupt"])).is_false()
	assert_float(float(third["knockback"])).is_equal_approx(6.0, 0.001)
	assert_int(Hook.control_count(v, 72)).is_equal(2)
	# 3 s après le 2e contrôle (tick 36 + 180) : la victime est de nouveau contrôlable en entier
	assert_int(Hook.control_count(v, 215)).is_equal(1)
	assert_int(Hook.control_count(v, 216)).is_equal(0)
	assert_int(int(Hook.hit_control(v, BASE_STAGGER, 10.0, HEAVY, 216)["stagger"])).is_equal(15)


func test_light_hits_do_nothing_and_keep_tenacity_for_the_finisher() -> void:
	# combo léger, léger, finisher : les deux légers ne consomment aucun cran, le finisher étourdit en entier
	var v := _hero()
	for tick in [0, 20]:
		var light := Hook.hit_control(v, BASE_STAGGER, 10.0, LIGHT, tick)
		assert_bool(bool(light["light"])).is_true()
		assert_int(int(light["stagger"])).is_equal(0)
		assert_float(float(light["knockback"])).is_equal(0.0)
		assert_bool(bool(light["interrupt"])).is_false()
	assert_int(Hook.control_count(v, 20)).is_equal(0)
	var finisher := Hook.hit_control(v, BASE_STAGGER, 14.0, HEAVY, 40)
	assert_int(int(finisher["stagger"])).is_equal(15)
	assert_bool(bool(finisher["interrupt"])).is_true()
	assert_float(float(finisher["knockback"])).is_equal_approx(8.4, 0.001)


func test_one_action_is_one_control() -> void:
	# trois paquets lourds de la même salve : un seul contrôle compté ; l'action suivante trouve k = 1
	var v := _hero()
	var salvo := Rules.SalvoTracker.new()
	salvo.admitted = HEAVY
	var staggers: Array = []
	for i in 3:
		staggers.append(int(Hook.hit_control(v, BASE_STAGGER, 10.0, HEAVY, 0, salvo)["stagger"]))
	assert_array(staggers).is_equal([15, 0, 0])
	assert_int(Hook.control_count(v, 0)).is_equal(1)
	var next := Rules.SalvoTracker.new()
	next.admitted = HEAVY
	assert_int(int(Hook.hit_control(v, BASE_STAGGER, 10.0, HEAVY, 10, next)["stagger"])).is_equal(8)


func test_small_packets_become_heavy_once_the_action_adds_up() -> void:
	# tessons de 3 PV sur 200 PV (1,5 %) : légers un par un, lourds quand l'action a retiré 4 % (au 3e : 9 PV)
	var v := _hero()
	var salvo := Rules.SalvoTracker.new()
	var lights: Array = []
	for i in 3:
		salvo.admitted += 3.0
		lights.append(bool(Hook.hit_control(v, BASE_STAGGER, 10.0, 3.0, 0, salvo)["light"]))
	assert_array(lights).is_equal([true, true, false])


func test_item_slow_is_shortened_never_refused_and_costs_nothing() -> void:
	var v := _hero()
	assert_float(Hook.slow_scale(v, 0)).is_equal(1.0)
	Hook.hit_control(v, BASE_STAGGER, 0.0, HEAVY, 0)
	assert_float(Hook.slow_scale(v, 10)).is_equal_approx(0.5, 0.0001)
	Hook.hit_control(v, BASE_STAGGER, 0.0, HEAVY, 20)
	# victime immunisée aux étourdissements : le ralentissement passe encore, à moitié durée
	assert_float(Hook.slow_scale(v, 30)).is_equal_approx(0.5, 0.0001)
	assert_int(Hook.control_count(v, 30)).is_equal(2)   # aucun cran pris par les ralentissements
	assert_float(Hook.slow_scale(v, 400)).is_equal(1.0)


func test_tenacity_is_per_victim() -> void:
	var a := _hero()
	var b := _hero()
	Hook.hit_control(a, BASE_STAGGER, 0.0, HEAVY, 0)
	Hook.hit_control(a, BASE_STAGGER, 0.0, HEAVY, 1)
	assert_int(int(Hook.hit_control(b, BASE_STAGGER, 0.0, HEAVY, 2)["stagger"])).is_equal(15)


# --- Recul (F-P5) ---

func test_knockback_is_scaled_and_capped() -> void:
	assert_float(Rules.knockback(14.0, DOC)).is_equal_approx(8.4, 0.001)    # finisher du Fantassin
	assert_float(Rules.knockback(24.0, DOC)).is_equal_approx(14.4, 0.001)   # Couronne de Sévère
	assert_float(Rules.knockback(36.0, DOC)).is_equal_approx(17.0, 0.001)   # Citadelle de Brèche : plafond
	assert_float(Rules.knockback(1000.0, DOC)).is_equal_approx(17.0, 0.001)
	assert_float(Rules.knockback(-5.0, DOC)).is_equal(0.0)


func test_hit_control_caps_knockback_of_a_heavy_hit() -> void:
	assert_float(float(Hook.hit_control(_hero(), BASE_STAGGER, 1000.0, HEAVY, 0)["knockback"])).is_equal_approx(17.0, 0.001)


# --- Dash et ultime (F-P6, F-P7, T-14) ---

func test_dash_protects_only_its_first_ticks() -> void:
	assert_bool(Rules.dash_invulnerable(0, DOC)).is_true()
	assert_bool(Rules.dash_invulnerable(5, DOC)).is_true()
	assert_bool(Rules.dash_invulnerable(6, DOC)).is_false()


func test_ultimate_invulnerability_is_bounded_and_in_one_piece() -> void:
	# Fantassin : préparation 0,3 s, invulnérabilité 0,5 s → 18 ticks puis 6 (0,4 s au total, d'un seul tenant)
	assert_array(Rules.ult_invuln_ticks(0.3, 0.5, DOC, TPS)).is_equal([18, 6])
	# préparation courte : 15 ticks puis 9
	assert_array(Rules.ult_invuln_ticks(0.25, 1.4, DOC, TPS)).is_equal([15, 9])
	# Demain-9 : préparation 0,6 s > 0,3 s → 18 ticks au début, puis plus rien (pas de seconde fenêtre au départ du coup)
	assert_array(Rules.ult_invuln_ticks(0.6, 1.4, DOC, TPS)).is_equal([18, 0])
	assert_array(Rules.ult_invuln_ticks(1.0, 3.0, DOC, TPS)).is_equal([18, 0])
	# invulnérabilité plus courte que la préparation : rien après le départ du coup
	assert_array(Rules.ult_invuln_ticks(0.2, 0.1, DOC, TPS)).is_equal([12, 0])
