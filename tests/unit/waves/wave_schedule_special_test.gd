extends GdUnitTestSuite
## Story vagues-003 — GDD Vagues & apparitions F4 (type de vague). CA-05.

const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const WaveSchedule := preload("res://src/gameplay/waves/wave_schedule.gd")

## Fixture : boss de mi-parcours après les vagues 8 et 16 (mode complet), 20 vagues
const BOSS_AFTER := [8, 16]
const WAVES := 20
const GAMES := 10000

var cfg: Dictionary


func before_test() -> void:
	cfg = GameData.get_domain("arena_waves")


## Une partie : liste des types ("" = normale), et l'ensemble des vagues qui suivent un boss.
func _play(rng: GameRng) -> Array:
	var state := WaveSchedule.new_special_state()
	var kinds: Array = []
	for w in range(1, WAVES + 1):
		kinds.append(WaveSchedule.pick_special(w, state, BOSS_AFTER.has(w - 1), cfg, rng))
	return kinds


func test_10000_games_never_breaks_special_wave_rules() -> void:
	var rng := GameRng.new(77)
	var errors := {"double": 0, "early": 0, "after_boss": 0, "six_normals": 0}
	var specials := 0
	for g in GAMES:
		var kinds := _play(rng)
		var streak := 0
		for i in kinds.size():
			var w := i + 1
			var special: bool = kinds[i] != ""
			if special:
				specials += 1
			if special and i > 0 and kinds[i - 1] != "":
				errors["double"] += 1
			if special and w < int(cfg["special_from_wave"]):
				errors["early"] += 1
			if special and BOSS_AFTER.has(w - 1):
				errors["after_boss"] += 1
			if w >= int(cfg["special_from_wave"]) and not BOSS_AFTER.has(w - 1):
				streak = 0 if special else streak + 1
				if streak >= 6:
					errors["six_normals"] += 1
	assert_dict(errors).is_equal({"double": 0, "early": 0, "after_boss": 0, "six_normals": 0})
	# Environ une vague sur quatre à partir de la vague 4 (17 vagues éligibles, moins 2 après boss)
	assert_float(float(specials) / float(GAMES)).is_between(2.5, 5.5)


func test_special_kind_respects_conditions() -> void:
	assert_array(WaveSchedule.eligible_specials(4, cfg)).is_equal(["feu_artifice", "horde"])
	assert_array(WaveSchedule.eligible_specials(6, cfg)).is_equal(["chasse", "feu_artifice", "garde", "horde"])
	assert_array(WaveSchedule.eligible_specials(3, cfg)).is_empty()


func test_streak_of_five_normals_forces_special() -> void:
	var state := {"normal_streak": 5, "last_special": false}
	var kind := WaveSchedule.pick_special(10, state, false, cfg, GameRng.new(1))
	assert_str(kind).is_not_empty()
	assert_int(int(state["normal_streak"])).is_equal(0)


func test_wave_after_boss_is_normal_even_when_forced() -> void:
	var state := {"normal_streak": 5, "last_special": false}
	assert_str(WaveSchedule.pick_special(9, state, true, cfg, GameRng.new(1))).is_empty()
	assert_int(int(state["normal_streak"])).is_equal(5)


func test_same_seed_same_sequence() -> void:
	assert_array(_play(GameRng.new(5))).is_equal(_play(GameRng.new(5)))
