extends GdUnitTestSuite
## Plan multijoueur E09a / ADR-0016 point 4 : reconnexion par (emplacement, secret) dans le délai de grâce compté en
## TICKS (net.json > reconnect_grace_s × 60) : bon secret = même emplacement ; mauvais secret refusé ; délai dépassé =
## parti (emplacement libéré).

const SlotRegistry := preload("res://src/net/slot_registry.gd")

## 60 s de grâce = 3 600 ticks.
const GRACE_TICKS := 3600
const LOST_AT := 1000


var reg: RefCounted
var secret: PackedByteArray


func before_test() -> void:
	reg = SlotRegistry.from_config({"max_players": 4, "reconnect_grace_s": 60.0})
	reg.call("register_host")
	reg.call("accept", 1001)
	secret = reg.call("secret_for", 2)
	reg.call("peer_lost", 1001, LOST_AT)


func test_grace_is_counted_in_match_ticks() -> void:
	assert_int(int(reg.get("grace_ticks"))).is_equal(GRACE_TICKS)
	assert_int(SlotRegistry.grace_ticks_for(0.5)).is_equal(30)


func test_right_secret_within_grace_gets_the_same_slot_back() -> void:
	# Act : nouveau pair (l'identifiant Godot change à chaque connexion), au dernier tick du délai
	var ok := bool(reg.call("try_rejoin", 2002, 2, secret, LOST_AT + GRACE_TICKS))
	# Assert
	assert_bool(ok).is_true()
	assert_int(int(reg.call("slot_for_sender", 2002))).is_equal(2)
	assert_bool(bool(reg.call("is_absent", 2))).is_false()


func test_wrong_secret_is_refused() -> void:
	var wrong := secret.duplicate()
	wrong[0] = (wrong[0] + 1) % 256
	assert_bool(bool(reg.call("try_rejoin", 2002, 2, wrong, LOST_AT + 10))).is_false()
	assert_bool(bool(reg.call("try_rejoin", 2002, 2, PackedByteArray(), LOST_AT + 10))).is_false()
	# Le bon secret présenté pour un autre emplacement ne vaut rien non plus
	assert_bool(bool(reg.call("try_rejoin", 2002, 3, secret, LOST_AT + 10))).is_false()
	assert_bool(bool(reg.call("is_absent", 2))).is_true()


func test_after_grace_the_player_is_gone_and_the_secret_is_dead() -> void:
	# Act : un tick après le délai
	var gone: Array[int] = reg.call("expire", LOST_AT + GRACE_TICKS + 1)
	var late := bool(reg.call("try_rejoin", 2002, 2, secret, LOST_AT + GRACE_TICKS + 2))
	# Assert
	assert_array(gone).is_equal([2])
	assert_bool(late).is_false()
	assert_int(int(reg.call("count"))).is_equal(1)


func test_late_rejoin_is_refused_even_before_expire_runs() -> void:
	assert_bool(bool(reg.call("try_rejoin", 2002, 2, secret, LOST_AT + GRACE_TICKS + 1))).is_false()


func test_absent_slot_stays_reserved_for_its_player() -> void:
	# Arrange : 2 autres invités, l'emplacement 2 attend sa reconnexion
	reg.call("accept", 1003)
	reg.call("accept", 1004)
	# Act : un nouveau venu
	var slot := int(reg.call("accept", 1005))
	# Assert
	assert_int(slot).is_equal(-1)
	assert_bool(bool(reg.call("awaiting_rejoin"))).is_true()


func test_holds_secret_checks_the_slot_secret_present_or_absent_and_nothing_else() -> void:
	# Absent (coupé) : son secret est reconnu, un autre non ; place libre ou inconnue : jamais
	var wrong := secret.duplicate()
	wrong[0] = wrong[0] ^ 0xFF
	assert_bool(bool(reg.call("holds_secret", 2, secret))).is_true()
	assert_bool(bool(reg.call("holds_secret", 2, wrong))).is_false()
	assert_bool(bool(reg.call("holds_secret", 3, secret))).is_false()
	# Présent (revenu) : toujours reconnu
	reg.call("try_rejoin", 2002, 2, secret, LOST_AT + 10)
	assert_bool(bool(reg.call("holds_secret", 2, secret))).is_true()
	# Libéré : plus rien
	reg.call("release", 2)
	assert_bool(bool(reg.call("holds_secret", 2, secret))).is_false()
