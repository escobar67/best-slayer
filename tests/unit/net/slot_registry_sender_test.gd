extends GdUnitTestSuite
## Plan multijoueur E09a / E11b : `slot_for_sender` est la seule source de l'emplacement d'un message reçu par l'hôte.
## Un expéditeur inconnu (jamais accepté, ou parti) donne −1 : le message est ignoré et compté.

const SlotRegistry := preload("res://src/net/slot_registry.gd")


func _registry() -> RefCounted:
	var reg: RefCounted = SlotRegistry.from_config({"max_players": 4, "reconnect_grace_s": 60.0})
	reg.call("register_host")
	reg.call("accept", 1001)
	return reg


func test_unknown_sender_gives_minus_one_and_is_counted() -> void:
	# Arrange
	var reg := _registry()
	# Act
	var slot := int(reg.call("slot_for_sender", 777))
	var again := int(reg.call("slot_for_sender", 778))
	# Assert
	assert_int(slot).is_equal(-1)
	assert_int(again).is_equal(-1)
	assert_int(int(reg.get("unknown_senders"))).is_equal(2)


func test_known_sender_is_not_counted() -> void:
	var reg := _registry()
	assert_int(int(reg.call("slot_for_sender", 1001))).is_equal(2)
	assert_int(int(reg.get("unknown_senders"))).is_equal(0)


func test_disconnected_peer_is_unknown_while_its_slot_waits() -> void:
	# Arrange
	var reg := _registry()
	# Act : coupure au tick 100
	var slot := int(reg.call("peer_lost", 1001, 100))
	# Assert : l'emplacement est gardé, mais l'ancien pair ne peut plus parler en son nom
	assert_int(slot).is_equal(2)
	assert_bool(bool(reg.call("is_absent", 2))).is_true()
	assert_int(int(reg.call("slot_for_sender", 1001))).is_equal(-1)
	assert_int(int(reg.get("unknown_senders"))).is_equal(1)


func test_released_slot_forgets_its_peer() -> void:
	var reg := _registry()
	reg.call("release", 2)
	assert_int(int(reg.call("slot_for_sender", 1001))).is_equal(-1)
	assert_int(int(reg.call("slot_of_peer", 1001))).is_equal(-1)
	assert_int(int(reg.call("count"))).is_equal(1)
