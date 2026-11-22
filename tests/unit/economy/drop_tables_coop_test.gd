extends GdUnitTestSuite
## Or et matériaux par joueur en coop (GDD Multijoueur PVE P7, F9, CA-09 ; recommandation 10) : les gains d'un ennemi
## tué (sources `normal` et `elite`) sont divisés par M(N) avec un arrondi aléatoire tiré dans `drops:<slot>`, pour que
## chaque joueur reçoive en moyenne l'or et les matériaux du solo. Boss, primes de vague et coffres ne sont pas divisés.

const DropTables := preload("res://src/gameplay/economy/drop_tables.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")

const SEEDS := 1000
const KILLS := 100
const WAVE := 10
## Faucheur de la vague 10 en solo : ceil(1 × 1,4) = 2 or ; ferrite 4,2 % (currencies.json).
const SOLO_GOLD_PER_KILL := 2.0
const SOLO_FERRITE_PER_KILL := 0.042


func _cfg() -> Dictionary:
	return GameData.get_domain("currencies")


func _divisor(n: int) -> float:
	return MatchServerScript.drop_divisor("normal", n, _cfg(), GameData.get_domain("arena_waves"))


## CA-09 : 1 000 graines de 100 Faucheurs de la vague 10 ; à N = 2, 3, 4, l'or moyen par joueur vaut 1,0 ± 0,05 fois
## 200 / M(N) et la ferrite moyenne 4,2 / M(N) ± 0,1 (1,5 ± 0,1 à N = 4).
func test_gold_and_ferrite_per_player_match_solo_share_at_every_player_count() -> void:
	for n in range(2, 5):
		# Arrange
		var m := WaveComposer.coop_scale(n, GameData.get_domain("arena_waves"))
		var gold := 0.0
		var ferrite := 0.0
		# Act
		for s in SEEDS:
			var rng := GameRng.new(10_000 * n + s)
			for k in KILLS:
				var gains := DropTables.roll(_cfg(), "normal", {"wave": WAVE, "divisor": _divisor(n)}, rng)
				gold += float(gains.get("gold", 0))
				ferrite += float(gains.get("ferrite", 0))
		# Assert
		var ratio := gold / float(SEEDS) / (SOLO_GOLD_PER_KILL * KILLS / m)
		print("[balance] or coop N=%d : %.3f × la part du solo ; ferrite %.2f pour 100 (cible %.2f)" % [n, ratio,
			ferrite / float(SEEDS), SOLO_FERRITE_PER_KILL * KILLS / m])
		assert_float(ratio).override_failure_message("or N=%d : %.3f" % [n, ratio]).is_between(0.95, 1.05)
		assert_float(ferrite / float(SEEDS)).is_equal_approx(SOLO_FERRITE_PER_KILL * KILLS / m, 0.1)


## F9 : x = 2 / 2,8 = 0,714 → 1 or avec 71 % de chances, 0 sinon ; même graine, mêmes gains.
func test_random_rounding_is_deterministic_per_seed() -> void:
	var a := GameRng.new(99)
	var b := GameRng.new(99)
	for k in 50:
		var ga := DropTables.roll(_cfg(), "normal", {"wave": WAVE, "divisor": _divisor(4)}, a)
		var gb := DropTables.roll(_cfg(), "normal", {"wave": WAVE, "divisor": _divisor(4)}, b)
		assert_dict(ga).is_equal(gb)
		assert_int(int(ga.get("gold", 0))).is_between(0, 1)


## Solo (diviseur 1) : aucun tirage de plus que sans diviseur (flux `drops:1` et test d'or inchangés).
func test_solo_divisor_draws_nothing_extra() -> void:
	var a := GameRng.new(5)
	var b := GameRng.new(5)
	for k in 30:
		var ga := DropTables.roll(_cfg(), "elite", {"wave": WAVE, "affix": "blinde", "divisor": 1.0}, a)
		var gb := DropTables.roll(_cfg(), "elite", {"wave": WAVE, "affix": "blinde"}, b)
		assert_dict(ga).is_equal(gb)
	assert_int(a.get_state()).is_equal(b.get_state())


## Un Élite à 4 joueurs : or 17 / 2,8 = 6,07 → 6 ou 7 ; ferrite garantie 1 / 2,8 → 0 ou 1 (en moyenne 0,36).
func test_elite_gains_are_divided_too() -> void:
	var rng := GameRng.new(123)
	var gold := 0.0
	var ferrite := 0.0
	for k in 2000:
		var gains := DropTables.roll(_cfg(), "elite", {"wave": WAVE, "divisor": _divisor(4)}, rng)
		gold += float(gains.get("gold", 0))
		ferrite += float(gains.get("ferrite", 0))
	assert_float(gold / 2000.0).is_equal_approx(17.0 / 2.8, 0.1)
	assert_float(ferrite / 2000.0).is_equal_approx(1.0 / 2.8, 0.03)


## Seuls les ennemis tués (dont le nombre suit M(N)) sont divisés ; le solo et la donnée coupée donnent 1.
func test_only_kill_sources_are_divided_in_coop() -> void:
	var waves := GameData.get_domain("arena_waves")
	var m4 := WaveComposer.coop_scale(4, waves)
	assert_float(MatchServerScript.drop_divisor("normal", 4, _cfg(), waves)).is_equal_approx(m4, 0.0001)
	assert_float(MatchServerScript.drop_divisor("elite", 4, _cfg(), waves)).is_equal_approx(m4, 0.0001)
	for source in ["boss", "short_wave", "chest"]:
		assert_float(MatchServerScript.drop_divisor(source, 4, _cfg(), waves)).is_equal(1.0)
	assert_float(MatchServerScript.drop_divisor("normal", 1, _cfg(), waves)).is_equal(1.0)
	var off := _cfg().duplicate(true)
	off["coop_divide_by_scale"] = false
	assert_float(MatchServerScript.drop_divisor("normal", 4, off, waves)).is_equal(1.0)
