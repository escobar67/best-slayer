extends GdUnitTestSuite
## Rapport de la mesure « partie chargée » (`tests/perf/partie_chargee.gd`, mission « Mesurer les FPS en partie
## chargée », 2026-12-02 ; budget ADR-0012).

const Rapport := preload("res://tests/perf/partie_chargee_rapport.gd")


func _sample(frame_ms: float, enemies: int = 0, draws: float = 500.0) -> Dictionary:
	return {"frame_ms": frame_ms, "gpu_ms": frame_ms * 0.5, "cpu_ms": 1.0, "proc_ms": 3.0, "phys_ms": 2.0,
		"draws": draws, "enemies": enemies}


func test_measure_script_still_compiles_against_the_balance_bot() -> void:
	# Arrange / Act : l'outil hérite du bot de `tools/balance/partie_mesuree.gd` ; un renommage là-bas le casserait
	var script := load("res://tests/perf/partie_chargee.gd") as GDScript
	# Assert
	assert_object(script).is_not_null()
	assert_bool(script.can_instantiate()).is_true()
	var names := {}
	var s: Script = script
	while s != null:
		for m: Dictionary in s.get_script_method_list():
			names[str(m["name"])] = true
		s = s.get_base_script()
	for method: String in ["_drive", "_handle_pause", "_sample_boss", "_extend_lives", "_finish", "_clock", "_measure",
			"_prepare"]:
		assert_bool(names.has(method)).override_failure_message("méthode absente : " + method).is_true()


func test_moment_label_boss_wins_over_wave() -> void:
	# Act / Assert : un boss en cours nomme le moment, même si une vague est ouverte
	assert_str(Rapport.moment_label(15, "contremaitre", true)).is_equal("Boss contremaitre (après la vague 15)")
	assert_str(Rapport.moment_label(12, "", true)).is_equal("Vague 12")
	assert_str(Rapport.moment_label(12, "", false)).is_equal("Entre deux vagues (après la vague 12)")


func test_add_sample_keeps_series_and_maxima() -> void:
	# Arrange
	var bucket := {}
	# Act
	Rapport.add_sample(bucket, _sample(10.0, 12, 800.0))
	Rapport.add_sample(bucket, _sample(20.0, 25, 600.0))
	# Assert
	assert_array(bucket["frame_ms"]).is_equal([10.0, 20.0])
	assert_int(int(bucket["enemies_max"])).is_equal(25)
	assert_float(float(bucket["draws_max"])).is_equal(800.0)


func test_row_counts_hitches_and_flags_slow_frames() -> void:
	# Arrange : 90 images de 10 ms, 10 saccades de 50 ms (le 95e centile tombe dans les saccades)
	var bucket := {}
	for i in 90:
		Rapport.add_sample(bucket, _sample(10.0, 20))
	for i in 10:
		Rapport.add_sample(bucket, _sample(50.0, 28))
	# Act
	var line := Rapport.row("Vague 14", bucket)
	var cells := line.split("|", false)
	# Assert : 100 images, 10 saccades > 33 ms, 28 ennemis au plus, hors budget
	assert_str(cells[0].strip_edges()).is_equal("Vague 14")
	assert_str(cells[1].strip_edges()).is_equal("100")
	assert_str(cells[6].strip_edges()).is_equal("10")
	assert_str(cells[12].strip_edges()).is_equal("28")
	assert_str(cells[13].strip_edges()).contains("HORS BUDGET")


func test_row_steady_frames_within_budget_is_ok() -> void:
	# Arrange : 100 images de 12 ms
	var bucket := {}
	for i in 100:
		Rapport.add_sample(bucket, _sample(12.0))
	# Act
	var cells := Rapport.row("Vague 13", bucket).split("|", false)
	# Assert
	assert_str(cells[2].strip_edges()).is_equal("83")
	assert_str(cells[6].strip_edges()).is_equal("0")
	assert_str(cells[13].strip_edges()).is_equal("OK")


func test_row_of_empty_bucket_says_no_measure() -> void:
	# Act
	var cells := Rapport.row("Pics", {}).split("|", false)
	# Assert : un groupe sans image ne se présente jamais comme « OK »
	assert_str(cells[13].strip_edges()).is_equal("pas de mesure")


func test_keep_worst_keeps_longest_frames_in_order() -> void:
	# Arrange
	var worst: Array = []
	# Act
	for ms in [5.0, 40.0, 12.0, 60.0, 8.0, 33.0]:
		Rapport.keep_worst(worst, {"frame_ms": ms, "moment": "Vague 12", "enemies": 0, "clock": 0.0}, 3)
	# Assert
	var kept: Array = worst.map(func(w: Dictionary) -> float: return float(w["frame_ms"]))
	assert_array(kept).is_equal([60.0, 40.0, 33.0])


func test_markdown_lists_moments_in_order_with_totals_first() -> void:
	# Arrange
	var buckets := {"Vague 12": {}, "Boss contremaitre (après la vague 15)": {}}
	Rapport.add_sample(buckets["Vague 12"], _sample(10.0, 18))
	Rapport.add_sample(buckets["Boss contremaitre (après la vague 15)"], _sample(14.0, 6))
	var all := {}
	Rapport.add_sample(all, _sample(10.0, 18))
	Rapport.add_sample(all, _sample(14.0, 6))
	var worst: Array = []
	Rapport.keep_worst(worst, {"frame_ms": 14.0, "moment": "Boss contremaitre (après la vague 15)", "enemies": 6,
		"clock": 1145.0})
	# Act
	var text := Rapport.markdown("Titre", ["Carte : cour"], {"Partie chargée entière": all},
		["Vague 12", "Boss contremaitre (après la vague 15)"], buckets, worst)
	# Assert
	assert_str(text).contains("- Carte : cour")
	assert_int(text.find("| Partie chargée entière |")).is_less(text.find("| Vague 12 |"))
	assert_int(text.find("| Vague 12 |")).is_less(text.find("| Boss contremaitre (après la vague 15) |"))
	assert_str(text).contains("| 14.0 | Boss contremaitre (après la vague 15) | 6 | 19:05 |")
