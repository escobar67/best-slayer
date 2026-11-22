extends GdUnitTestSuite
## Billet de retour d'un invité (`src/net/rejoin_ticket.gd`, plan multijoueur 2026-11-22) : utilisable seulement pour
## la même adresse, la même data_version, un emplacement d'invité, un secret de 16 octets et un dernier signe de vie
## dans le délai de grâce. Et la décision du profil au lancement (`ProfileService.rejoin_pending`).

const RejoinTicket := preload("res://src/net/rejoin_ticket.gd")
const ProfileServiceScript := preload("res://src/core/profile_service.gd")
const DirectLobby := preload("res://src/net/direct_lobby.gd")

const NOW := 1_763_800_000
const TARGET := "100.64.0.7:24680"


func _secret() -> PackedByteArray:
	var s := PackedByteArray()
	for i in RejoinTicket.SECRET_BYTES:
		s.append(i * 7 + 3)
	return s


## Billet tel qu'il revient du disque (JSON : les nombres sont des flottants).
func _from_disk(ticket: Dictionary) -> Dictionary:
	return JSON.parse_string(JSON.stringify(ticket))


func test_fresh_ticket_for_the_same_host_gives_back_slot_and_secret() -> void:
	# Arrange
	var t := _from_disk(RejoinTicket.make(TARGET, 3, _secret(), NOW - 20, 37))
	# Act
	var got := RejoinTicket.usable(t, TARGET, NOW, 60.0, 37)
	# Assert
	assert_int(int(got["slot"])).is_equal(3)
	assert_array(Array(got["secret"])).is_equal(Array(_secret()))


func test_ticket_is_refused_for_another_host_another_data_version_or_after_the_grace_delay() -> void:
	var t := _from_disk(RejoinTicket.make(TARGET, 2, _secret(), NOW - 20, 37))
	assert_dict(RejoinTicket.usable(t, "100.64.0.8:24680", NOW, 60.0, 37)).is_empty()
	assert_dict(RejoinTicket.usable(t, TARGET, NOW, 60.0, 38)).is_empty()
	assert_dict(RejoinTicket.usable(t, TARGET, NOW + 41, 60.0, 37)).is_empty()
	assert_dict(RejoinTicket.usable(t, TARGET, NOW - 30, 60.0, 37)).is_empty()   # signe de vie « dans le futur »


func test_ticket_of_the_host_slot_or_with_a_bad_secret_is_refused() -> void:
	assert_dict(RejoinTicket.usable(_from_disk(RejoinTicket.make(TARGET, 1, _secret(), NOW, 37)), TARGET, NOW, 60.0, 37)) \
		.is_empty()
	var short := _from_disk(RejoinTicket.make(TARGET, 2, PackedByteArray([1, 2, 3]), NOW, 37))
	assert_dict(RejoinTicket.usable(short, TARGET, NOW, 60.0, 37)).is_empty()
	var bad := _from_disk(RejoinTicket.make(TARGET, 2, _secret(), NOW, 37))
	bad["secret"] = "zz".repeat(RejoinTicket.SECRET_BYTES)
	assert_dict(RejoinTicket.usable(bad, TARGET, NOW, 60.0, 37)).is_empty()
	assert_dict(RejoinTicket.usable({}, TARGET, NOW, 60.0, 37)).is_empty()


func test_key_is_the_same_for_the_same_address_typed_differently() -> void:
	var a := RejoinTicket.key(DirectLobby.parse_target("MyPC.tail1234.ts.net", 24680))
	var b := RejoinTicket.key(DirectLobby.parse_target("mypc.tail1234.ts.net:24680", 24680))
	assert_str(a).is_equal(b)


func test_profile_keeps_a_crashed_network_run_waiting_only_while_the_ticket_is_fresh() -> void:
	var t := _from_disk(RejoinTicket.make(TARGET, 2, _secret(), NOW - 10, 37))
	assert_bool(ProfileServiceScript.rejoin_pending(t, NOW, 60.0)).is_true()
	assert_bool(ProfileServiceScript.rejoin_pending(t, NOW + 61, 60.0)).is_false()
	assert_bool(ProfileServiceScript.rejoin_pending({}, NOW, 60.0)).is_false()
