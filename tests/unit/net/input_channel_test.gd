extends GdUnitTestSuite
## Plan multijoueur E10a, E19 / ADR-0015 point 4 : chaque paquet d'entrées porte les dernières trames (redondance, 9 par
## défaut : une rafale de 8 paquets perdus est rattrapée) ; l'hôte ne garde que les trames nouvelles, dans l'ordre des
## ticks, ignore les doublons et rattrape une perte.

const InputChannel := preload("res://src/net/input_channel.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")


func _frame(t: int, buttons := 0) -> RefCounted:
	return InputFrame.make(t, Vector2(0.5, -1.0), 0.25 * t, buttons)


func test_round_trip_keeps_tick_direction_yaw_and_buttons() -> void:
	# Arrange
	var f := InputFrame.make(77, Vector2(1.0, 0.0), -1.5, InputFrame.ATTACK | InputFrame.DASH, InputFrame.ATTACK)
	# Act
	var back: Array = InputChannel.decode(InputChannel.encode([f]))
	# Assert
	assert_int(back.size()).is_equal(1)
	var g: RefCounted = back[0]
	assert_int(int(g.get("tick"))).is_equal(77)
	assert_vector(g.get("move")).is_equal_approx(Vector2(1.0, 0.0), Vector2(0.01, 0.01))
	assert_float(float(g.get("yaw"))).is_equal_approx(-1.5, 0.0001)
	assert_int(int(g.get("buttons"))).is_equal(InputFrame.ATTACK | InputFrame.DASH)
	assert_int(int(g.get("held"))).is_equal(InputFrame.ATTACK)


func test_sender_packs_the_three_last_frames() -> void:
	# Arrange
	var tx := InputChannel.Sender.new()
	tx.frames_per_packet = 3
	# Act
	var packet := PackedByteArray()
	for t in range(1, 6):
		packet = tx.push(_frame(t))
	# Assert : 3 trames (3, 4, 5), 5 + 3 × 6 octets
	var frames: Array = InputChannel.decode(packet)
	assert_int(packet.size()).is_equal(InputChannel.HEADER_BYTES + 3 * InputChannel.FRAME_BYTES)
	assert_array(frames.map(func(f: RefCounted) -> int: return int(f.get("tick")))).is_equal([3, 4, 5])


func test_redundancy_recovers_a_lost_packet_and_ignores_duplicates() -> void:
	# Arrange
	var tx := InputChannel.Sender.new()
	tx.frames_per_packet = 3
	var rx := InputChannel.Receiver.new()
	rx.buffer_ticks = 10
	var packets: Array = []
	for t in range(1, 6):
		packets.append(tx.push(_frame(t, InputFrame.ATTACK if t == 3 else 0)))
	# Act : le paquet du tick 3 est perdu
	for i in packets.size():
		if i != 2:
			rx.receive(packets[i])
	var ticks: Array = []
	var attack_seen := false
	var f: RefCounted = rx.pop()
	while f != null:
		ticks.append(int(f.get("tick")))
		attack_seen = attack_seen or int(f.get("buttons")) & InputFrame.ATTACK != 0
		f = rx.pop()
	# Assert : chaque tick une seule fois, dans l'ordre, l'appui du tick perdu rattrapé
	assert_array(ticks).is_equal([1, 2, 3, 4, 5])
	assert_bool(attack_seen).is_true()
	assert_int(rx.duplicates).is_equal(1 + 1 + 2)   # tick 1 dans p2 ; tick 2 dans p4 ; ticks 3, 4 dans p5


func test_older_packet_arriving_late_is_dropped() -> void:
	# Arrange : paquets [4,5,6] puis, en retard, [1,2,3]
	var rx := InputChannel.Receiver.new()
	rx.receive(InputChannel.encode([_frame(4), _frame(5), _frame(6)]))
	# Act
	var added := rx.receive(InputChannel.encode([_frame(1), _frame(2), _frame(3)]))
	# Assert
	assert_int(added).is_equal(0)
	assert_int(rx.pending()).is_equal(3)
	assert_int(rx.last_tick).is_equal(6)


func test_malformed_packets_are_ignored_and_counted() -> void:
	var rx := InputChannel.Receiver.new()
	assert_int(rx.receive(PackedByteArray())).is_equal(0)
	assert_int(rx.receive(PackedByteArray([2, 0, 0]))).is_equal(0)
	assert_int(rx.receive(PackedByteArray([InputChannel.MAX_FRAMES + 1]))).is_equal(0)
	assert_int(rx.malformed).is_equal(3)


func test_backlog_is_merged_without_losing_a_press() -> void:
	# Arrange : 6 trames arrivées d'un coup, tampon de 3
	var rx := InputChannel.Receiver.new()
	rx.buffer_ticks = 3
	rx.receive(InputChannel.encode([_frame(1, InputFrame.DASH), _frame(2), _frame(3)]))
	rx.receive(InputChannel.encode([_frame(4), _frame(5), _frame(6)]))
	# Act
	var first: RefCounted = rx.pop()
	# Assert : 3 anciennes fusionnées dans la 4e (le dash est gardé), 2 restent en attente
	assert_int(int(first.get("tick"))).is_equal(4)
	assert_int(int(first.get("buttons")) & InputFrame.DASH).is_equal(InputFrame.DASH)
	assert_int(rx.merged).is_equal(3)
	assert_int(rx.pending()).is_equal(2)


func test_alternating_far_ticks_cannot_grow_the_buffer_without_bound() -> void:
	# Arrange : un client hostile alterne des ticks très éloignés (chacun passe pour une remise à zéro du compteur)
	var rx := InputChannel.Receiver.new()
	# Act : 200 paquets, jamais consommés
	for i in 100:
		rx.receive(InputChannel.encode([_frame(5000 + i, InputFrame.ATTACK if i == 0 else 0)]))
		rx.receive(InputChannel.encode([_frame(1 + i)]))
	# Assert : borné, rien d'autre que des fusions (l'appui de la première trame n'est pas perdu)
	assert_int(rx.pending()).is_equal(InputChannel.MAX_PENDING)
	assert_int(rx.merged).is_equal(200 - InputChannel.MAX_PENDING)
	var any_attack := false
	var f: RefCounted = rx.pop()
	while f != null:
		any_attack = any_attack or int(f.get("buttons")) & InputFrame.ATTACK != 0
		f = rx.pop()
	assert_bool(any_attack).is_true()


func test_counter_reset_of_the_guest_is_accepted() -> void:
	var rx := InputChannel.Receiver.new()
	rx.receive(InputChannel.encode([_frame(5000)]))
	assert_int(rx.receive(InputChannel.encode([_frame(1)]))).is_equal(1)
	assert_int(rx.last_tick).is_equal(1)


func test_nine_frames_per_packet_cover_a_burst_of_eight_lost_packets() -> void:
	# Arrange : réglage par défaut (9 trames), 8 paquets perdus de suite (ticks 5 à 12)
	var tx := InputChannel.Sender.new()
	var rx := InputChannel.Receiver.new()
	rx.buffer_ticks = 30
	for t in range(1, 21):
		var packet := tx.push(_frame(t, InputFrame.DASH if t == 7 else 0))
		if t < 5 or t > 12:
			rx.receive(packet)
	# Act
	var ticks: Array = []
	var dash_at := -1
	var f: RefCounted = rx.pop()
	while f != null:
		ticks.append(int(f.get("tick")))
		if int(f.get("buttons")) & InputFrame.DASH != 0:
			dash_at = int(f.get("tick"))
		f = rx.pop()
	# Assert : aucune trame perdue, l'appui au bon tick
	assert_array(ticks).is_equal(range(1, 21))
	assert_int(dash_at).is_equal(7)


func test_packet_of_nine_frames_with_aim_stays_under_a_hundred_bytes() -> void:
	# Arrange
	var tx := InputChannel.Sender.new()
	var packet := PackedByteArray()
	# Act
	for t in range(1, 12):
		packet = tx.push(_frame(t))
	# Assert : 5 + 9 × 10 = 95 octets avec la visée (≈ 5,7 ko/s à 60 paquets par seconde)
	assert_int(packet.size()).is_equal(95)


func test_aim_survives_the_network_within_a_hundredth_of_a_degree() -> void:
	# Arrange : visée à droite et vers le haut, puis tangage absurde
	var f: RefCounted = _frame(3).call("with_aim", 0.8, 0.6)
	var wild: RefCounted = _frame(4).call("with_aim", 0.0, 9.0)
	# Act
	var got: Array = InputChannel.decode(InputChannel.encode([f, wild]))
	# Assert
	assert_float(float(got[0].get("aim_yaw"))).is_equal_approx(0.8, 0.0002)
	assert_float(float(got[0].get("aim_pitch"))).is_equal_approx(0.6, 0.0002)
	assert_float(float(got[1].get("aim_pitch"))).is_equal_approx(PI * 0.5, 0.0002)


func test_encode_keeps_only_the_consecutive_ticks_ending_with_the_last_frame() -> void:
	# Act
	var frames: Array = InputChannel.decode(InputChannel.encode([_frame(1), _frame(5), _frame(6)]))
	# Assert
	assert_array(frames.map(func(f: RefCounted) -> int: return int(f.get("tick")))).is_equal([5, 6])


func test_sender_restarts_its_history_when_ticks_jump() -> void:
	# Arrange : nouveau héros, compteur reparti de 100
	var tx := InputChannel.Sender.new()
	for t in range(1, 4):
		tx.push(_frame(t))
	# Act
	var frames: Array = InputChannel.decode(tx.push(_frame(100)))
	# Assert
	assert_array(frames.map(func(f: RefCounted) -> int: return int(f.get("tick")))).is_equal([100])


func test_yaw_is_wrapped_and_quantised_identically_on_both_sides() -> void:
	# Arrange : lacet de caméra cumulé au-delà d'un tour
	var f := InputFrame.make(1, Vector2.ZERO, 4.0, 0)
	# Act
	var once: RefCounted = InputChannel.as_received(f)
	var twice: RefCounted = InputChannel.as_received(once)
	# Assert : ramené dans [−π, π), à 0,0001 rad près, et stable (l'invité simule ce que l'hôte lit)
	assert_float(float(once.get("yaw"))).is_equal_approx(4.0 - TAU, 0.0001)
	assert_float(float(twice.get("yaw"))).is_equal(float(once.get("yaw")))


## Audit point 11 : une trame trop en avance du tick de l'hôte est rejetée (puis reprise une fois le tick rattrapé).
func test_frame_too_far_ahead_of_the_host_tick_is_rejected() -> void:
	# Arrange : référence prise à la première trame (tick 10 reçu au tick 100 de l'hôte), avance au plus 45 ticks
	var rx := InputChannel.Receiver.new()
	rx.max_lead_ticks = 45
	rx.receive(InputChannel.encode([_frame(10)]), 100)
	# Act : tick 100 reçu au tick 101 de l'hôte (89 ticks d'avance), puis au tick 150 (40 ticks : permis)
	var early := rx.receive(InputChannel.encode([_frame(100)]), 101)
	var later := rx.receive(InputChannel.encode([_frame(100)]), 150)
	# Assert
	assert_int(early).is_equal(0)
	assert_int(int(rx.get("ahead"))).is_equal(1)
	assert_int(later).is_equal(1)


## Audit point 11 : un invité en avance pendant max_lead_ticks ticks de suite (hôte figé) n'est pas bloqué pour toujours.
func test_guest_ahead_for_long_after_a_host_freeze_is_reanchored() -> void:
	# Arrange : l'hôte a perdu 120 ticks (figé) : l'invité est 120 ticks en avance
	var rx := InputChannel.Receiver.new()
	rx.max_lead_ticks = 45
	rx.receive(InputChannel.encode([_frame(10)]), 100)
	# Act : une trame neuve par tick de l'hôte
	var accepted := 0
	for i in 60:
		accepted += rx.receive(InputChannel.encode([_frame(131 + i)]), 101 + i)
	# Assert : rejetées pendant 45 ticks, puis reprises
	assert_int(int(rx.get("reanchored"))).is_equal(1)
	assert_int(accepted).is_greater(0)
