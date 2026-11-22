extends GdUnitTestSuite
## Plan multijoueur E09a / ADR-0016 point 2 : un invité accepté reçoit un emplacement et son secret ; au-delà de
## max_players (hôte compris), le suivant est refusé ; le secret vient de Crypto (16 octets), jamais de Rng.

const SlotRegistry := preload("res://src/net/slot_registry.gd")
const Rng := preload("res://src/core/rng.gd")

const CFG := {"max_players": 4, "reconnect_grace_s": 60.0}


func _registry() -> RefCounted:
	var reg: RefCounted = SlotRegistry.from_config(CFG)
	reg.call("register_host")
	return reg


func test_host_takes_slot_one() -> void:
	var reg := _registry()
	assert_int(int(reg.call("slot_for_sender", SlotRegistry.HOST_PEER))).is_equal(1)


func test_guests_get_the_next_free_slots_in_order() -> void:
	# Arrange
	var reg := _registry()
	# Act
	var slots := [int(reg.call("accept", 1001)), int(reg.call("accept", 1002)), int(reg.call("accept", 1003))]
	# Assert
	assert_array(slots).is_equal([2, 3, 4])
	assert_int(int(reg.call("slot_for_sender", 1002))).is_equal(3)
	assert_int(int(reg.call("count"))).is_equal(4)


func test_fourth_guest_is_refused_when_four_players_are_in() -> void:
	# Arrange : hôte + 3 invités = 4 joueurs
	var reg := _registry()
	for pid in [1001, 1002, 1003]:
		reg.call("accept", pid)
	# Act : 4e invité (5e joueur), puis un 5e
	var fourth := int(reg.call("accept", 1004))
	var fifth := int(reg.call("accept", 1005))
	# Assert
	assert_int(fourth).is_equal(-1)
	assert_int(fifth).is_equal(-1)
	assert_int(int(reg.call("count"))).is_equal(4)


func test_a_freed_slot_can_be_taken_again() -> void:
	var reg := _registry()
	for pid in [1001, 1002, 1003]:
		reg.call("accept", pid)
	reg.call("release", 3)
	assert_int(int(reg.call("accept", 1009))).is_equal(3)


func test_same_peer_is_not_accepted_twice() -> void:
	var reg := _registry()
	assert_int(int(reg.call("accept", 1001))).is_equal(2)
	assert_int(int(reg.call("accept", 1001))).is_equal(-1)
	assert_int(int(reg.call("accept", 0))).is_equal(-1)


func test_each_guest_gets_its_own_128_bit_secret_without_touching_rng() -> void:
	# Arrange : état du hasard de gameplay avant
	Rng.begin_match(424242)
	var before := Rng.snapshot()
	var reg := _registry()
	# Act
	reg.call("accept", 1001)
	reg.call("accept", 1002)
	var a: PackedByteArray = reg.call("secret_for", 2)
	var b: PackedByteArray = reg.call("secret_for", 3)
	# Assert : 16 octets, différents, et aucun flux de Rng créé ni avancé
	assert_int(a.size()).is_equal(16)
	assert_int(b.size()).is_equal(16)
	assert_bool(a == b).is_false()
	assert_int((reg.call("secret_for", 1) as PackedByteArray).size()).is_equal(0)
	assert_dict(Rng.snapshot()).is_equal(before)
