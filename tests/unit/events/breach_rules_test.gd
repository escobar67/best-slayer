extends GdUnitTestSuite
## Règles pures de la Faille Instable (GDD Événements aléatoires, R2, F3 : n coffres = 3 + vague/5 ; danger = moitié du
## budget d'une vague ; CA-01 : même graine, même danger).

const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")

const BREACH := {"chests_base": 3, "chests_per_waves": 5, "chests_max": 8, "danger_budget_mult": 0.5}


func test_chest_count_follows_f3_and_is_capped() -> void:
	assert_int(EventRules.breach_chest_count(3, BREACH)).is_equal(3)
	assert_int(EventRules.breach_chest_count(10, BREACH)).is_equal(5)
	assert_int(EventRules.breach_chest_count(14, BREACH)).is_equal(5)
	assert_int(EventRules.breach_chest_count(30, BREACH)).is_equal(8)


## Le danger dépense la moitié du budget d'une vague (à une unité d'achat près), sans jamais le dépasser.
func test_danger_spends_half_a_wave_budget() -> void:
	# Arrange
	var waves_cfg: Dictionary = GameData.get_domain("arena_waves")
	var enemy_cfg: Dictionary = GameData.get_domain("enemies")
	var types: Dictionary = enemy_cfg["types"]
	# Act
	var danger := EventRules.breach_danger(9, BREACH, waves_cfg, enemy_cfg, GameRng.new(31))
	# Assert
	var spent := 0.0
	for entry: Dictionary in danger:
		if not bool(entry["elite"]):
			spent += WaveComposer.cost_of(str(entry["type"]), types)
	var half := WaveComposer.budget(9, waves_cfg) * 0.5
	assert_bool(danger.is_empty()).is_false()
	assert_float(spent).is_less_equal(half + 0.001)
	assert_float(spent).is_greater(half - 3.0)


## CA-01 : même graine, même danger ; le tirage ne touche pas aux vagues spéciales des données.
func test_same_seed_gives_same_danger() -> void:
	var waves_cfg: Dictionary = GameData.get_domain("arena_waves")
	var enemy_cfg: Dictionary = GameData.get_domain("enemies")
	var a := EventRules.breach_danger(12, BREACH, waves_cfg, enemy_cfg, GameRng.new(5))
	var b := EventRules.breach_danger(12, BREACH, waves_cfg, enemy_cfg, GameRng.new(5))
	assert_array(b).is_equal(a)
	assert_bool((waves_cfg["specials"] as Dictionary).has("faille_instable")).is_false()
