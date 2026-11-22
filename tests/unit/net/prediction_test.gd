extends GdUnitTestSuite
## Couvre : plan multijoueur E19b (prédiction et réconciliation du héros local de l'invité, ADR-0015 point 6) :
## accusé de l'hôte (codec), écart sous le seuil ignoré, rejeu des vitesses non confirmées, correction douce sous
## 0,5 m et saut au-delà, recul de l'hôte rejoué, dilatation d'horloge bornée à ±5 %. Sans réseau ni physique (rejeu
## sans corps fantôme : position + vitesse × dt).

const Prediction := preload("res://src/net/prediction.gd")

const DT := 1.0 / 60.0
const WALK := Vector3(7.0, 0.0, 0.0)


## Historique de `n` ticks (1 à n) à vitesse constante `vel` depuis l'origine, déjà aligné sur l'hôte (premier accusé
## exact au tick 1).
func _walked(n: int, vel: Vector3) -> RefCounted:
	var p: RefCounted = Prediction.new()
	for t in range(1, n + 1):
		p.call("record", t, vel, true, vel * DT * float(t))
	p.call("reconcile", {"tick": 1, "pos": vel * DT, "vel": vel, "stagger": 0, "flags": Prediction.ACK_FLOOR},
		vel * DT * float(n))
	return p


func test_ack_round_trips_tick_position_velocity_and_buffer() -> void:
	# Arrange
	var bytes := Prediction.encode_ack(4321, Vector3(1.5, 0.25, -3.0), Vector3(7.0, -2.0, 0.5), 12,
		Prediction.ACK_FLOOR, 1.7, 3, 2, 41, 300)
	# Act
	var ack := Prediction.decode_ack(bytes)
	# Assert
	assert_int(bytes.size()).is_equal(Prediction.ACK_BYTES)
	assert_int(int(ack["tick"])).is_equal(4321)
	assert_vector(ack["pos"]).is_equal(Vector3(1.5, 0.25, -3.0))
	assert_vector(ack["vel"]).is_equal(Vector3(7.0, -2.0, 0.5))
	assert_int(int(ack["stagger"])).is_equal(12)
	assert_int(int(ack["flags"])).is_equal(Prediction.ACK_FLOOR)
	assert_float(float(ack["depth"])).is_equal_approx(1.7, 0.001)
	assert_int(int(ack["starved"])).is_equal(3)
	assert_int(int(ack["combo"])).is_equal(2)
	assert_int(int(ack["dash_cd"])).is_equal(41)
	assert_int(int(ack["skill_cd"])).is_equal(300)   # au-delà d'un octet : recharges de 5 s


func test_ack_with_wrong_size_or_non_finite_value_is_rejected() -> void:
	# Arrange
	var bad := Prediction.encode_ack(1, Vector3.ZERO, Vector3.ZERO, 0, 0, 0.0, 0)
	bad.encode_float(4, NAN)
	# Act / Assert
	assert_dict(Prediction.decode_ack(PackedByteArray([1, 2, 3]))).is_empty()
	assert_dict(Prediction.decode_ack(bad)).is_empty()


func test_matching_ack_changes_nothing_and_replays_nothing() -> void:
	# Arrange : l'hôte a calculé la même position que l'invité au tick 3
	var p := _walked(10, WALK)
	var ack := {"tick": 3, "pos": WALK * DT * 3.0, "vel": WALK, "stagger": 0, "flags": Prediction.ACK_FLOOR}
	# Act
	var r: Dictionary = p.call("reconcile", ack, WALK * DT * 10.0)
	# Assert
	assert_dict(r).is_empty()
	assert_int(int(p.get("counters")["replays"])).is_equal(0)
	assert_int(int(p.call("pending"))).is_equal(8)   # ticks 3 à 10 : le tick 3 sert de base au prochain accusé


func test_small_error_replays_unconfirmed_velocities_from_confirmed_position() -> void:
	# Arrange : chez l'hôte, le héros est 0,3 m plus loin en z au tick 2 (poussé)
	var p := _walked(10, WALK)
	var shift := Vector3(0.0, 0.0, 0.3)
	var ack := {"tick": 2, "pos": WALK * DT * 2.0 + shift, "vel": WALK, "stagger": 0, "flags": Prediction.ACK_FLOOR}
	var current := WALK * DT * 10.0
	# Act
	var r: Dictionary = p.call("reconcile", ack, current)
	# Assert : les 8 ticks non confirmés sont rejoués depuis la position confirmée ; correction douce
	assert_vector(r["pos"]).is_equal_approx(current + shift, Vector3.ONE * 0.0001)
	assert_int(int(r["replayed"])).is_equal(8)
	assert_bool(bool(r["snap"])).is_false()
	assert_vector(p.call("predicted_at", 10)).is_equal_approx(current + shift, Vector3.ONE * 0.0001)


func test_correction_over_half_a_metre_is_a_visible_snap() -> void:
	# Arrange
	var p := _walked(10, WALK)
	var ack := {"tick": 2, "pos": WALK * DT * 2.0 + Vector3(0.0, 0.0, 0.8), "vel": WALK, "stagger": 0, "flags": 0}
	# Act
	var r: Dictionary = p.call("reconcile", ack, WALK * DT * 10.0)
	# Assert
	assert_bool(bool(r["snap"])).is_true()
	assert_int(int(p.get("counters")["snaps"])).is_equal(1)


func test_knockback_from_host_is_replayed_with_deceleration_and_kept_smooth() -> void:
	# Arrange : l'invité a marché sur place (vitesse nulle) ; l'hôte dit « reculé à 12 m/s, étourdi 15 ticks » au tick 1
	var p := _walked(10, Vector3.ZERO)
	var ack := {"tick": 1, "pos": Vector3.ZERO, "vel": Vector3(12.0, 0.0, 0.0), "stagger": 15, "flags": Prediction.ACK_FLOOR}
	# Act
	var r: Dictionary = p.call("reconcile", ack, Vector3.ZERO)
	# Assert : 9 ticks à 12 m/s freinés de 30 m/s² (0,5 m/s par tick) : Σ (12 − 0,5 k) / 60 pour k = 1..9
	var expected := 0.0
	for k in range(1, 10):
		expected += (12.0 - 0.5 * float(k)) * DT
	assert_float((r["pos"] as Vector3).x).is_equal_approx(expected, 0.0001)
	assert_int(int(r["stagger"])).is_equal(6)
	assert_float((r["vel"] as Vector3).x).is_equal_approx(12.0 - 0.5 * 9.0, 0.0001)
	assert_bool(bool(r["snap"])).is_false()   # près de 1,6 m, mais un recul est gommé, pas posé
	assert_int(int(p.get("counters")["knockbacks"])).is_equal(1)


func test_ack_for_unknown_tick_is_counted_and_ignored() -> void:
	# Arrange
	var p := _walked(5, WALK)
	# Act
	var r: Dictionary = p.call("reconcile", {"tick": 40, "pos": Vector3.ZERO, "vel": Vector3.ZERO, "stagger": 0, "flags": 0},
		Vector3.ZERO)
	# Assert
	assert_dict(r).is_empty()
	assert_int(int(p.get("counters")["unmatched"])).is_equal(1)


func test_host_buffer_below_target_speeds_guest_up_within_five_percent() -> void:
	# Arrange : cible de 2 trames en attente chez l'hôte, 4 % par trame d'écart
	var p: RefCounted = Prediction.new()
	p.set("buffer_target", 2.0)
	# Act / Assert
	assert_float(float(p.call("on_depth", 1.5, 0))).is_equal_approx(1.02, 0.0001)   # 0,5 trame de retard × 4 %
	assert_float(float(p.call("on_depth", 0.0, 0))).is_equal_approx(1.05, 0.0001)   # borné à +5 %
	assert_float(float(p.call("on_depth", 9.0, 0))).is_equal_approx(0.95, 0.0001)   # borné à −5 %
	assert_float(float(p.call("on_depth", 2.0, 0))).is_equal_approx(1.0, 0.0001)


func test_starved_host_is_counted_but_only_depth_sets_the_pace() -> void:
	# Arrange : tampon au-dessus de la cible, une trame a pourtant manqué (rafale de deux pas physiques chez l'hôte)
	var p: RefCounted = Prediction.new()
	p.set("buffer_target", 2.0)
	# Act
	var d: float = p.call("on_depth", 3.0, 1)
	# Assert : l'invité ralentit (tampon trop plein) ; le manque est compté
	assert_float(d).is_less(1.0)
	assert_int(int(p.get("counters")["starved"])).is_equal(1)


func test_visual_offset_decays_to_zero() -> void:
	# Arrange
	var o := Vector3(0.4, 0.0, 0.0)
	# Act
	for i in 40:
		o = Prediction.decay_offset(o, 0.8)
	# Assert
	assert_vector(o).is_equal(Vector3.ZERO)


func test_first_ack_aligns_on_host_spawn_without_counting_a_snap() -> void:
	# Arrange : l'invité est apparu ailleurs que chez l'hôte (10 m)
	var p: RefCounted = Prediction.new()
	for t in range(1, 6):
		p.call("record", t, Vector3.ZERO, true, Vector3.ZERO)
	# Act
	var r: Dictionary = p.call("reconcile", {"tick": 1, "pos": Vector3(10.0, 0.0, 0.0), "vel": Vector3.ZERO, "stagger": 0,
		"flags": Prediction.ACK_FLOOR}, Vector3.ZERO)
	# Assert : posé au point de l'hôte, mais ni saut compté, ni écart
	assert_bool(bool(r["snap"])).is_true()
	assert_int(int(p.get("counters")["snaps"])).is_equal(0)
	assert_int(int(p.get("counters")["aligned"])).is_equal(1)
	assert_int(int(p.get("counters")["err_n"])).is_equal(0)


func test_error_under_one_centimetre_is_carried_over_without_replay() -> void:
	# Arrange : 5 mm d'écart au tick 4 (reste d'un rejeu contre une caisse)
	var p := _walked(10, WALK)
	var drift := Vector3(0.0, 0.0, 0.005)
	var current := WALK * DT * 10.0
	# Act
	var r: Dictionary = p.call("reconcile", {"tick": 4, "pos": WALK * DT * 4.0 + drift, "vel": WALK, "stagger": 0,
		"flags": Prediction.ACK_FLOOR}, current)
	# Assert : l'écart est reporté sur la position actuelle et l'historique, sans rejeu physique
	assert_vector(r["pos"]).is_equal_approx(current + drift, Vector3.ONE * 0.00001)
	assert_int(int(r["replayed"])).is_equal(0)
	assert_int(int(p.get("counters")["replays"])).is_equal(0)
	assert_vector(p.call("predicted_at", 10)).is_equal_approx(current + drift, Vector3.ONE * 0.00001)


func test_discrete_state_is_read_back_and_shifted_after_the_resync_tick() -> void:
	# Arrange : coups 0, 1, 2 aux ticks 1 à 3, recharge du dash 10, 9, 8
	var p: RefCounted = Prediction.new()
	for t in range(1, 4):
		p.call("record", t, Vector3.ZERO, true, Vector3.ZERO, t - 1, 11 - t)
	# Act : l'hôte avait un coup d'avance et 2 ticks de recharge en plus au tick 2
	p.call("shift_discrete", 2, 1, 3, 2)
	# Assert : le tick 1 ne bouge pas ; le tick recalé et les suivants sont décalés
	assert_array(p.call("discrete_at", 1)).is_equal([0, 10, 0, 0, -1])
	assert_array(p.call("discrete_at", 2)).is_equal([2, 11, 0, 0, -1])
	assert_array(p.call("discrete_at", 3)).is_equal([0, 10, 0, 0, -1])
	assert_array(p.call("discrete_at", 9)).is_empty()


func test_respawn_jump_after_death_is_an_alignment_not_a_snap() -> void:
	# Arrange : le héros est à terre chez l'hôte (tick 2), puis réapparaît 12 m plus loin (tick 3)
	var p := _walked(10, Vector3.ZERO)
	p.call("reconcile", {"tick": 2, "pos": Vector3.ZERO, "vel": Vector3.ZERO, "stagger": 0, "flags": Prediction.ACK_DEAD},
		Vector3.ZERO)
	# Act
	var r: Dictionary = p.call("reconcile", {"tick": 3, "pos": Vector3(12.0, 0.0, 0.0), "vel": Vector3.ZERO, "stagger": 0,
		"flags": Prediction.ACK_FLOOR}, Vector3.ZERO)
	# Assert
	assert_bool(bool(r["snap"])).is_true()
	assert_int(int(p.get("counters")["snaps"])).is_equal(0)
	assert_int(int(p.get("counters")["aligned"])).is_equal(1)


func test_kit_step_outside_the_slide_is_replayed_from_the_confirmed_position() -> void:
	# Arrange : au tick 3, un pas de kit de 4,8 m (Aller-retour de Demain-9) avant le glissement ; l'hôte confirme le tick 2
	# avec le héros 0,3 m à côté
	var p: RefCounted = Prediction.new()
	var pos := Vector3.ZERO
	for t in range(1, 6):
		var pre := Vector3(0.0, 0.0, -4.8) if t == 3 else Vector3.ZERO
		pos += pre + WALK * DT
		p.call("record", t, WALK, true, pos, -1, 0, 0, pre)
	p.call("reconcile", {"tick": 1, "pos": WALK * DT, "vel": WALK, "stagger": 0, "flags": Prediction.ACK_FLOOR}, pos)
	var shift := Vector3(0.3, 0.0, 0.0)
	# Act
	var r: Dictionary = p.call("reconcile", {"tick": 2, "pos": WALK * DT * 2.0 + shift, "vel": WALK, "stagger": 0,
		"flags": Prediction.ACK_FLOOR}, pos)
	# Assert : le pas du kit est rejoué, pas perdu
	assert_vector(r["pos"]).is_equal_approx(pos + shift, Vector3.ONE * 0.0001)


func test_lock_decided_by_host_is_replayed_as_a_braking_hero() -> void:
	# Arrange : l'invité marchait à 7 m/s ; l'hôte dit « bloqué 8 ticks » au tick 1 (percée ratée chez lui)
	var p := _walked(10, WALK)
	p.set("lock_decel_floor", 60.0)
	# Act
	var r: Dictionary = p.call("reconcile", {"tick": 1, "pos": WALK * DT, "vel": WALK, "stagger": 0,
		"flags": Prediction.ACK_FLOOR, "lock": 8}, WALK * DT * 10.0)
	# Assert : 7 ticks freinés de 1 m/s par tick (6, 5… 0 m/s), puis les 2 derniers ticks rejoués à 7 m/s
	assert_float((r["pos"] as Vector3).x).is_equal_approx((7.0 + 6.0 + 5.0 + 4.0 + 3.0 + 2.0 + 1.0 + 0.0 + 7.0 + 7.0) * DT, 0.0001)


func test_vertical_speed_decided_by_host_is_replayed_as_a_fall() -> void:
	# Arrange : l'invité marchait au sol ; l'hôte dit « bond à 5 m/s » au tick 1 (ultime lancé chez lui)
	var p := _walked(4, WALK)
	p.set("gravity", 21.6)
	# Act
	var r: Dictionary = p.call("reconcile", {"tick": 1, "pos": WALK * DT, "vel": Vector3(7.0, 5.0, 0.0), "stagger": 0,
		"flags": 0}, WALK * DT * 4.0)
	# Assert : 3 ticks rejoués en l'air, vitesse verticale 5 m/s freinée par la gravité
	var y := 0.0
	var vy := 5.0
	for i in 3:
		vy -= 21.6 * DT
		y += vy * DT
	assert_float((r["pos"] as Vector3).y).is_equal_approx(y, 0.0001)
	assert_float((r["vel"] as Vector3).y).is_equal_approx(vy, 0.0001)
