extends GdUnitTestSuite
## Statistiques de la scène de mesure `tests/perf/arena_60_enemies.tscn` (feuille de route, jalon M0).

const PerfStats := preload("res://tests/perf/perf_stats.gd")


func test_summarize_steady_frames_gives_matching_fps() -> void:
	# Arrange : 100 images de 10 ms
	var frames: Array = []
	for i in 100:
		frames.append(10.0)
	# Act
	var s := PerfStats.summarize(frames)
	# Assert
	assert_float(s["avg_ms"]).is_equal_approx(10.0, 0.001)
	assert_float(s["avg_fps"]).is_equal_approx(100.0, 0.01)
	assert_float(s["low1_fps"]).is_equal_approx(100.0, 0.01)
	assert_float(s["over_budget"]).is_equal(0.0)


func test_summarize_spikes_show_in_percentiles_and_budget_share() -> void:
	# Arrange : 95 images de 10 ms et 5 pics de 40 ms
	var frames: Array = []
	for i in 95:
		frames.append(10.0)
	for i in 5:
		frames.append(40.0)
	# Act
	var s := PerfStats.summarize(frames)
	# Assert : le 95e centile reste à 10 ms, le 99e et le pire voient les pics
	assert_float(s["p95_ms"]).is_equal_approx(10.0, 0.001)
	assert_float(s["p99_ms"]).is_equal_approx(40.0, 0.001)
	assert_float(s["worst_ms"]).is_equal_approx(40.0, 0.001)
	assert_float(s["over_budget"]).is_equal_approx(0.05, 0.0001)
	assert_float(s["low1_fps"]).is_equal_approx(25.0, 0.01)


func test_summarize_empty_returns_zero_count() -> void:
	# Act
	var s := PerfStats.summarize([])
	# Assert
	assert_int(s["count"]).is_equal(0)
	assert_str(PerfStats.verdict(s, 0.0)).is_equal("pas de mesure")


func test_verdict_within_budget_is_ok() -> void:
	# Arrange : 95e centile à 16 ms, 1 500 appels de dessin
	var frames: Array = []
	for i in 100:
		frames.append(16.0)
	# Act / Assert
	assert_str(PerfStats.verdict(PerfStats.summarize(frames), 1500.0)).is_equal("OK")


func test_verdict_slow_frames_and_draw_calls_name_both_causes() -> void:
	# Arrange : 95e centile à 20 ms, 2 500 appels de dessin
	var frames: Array = []
	for i in 100:
		frames.append(20.0)
	# Act
	var v := PerfStats.verdict(PerfStats.summarize(frames), 2500.0)
	# Assert
	assert_str(v).contains("HORS BUDGET")
	assert_str(v).contains("images trop longues")
	assert_str(v).contains("appels de dessin")


func test_table_row_has_eleven_columns() -> void:
	# Arrange
	var frames: Array = [8.0, 9.0, 10.0]
	# Act
	var row := PerfStats.table_row("cour — 60 ennemis", PerfStats.summarize(frames), 5.0, 2.0, 900.0)
	# Assert : même nombre de colonnes que l'en-tête
	var header_cols := PerfStats.TABLE_HEADER.split("\n")[0].split("|", false).size()
	assert_int(row.split("|", false).size()).is_equal(header_cols)
