extends GdUnitTestSuite
## Plan multijoueur E14 / ADR-0015 « Précisions » : l'horloge de l'invité estime le tick de l'hôte sans toucher à
## Engine.time_scale, lisse la gigue, saute après une coupure, et donne le tick d'affichage en retard de l'interpolation.
## L'avance de la prédiction (J2) suit la formule de l'ADR.

const NetClock := preload("res://src/net/net_clock.gd")

const T0 := 10000
const TICK0 := 600


func test_server_tick_follows_local_time_after_one_snapshot() -> void:
	# Arrange
	var clock := NetClock.new()
	# Act
	clock.on_snapshot(TICK0, T0)
	# Assert
	assert_bool(clock.is_synced()).is_true()
	assert_float(clock.server_tick(T0)).is_equal_approx(TICK0, 0.001)
	assert_float(clock.server_tick(T0 + 1000)).is_equal_approx(TICK0 + 60.0, 0.01)
	assert_float(clock.render_tick(T0, 6.0)).is_equal_approx(TICK0 - 6.0, 0.001)


func test_jitter_is_smoothed_not_followed() -> void:
	# Arrange
	var clock := NetClock.new()
	clock.on_snapshot(TICK0, T0)
	# Act : un instantané arrive avec 5 ticks d'avance (gigue).
	clock.on_snapshot(TICK0 + 5, T0)
	# Assert
	var t := clock.server_tick(T0)
	assert_float(t).is_greater(float(TICK0))
	assert_float(t).is_less(TICK0 + 1.0)


func test_a_large_gap_snaps_the_clock() -> void:
	# Arrange
	var clock := NetClock.new()
	clock.on_snapshot(TICK0, T0)
	# Act : reprise après une coupure, l'hôte a 120 ticks d'avance.
	clock.on_snapshot(TICK0 + 120, T0)
	# Assert
	assert_float(clock.server_tick(T0)).is_equal_approx(TICK0 + 120.0, 0.001)


func test_lead_ticks_and_dilation_follow_the_adr() -> void:
	assert_int(NetClock.lead_ticks(50.0, 10.0)).is_equal(4)
	assert_int(NetClock.lead_ticks(0.0, 0.0)).is_equal(1)
	assert_float(NetClock.dilation(100.0, 0.05)).is_equal_approx(1.05, 0.0001)
	assert_float(NetClock.dilation(-100.0, 0.05)).is_equal_approx(0.95, 0.0001)
	assert_float(NetClock.dilation(2.0, 0.05)).is_equal_approx(1.02, 0.0001)


## E14a (essai d'horloge ±5 %) : l'hôte tourne 5 % plus vite ou plus lentement que l'invité (PC chargé, horloge qui
## dérive) et les instantanés arrivent avec 30 ± 20 ms de retard. Le tick d'affichage ne recule jamais d'une image à
## l'autre et reste à moins de MAX_ERROR ticks de l'état réel de l'hôte, sans jamais toucher à Engine.time_scale.
const DRIFTS: Array[float] = [1.05, 0.95]
const FRAME_MS := 16
const RUN_MS := 20000
const WARMUP_MS := 2000
const LATENCY_MS := 30.0
const MAX_ERROR := 3.0
const DELAY_TICKS := 6.0


## Retard de l'instantané `k` : 30 ms ± 20 ms, suite fixe (déterministe).
static func _latency(k: int) -> float:
	return LATENCY_MS + float((k * 37) % 41) - 20.0


func test_render_tick_follows_a_host_drifting_five_percent_and_never_goes_back() -> void:
	for rate: float in DRIFTS:
		# Arrange
		var clock := NetClock.new()
		var k := 0
		var last := -INF
		var went_back := 0
		var worst := 0.0
		# Act : 20 s d'images de 16 ms ; un instantané tous les 3 ticks de l'hôte, reçu après son retard
		for now in range(0, RUN_MS, FRAME_MS):
			while (float(k * 3) / rate) * NetClock.TICK_MS + _latency(k) <= float(now):
				clock.on_snapshot(k * 3, roundi((float(k * 3) / rate) * NetClock.TICK_MS + _latency(k)))
				k += 1
			if not clock.is_synced():
				continue
			var shown := clock.render_tick(now, DELAY_TICKS)
			if shown < last:
				went_back += 1
			last = shown
			if now >= WARMUP_MS:
				var truth := rate * (float(now) - LATENCY_MS) / NetClock.TICK_MS - DELAY_TICKS
				worst = maxf(worst, absf(shown - truth))
		# Assert
		assert_int(went_back).override_failure_message("recul à ×%.2f" % rate).is_equal(0)
		assert_float(worst).override_failure_message("écart %.2f ticks à ×%.2f" % [worst, rate]).is_less_equal(MAX_ERROR)
