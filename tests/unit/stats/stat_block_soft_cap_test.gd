# Rendements décroissants et hâte des recharges (GDD Multijoueur PVE F12, CA-12 ; recommandation 4).
extends GdUnitTestSuite

const StatBlock := preload("res://src/gameplay/stats/stat_block.gd")
const GameData := preload("res://src/core/game_data.gd")

## Catalogue de test : mêmes K que les données livrées (dégâts 3, vitesse d'attaque 1,5) et une recharge en hâte.
const CATALOG := {
	"damage_mult": {"base": 1.0, "min": 0.1, "max": 10.0, "soft_cap": 3.0},
	"attack_speed_mult": {"base": 1.0, "min": 0.3, "max": 3.0, "soft_cap": 1.5},
	"move_speed_mult": {"base": 1.0, "min": 0.5, "max": 2.5},
	"skill_cd": {"base": 1.0, "kind": "haste"},
	"dash_cd": {"base": 0.7, "kind": "cooldown"},
}


func _block() -> StatBlock:
	return StatBlock.new(CATALOG)


## CA-12 : +2,0 de dégâts en couche add avec K = 3 → S_eff = 2 / (1 + 2/3) = 1,2 → ×2,2 (et non ×3,0).
func test_soft_cap_turns_two_points_of_damage_into_one_point_two() -> void:
	# Arrange
	var b := _block()
	# Act
	b.add_modifier(&"damage_mult", "add", 1.2, "item:a")
	b.add_modifier(&"damage_mult", "add", 0.8, "item:b")
	# Assert
	assert_float(b.get_stat(&"damage_mult")).is_equal_approx(2.2, 0.000001)


## F12, tableau : K = 3 → S = 1 : +0,75 ; S = 4 : +1,714. K = 1,5 → S = 1 : +0,6 ; S = 2 : +0,857.
func test_soft_cap_matches_the_f12_table() -> void:
	var b := _block()
	b.add_modifier(&"damage_mult", "add", 1.0, "x")
	b.add_modifier(&"attack_speed_mult", "add", 1.0, "x")
	assert_float(b.get_stat(&"damage_mult")).is_equal_approx(1.75, 0.000001)
	assert_float(b.get_stat(&"attack_speed_mult")).is_equal_approx(1.6, 0.000001)
	b.add_modifier(&"damage_mult", "add", 3.0, "y")
	b.add_modifier(&"attack_speed_mult", "add", 1.0, "y")
	assert_float(b.get_stat(&"damage_mult")).is_equal_approx(1.0 + 4.0 / (1.0 + 4.0 / 3.0), 0.000001)
	assert_float(b.get_stat(&"attack_speed_mult")).is_equal_approx(1.0 + 2.0 / (1.0 + 2.0 / 1.5), 0.000001)


## Edge Case du GDD : une somme négative (malédiction) reste linéaire ; une stat sans `soft_cap` aussi.
func test_soft_cap_leaves_negative_sums_and_uncapped_stats_linear() -> void:
	var b := _block()
	b.add_modifier(&"damage_mult", "add", -0.3, "curse")
	b.add_modifier(&"move_speed_mult", "add", 1.0, "boots")
	assert_float(b.get_stat(&"damage_mult")).is_equal_approx(0.7, 0.000001)
	assert_float(b.get_stat(&"move_speed_mult")).is_equal_approx(2.0, 0.000001)


## La couche mult (Uniques, Cœur maudit) n'est pas touchée : (1 + 1,2) × 1,5 = 3,3.
func test_soft_cap_does_not_touch_the_mult_layer() -> void:
	var b := _block()
	b.add_modifier(&"damage_mult", "add", 2.0, "items")
	b.add_modifier(&"damage_mult", "mult", 1.5, "unique")
	assert_float(b.get_stat(&"damage_mult")).is_equal_approx(3.3, 0.000001)


## CA-12 : −0,48 et −0,62 de recharge en hâte → R = 1,1 → recharge × 1 / 2,1 = 0,476 (au lieu du plancher 0,3).
func test_haste_turns_two_reductions_into_zero_point_476() -> void:
	# Arrange
	var b := _block()
	# Act
	b.add_modifier(&"skill_cd", "add", -0.48, "item:epique")
	b.add_modifier(&"skill_cd", "add", -0.62, "item:legendaire")
	# Assert
	assert_float(b.get_stat(&"skill_cd")).is_equal_approx(1.0 / 2.1, 0.000001)


## F12 : une carte « −48 % » seule ne donne plus que × 1 / 1,48 ; la couche mult multiplie ; un malus reste linéaire ;
## le plancher de 0,3 reste.
func test_haste_single_card_mult_layer_malus_and_floor() -> void:
	var b := _block()
	b.add_modifier(&"skill_cd", "add", -0.48, "card")
	assert_float(b.get_stat(&"skill_cd")).is_equal_approx(1.0 / 1.48, 0.000001)
	b.add_modifier(&"skill_cd", "mult", 0.8, "mutation")
	assert_float(b.get_stat(&"skill_cd")).is_equal_approx(0.8 / 1.48, 0.000001)
	var malus := _block()
	malus.add_modifier(&"skill_cd", "add", 0.2, "curse")
	assert_float(malus.get_stat(&"skill_cd")).is_equal_approx(1.2, 0.000001)
	var floor_block := _block()
	floor_block.add_modifier(&"skill_cd", "add", -5.0, "many")
	assert_float(floor_block.get_stat(&"skill_cd")).is_equal_approx(0.3, 0.000001)


## Le type « cooldown » d'origine ne change pas (F2 du GDD Stats : linéaire, plancher 0,3).
func test_plain_cooldown_kind_stays_linear() -> void:
	var b := _block()
	b.add_modifier(&"dash_cd", "add", -0.2, "a")
	b.add_modifier(&"dash_cd", "add", -0.2, "b")
	assert_float(b.get_stat(&"dash_cd")).is_equal_approx(0.7 * 0.6, 0.000001)


## Fiche du héros : la décomposition donne l'écart dû aux rendements décroissants (S_eff − S), pour l'afficher.
func test_breakdown_reports_the_soft_cap_reduction() -> void:
	var b := _block()
	b.add_modifier(&"damage_mult", "add", 2.0, "items")
	var bd := b.get_breakdown(&"damage_mult")
	assert_float(float(bd["value"])).is_equal_approx(2.2, 0.000001)
	assert_float(float(bd["soft_cap_delta"])).is_equal_approx(-0.8, 0.000001)
	assert_float(float(_block().get_breakdown(&"move_speed_mult")["soft_cap_delta"])).is_equal(0.0)


## Données livrées (recommandation 4) : K = 3 / 1,5 / 3 et les trois recharges du héros en hâte.
func test_shipped_catalog_declares_soft_caps_and_haste() -> void:
	var stats: Dictionary = GameData.get_domain("stats")["stats"]
	assert_float(float(stats["damage_mult"].get("soft_cap", 0.0))).is_equal(3.0)
	assert_float(float(stats["attack_speed_mult"].get("soft_cap", 0.0))).is_equal(1.5)
	assert_float(float(stats["skill_damage_mult"].get("soft_cap", 0.0))).is_equal(3.0)
	for key in ["skill_cooldown_mult", "dash_cooldown_mult", "attack_cooldown_mult"]:
		assert_str(str(stats[key].get("kind", ""))).override_failure_message(key).is_equal("haste")
