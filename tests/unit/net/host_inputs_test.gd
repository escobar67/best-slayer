extends GdUnitTestSuite
## Couvre : plan multijoueur E19 (rafales perdues) : règle de l'hôte pour les trames d'un invité prédit
## (`NetSession.host_inputs`) : une trame par tick, attente sans trame (bornée), rattrapage de deux trames après une
## rafale ; un invité non prédit garde la règle de J1 (une trame, pas d'attente).

const NetSession := preload("res://src/net/net_session.gd")
const InputChannel := preload("res://src/net/input_channel.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

const CFG := {"prediction_jitter_buffer_ticks": 12, "prediction_catchup_above": 4, "prediction_hold_max_ticks": 10}


func _rx_with(n: int) -> RefCounted:
	var tx := InputChannel.Sender.new()
	var rx := InputChannel.Receiver.new()
	rx.buffer_ticks = 30
	var packet := PackedByteArray()
	for t in range(1, n + 1):
		packet = tx.push(InputFrame.make(t, Vector2.ZERO, 0.0, 0))
	if n > 0:
		rx.receive(packet)
	return rx


func test_backlog_after_a_burst_is_caught_up_two_frames_per_tick() -> void:
	# Arrange : 7 trames arrivées d'un coup
	var rx := _rx_with(7)
	# Act
	var step := NetSession.host_inputs(rx, true, 0, CFG)
	# Assert
	assert_int((step["frames"] as Array).size()).is_equal(2)
	assert_bool(bool(step["extra"])).is_true()
	assert_int(int(rx.call("pending"))).is_equal(5)


func test_normal_buffer_gives_one_frame() -> void:
	var rx := _rx_with(3)
	var step := NetSession.host_inputs(rx, true, 0, CFG)
	assert_int((step["frames"] as Array).size()).is_equal(1)
	assert_bool(bool(step["extra"])).is_false()
	assert_bool(bool(step["hold"])).is_false()


func test_missing_frame_makes_predicted_hero_wait_up_to_the_limit() -> void:
	# Arrange : tampon vide, déjà 9 ticks d'attente
	var rx := _rx_with(0)
	# Act
	var tenth := NetSession.host_inputs(rx, true, 9, CFG)
	var eleventh := NetSession.host_inputs(rx, true, 10, CFG)
	# Assert : attend jusqu'à 10 ticks, puis repart (répète sa dernière trame, ADR-0015 point 4)
	assert_bool(bool(tenth["hold"])).is_true()
	assert_int(int(tenth["held"])).is_equal(10)
	assert_bool(bool(eleventh["hold"])).is_false()


func test_guest_without_prediction_keeps_the_j1_rule() -> void:
	# Arrange
	var rx := _rx_with(7)
	rx.buffer_ticks = 3
	# Act
	var step := NetSession.host_inputs(rx, false, 0, CFG)
	var empty := NetSession.host_inputs(_rx_with(0), false, 0, CFG)
	# Assert : une trame (les plus anciennes fusionnées au-delà de 3), jamais d'attente ni de rattrapage
	assert_int((step["frames"] as Array).size()).is_equal(1)
	assert_int(int(rx.get("buffer_ticks"))).is_equal(3)
	assert_bool(bool(empty["hold"])).is_false()


## Audit point 11 : deux trames par tick en continu ne donnent pas plus de N + marge pas sur N ticks.
func test_double_rate_guest_is_held_to_the_step_budget() -> void:
	# Arrange : marge de 5, tampon déjà plein
	var cfg := CFG.duplicate()
	cfg["input_step_budget_margin"] = 5
	var tx := InputChannel.Sender.new()
	var rx := InputChannel.Receiver.new()
	var t := 0
	var steps := 0
	# Act : 100 ticks, deux trames nouvelles par tick
	for i in 100:
		t += 1
		tx.push(InputFrame.make(t, Vector2.ZERO, 0.0, 0))
		t += 1
		rx.receive(tx.push(InputFrame.make(t, Vector2.ZERO, 0.0, 0)))
		steps += (NetSession.host_inputs(rx, true, 0, cfg)["frames"] as Array).size()
	# Assert
	assert_int(steps).is_equal(105)
	assert_int(int(rx.get("budget_denied"))).is_greater(0)


## Audit point 11 : les ticks d'attente rendent des pas de rattrapage (un invité honnête n'est pas freiné).
func test_waiting_ticks_give_back_catch_up_steps() -> void:
	# Arrange : budget épuisé, puis 3 ticks d'attente sans trame
	var rx := _rx_with(0)
	rx.step_credit = 0
	var held := 0
	for i in 3:
		held = int(NetSession.host_inputs(rx, true, held, CFG)["held"])
	# Act : une rafale de 7 trames arrive
	var tx := InputChannel.Sender.new()
	var packet := PackedByteArray()
	for k in range(1, 8):
		packet = tx.push(InputFrame.make(k, Vector2.ZERO, 0.0, 0))
	rx.receive(packet)
	var step := NetSession.host_inputs(rx, true, held, CFG)
	# Assert
	assert_bool(bool(step["extra"])).is_true()
	assert_int(int(rx.get("step_credit"))).is_equal(2)
