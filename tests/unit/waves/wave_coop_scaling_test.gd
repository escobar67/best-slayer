extends GdUnitTestSuite
## Vagues en coop (GDD Multijoueur PVE V4, V5, F2, F3, F4, CA-02, CA-03, CA-18 ; recommandation 9, décision Q2 A) :
## PV des ennemis × H(N) = 1 + h (N − 1) (`coop_health_per_player`), second affixe d'Élite dès N = 3 avec la
## probabilité `coop_second_affix_per_player` × (N − 2), tiré sans remise dans `spawns`. Le nombre d'ennemis ne change pas.

const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const GameData := preload("res://src/core/game_data.gd")

const FAUCHEUR_HEALTH := 30.0
const ELITES := 10000


func _cfg() -> Dictionary:
	return GameData.get_domain("arena_waves")


## CA-02 : Faucheur de la vague 10, N = 4 → 30 × 6,492 × 1,6 = 311,616 PV ; N = 1 → 194,76.
func test_faucheur_wave_ten_has_312_health_with_four_heroes() -> void:
	# Act
	var solo := FAUCHEUR_HEALTH * WaveComposer.health_multiplier(10, _cfg(), 1)
	var four := FAUCHEUR_HEALTH * WaveComposer.health_multiplier(10, _cfg(), 4)
	# Assert
	assert_float(solo).is_equal_approx(194.76, 0.01)
	assert_float(four).is_equal_approx(311.616, 0.01)
	assert_float(WaveComposer.health_multiplier(10, _cfg())).is_equal_approx(solo / FAUCHEUR_HEALTH, 0.0001)


## F2 : H(N) = 1,2 / 1,4 / 1,6 ; charge par joueur F3 L(N) = M(N) × H(N) / N = 0,96 / 1,03 / 1,12 (plage 1,0 à 1,15 ± arrondi).
func test_coop_health_and_load_per_player_follow_f2_and_f3() -> void:
	var expected_h := [1.0, 1.2, 1.4, 1.6]
	var expected_load := [1.0, 0.96, 1.0267, 1.12]
	for n in range(1, 5):
		assert_float(WaveComposer.coop_health(n, _cfg())).is_equal_approx(float(expected_h[n - 1]), 0.0001)
		var load: float = WaveComposer.coop_scale(n, _cfg()) * WaveComposer.coop_health(n, _cfg()) / float(n)
		assert_float(load).override_failure_message("L(%d) = %.3f" % [n, load]).is_equal_approx(float(expected_load[n - 1]), 0.001)


## CA-18 (règle commune 7) : Difficile × coop se multiplient : 30 × 6,492 × 1,15 × 1,6 = 358,3584 PV.
func test_difficulty_and_coop_health_multiply() -> void:
	var cfg := _cfg().duplicate(true)
	cfg["enemy_health_mult"] = float((cfg["difficulties"] as Dictionary)["difficile"]["enemy_health_mult"])
	assert_float(FAUCHEUR_HEALTH * WaveComposer.health_multiplier(10, cfg, 4)).is_equal_approx(358.3584, 0.01)


func _second_affix_share(heroes: int) -> Dictionary:
	var spawns := GameRng.new(777)
	var queue: Array = []
	for i in 20:
		queue.append({"type": "faucheur", "elite": false, "affix": ""})
	var out := WaveComposer.insert_elites(queue, ELITES, 10, false, _cfg(), GameData.get_domain("enemies"), spawns, heroes)
	var elites := 0
	var doubles := 0
	var same := 0
	for e: Dictionary in out:
		if not bool(e["elite"]):
			continue
		elites += 1
		if str(e.get("affix2", "")) != "":
			doubles += 1
			if str(e["affix2"]) == str(e["affix"]):
				same += 1
	return {"elites": elites, "share": float(doubles) / float(elites), "same": same}


## CA-03 : 10 000 Élites à N = 4 → 50 % ± 1,5 % ont un second affixe, jamais le même deux fois ; à N = 3 : 25 % ;
## à N = 2 : aucun.
func test_second_affix_share_follows_f4() -> void:
	var four := _second_affix_share(4)
	assert_int(int(four["elites"])).is_equal(ELITES)
	assert_float(float(four["share"])).is_between(0.485, 0.515)
	assert_int(int(four["same"])).is_equal(0)
	assert_float(float(_second_affix_share(3)["share"])).is_between(0.235, 0.265)
	assert_float(float(_second_affix_share(2)["share"])).is_equal(0.0)


## Solo et duo : le second affixe ne consomme aucun tirage (flux `spawns` identiques, test d'or du solo intact).
func test_second_affix_draws_nothing_below_three_heroes() -> void:
	var a := GameRng.new(31)
	var b := GameRng.new(31)
	var queue: Array = [{"type": "faucheur", "elite": false, "affix": ""}]
	var with_param := WaveComposer.insert_elites(queue.duplicate(true), 5, 10, false, _cfg(), GameData.get_domain("enemies"), a, 2)
	var default := WaveComposer.insert_elites(queue.duplicate(true), 5, 10, false, _cfg(), GameData.get_domain("enemies"), b)
	assert_array(with_param).is_equal(default)
	assert_int(a.get_state()).is_equal(b.get_state())


## Données livrées (décision Q2 A) : h = 0,2, p₂ = 0,25 par joueur au-delà de 2, M(N) inchangé (0,6).
func test_shipped_coop_wave_values() -> void:
	assert_float(float(_cfg().get("coop_health_per_player", 0.0))).is_equal(0.2)
	assert_float(float(_cfg().get("coop_second_affix_per_player", 0.0))).is_equal(0.25)
	assert_float(float(_cfg().get("coop_scale_per_player", 0.0))).is_equal(0.6)
