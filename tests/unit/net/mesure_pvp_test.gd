extends GdUnitTestSuite
## Calculs purs de l'outil de mesure du PvP en ligne (lot 10, `tools/net/mesure_pvp_probe.gd`) : centiles, gigue,
## appariement des coups prédits par un invité avec les coups appliqués par l'hôte.

const Probe := preload("res://tools/net/mesure_pvp_probe.gd")

const TICK_MS := 1000.0 / 60.0
const GUEST := 2
const VICTIM := 1


func test_percentiles_interpolate_between_samples() -> void:
	var values := [10.0, 20.0, 30.0, 40.0, 50.0]
	assert_float(Probe.percentile(values, 0.5)).is_equal(30.0)
	assert_float(Probe.percentile(values, 0.95)).is_equal_approx(48.0, 0.001)
	assert_float(Probe.percentile([7.0], 0.99)).is_equal(7.0)
	assert_float(Probe.percentile([], 0.5)).is_equal(0.0)


func test_jitter_is_the_mean_step_between_consecutive_samples() -> void:
	assert_float(Probe.jitter([10.0, 14.0, 12.0, 12.0])).is_equal_approx(2.0, 0.001)
	assert_float(Probe.jitter([10.0])).is_equal(0.0)


## Coup prédit de l'invité : [victime, trame, tick de l'hôte estimé, heure locale ms, x vu, z vu].
func _predicted(frame: int, host_tick: float, local_ms: float, x := 0.0) -> Array:
	return [VICTIM, frame, host_tick, local_ms, x, 0.0]


## Coup appliqué par l'hôte : [attaquant, victime, tick, trame, x et z jugés, x et z présents, rembobiné].
func _applied(tick: int, frame: int, past_x := 0.0, now_x := 0.0, attacker := GUEST, victim := VICTIM) -> Array:
	return [attacker, victim, tick, frame, past_x, 0.0, now_x, 0.0, 1]


func test_hits_pair_by_input_frame_not_by_a_time_window() -> void:
	# Arrange : le second coup est appliqué très tard (40 ticks = 667 ms après), bien au-delà de l'ancienne coupe à 250 ms
	var predicted := [_predicted(500, 100.0, 1000.0), _predicted(518, 118.0, 1300.0)]
	var applied := [_applied(104, 501), _applied(158, 519)]
	# Act
	var m := Probe.hit_metrics(GUEST, predicted, applied, [[VICTIM, 1090.0], [VICTIM, 2050.0]])
	# Assert : les deux sont appariés, le délai tardif compte dans la distribution
	assert_int(int(m["unmatched"])).is_equal(0)
	assert_array(m["delays"]).has_size(2)
	assert_float(float(m["delays"][0])).is_equal_approx(4.0 * TICK_MS, 0.01)
	assert_float(float(m["delays"][1])).is_equal_approx(40.0 * TICK_MS, 0.01)
	assert_array(m["round_trips"]).is_equal([90.0, 750.0])


func test_refused_hit_never_takes_the_confirmation_of_the_next_swing() -> void:
	# Le premier coup (trame 500) est refusé par l'hôte ; le coup appliqué porte la trame 518 : celle du second
	var m := Probe.hit_metrics(GUEST, [_predicted(500, 100.0, 1000.0), _predicted(518, 118.0, 1300.0)], [_applied(121, 518)],
		[[VICTIM, 1380.0]])
	assert_int(int(m["unmatched"])).is_equal(1)
	assert_array(m["delays"]).has_size(1)
	assert_float(float(m["delays"][0])).is_equal_approx(3.0 * TICK_MS, 0.01)
	assert_array(m["round_trips"]).is_equal([80.0])


func test_hit_of_another_frame_is_not_paired() -> void:
	# trame trop éloignée (plus de ID_SLACK ticks) : pas le même coup
	var m := Probe.hit_metrics(GUEST, [_predicted(500, 100.0, 1000.0)], [_applied(101, 500 + Probe.ID_SLACK + 1)], [])
	assert_int(int(m["unmatched"])).is_equal(1)
	assert_int(int(m["unpredicted"])).is_equal(1)
	assert_array(m["delays"]).is_empty()


func test_negative_delay_is_counted_and_never_hidden() -> void:
	# Même coup (même trame), mais l'horloge convertie place le coup de l'invité 2 ticks APRÈS son application
	var m := Probe.hit_metrics(GUEST, [_predicted(500, 102.0, 1000.0)], [_applied(100, 500)], [[VICTIM, 1100.0]])
	assert_int(int(m["negative"])).is_equal(1)
	assert_float(float(m["delays"][0])).is_equal_approx(-2.0 * TICK_MS, 0.01)


func test_aim_error_compares_what_the_guest_saw_with_what_the_host_judged() -> void:
	# L'invité voyait la victime en x = 4,00 m ; l'hôte l'a jugée en 4,10 m (passé) alors qu'elle est en 5,00 m (présent)
	var m := Probe.hit_metrics(GUEST, [_predicted(500, 100.0, 1000.0, 4.0)], [_applied(104, 500, 4.1, 5.0)], [])
	assert_float(float(m["aim_error_cm"][0])).is_equal_approx(10.0, 0.01)
	assert_float(float(m["aim_error_present_cm"][0])).is_equal_approx(100.0, 0.01)
	assert_float(float(m["victim_moved_cm"][0])).is_equal_approx(90.0, 0.01)
	assert_int(int(m["round_trips_rejected"])).is_equal(1)


func test_host_hits_on_the_guest_pair_in_order_with_their_arrival() -> void:
	var out := Probe.pair_taken(GUEST, [[VICTIM, 206.0], [VICTIM, 260.0]],
		[_applied(200, -1, 0.0, 0.0, VICTIM, GUEST), _applied(200, -1, 0.0, 0.0, VICTIM, 3), _applied(230, -1, 0.0, 0.0, VICTIM, GUEST)])
	assert_array(out["delays"]).has_size(2)
	assert_float(float(out["delays"][0])).is_equal_approx(6.0 * TICK_MS, 0.01)
	assert_float(float(out["delays"][1])).is_equal_approx(30.0 * TICK_MS, 0.01)
	assert_int(int(out["negative"])).is_equal(0)


func test_guest_report_rows_of_the_wrong_shape_are_dropped() -> void:
	var sink := Probe.Sink.new()
	sink.on_guest_report(GUEST, {"hits": [_predicted(1, 1.0, 1.0), [VICTIM, 2], [VICTIM, "x", 1.0, 1.0, 0.0, 0.0]],
		"confirms": [[VICTIM, 10.0], [VICTIM]], "taken": "non"})
	assert_array(sink.hits[GUEST]).has_size(1)
	assert_array(sink.confirms[GUEST]).has_size(1)
	assert_bool(sink.taken.has(GUEST)).is_false()


func test_launcher_arguments_accept_a_bare_role() -> void:
	var o := Probe.parse_args(PackedStringArray(["host", "--clients=3", "--lag=100", "--loss=0.01", "--rewind-max=250"]))
	assert_str(str(o["role"])).is_equal("host")
	assert_int(int(o["clients"])).is_equal(3)
	assert_int(int(o["lag"])).is_equal(100)
	assert_float(float(o["loss"])).is_equal(0.01)
	assert_int(int(o["rewind_max"])).is_equal(250)
	assert_str(str(Probe.parse_args(PackedStringArray(["--role=join", "--ip=10.0.0.2"]))["ip"])).is_equal("10.0.0.2")
