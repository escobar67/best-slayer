extends GdUnitTestSuite
## Plan multijoueur E11a / ADR-0016 point 3 : le « bonjour » de l'invité porte la version du protocole en PREMIER champ,
## puis data_version, content_hash, gen_version et la version du jeu ; l'hôte refuse avec un motif clair dans cet ordre.

const Handshake := preload("res://src/net/handshake.gd")
const GameData := preload("res://src/core/game_data.gd")
const ArenaLayout := preload("res://src/levels/arena/arena_layout.gd")

## Hôte au protocole courant (2 depuis le salon et la reconnexion, E23-E26).
const HOST := {"protocol": Handshake.PROTOCOL_VERSION, "data_version": 29, "content_hash": "abc", "gen_version": 1, "version_id": "0.1.0-b3-d29"}


func _guest(changes: Dictionary = {}) -> Dictionary:
	var g := HOST.duplicate()
	g["transport"] = "enet"
	g["hero_id"] = "breche"
	g.merge(changes, true)
	return Handshake.decode_hello(Handshake.encode_hello(g))


func test_same_versions_are_accepted() -> void:
	var verdict := Handshake.check(_guest(), HOST)
	assert_bool(bool(verdict["ok"])).is_true()


func test_protocol_is_the_first_field_on_two_bytes() -> void:
	# Arrange / Act
	var bytes := Handshake.encode_hello(HOST)
	# Assert : lisible sans décoder la suite
	assert_int(bytes.decode_u16(0)).is_equal(Handshake.PROTOCOL_VERSION)


func test_other_protocol_is_refused_even_if_the_rest_is_unreadable() -> void:
	# Arrange : un client d'un protocole futur, au format inconnu
	var future := Handshake.PROTOCOL_VERSION + 1
	var bytes := PackedByteArray([future, 0, 0xFF, 0x13, 0x37])
	# Act
	var verdict := Handshake.check(Handshake.decode_hello(bytes), HOST)
	# Assert
	assert_dict(verdict).is_equal({"ok": false, "code": "protocol", "guest": str(future),
		"host": str(Handshake.PROTOCOL_VERSION)})


func test_guest_of_the_previous_protocol_is_refused_with_both_versions() -> void:
	# Un invité d'avant le salon et la reconnexion (protocole 1) : refusé avec un motif clair
	var old := HOST.duplicate()
	old["protocol"] = 1
	var verdict := Handshake.check(Handshake.decode_hello(Handshake.encode_hello(old)), HOST)
	assert_dict(verdict).is_equal({"ok": false, "code": "protocol", "guest": "1", "host": str(Handshake.PROTOCOL_VERSION)})


func test_each_difference_is_refused_with_its_reason_and_values() -> void:
	assert_dict(Handshake.check(_guest({"data_version": 27}), HOST)) \
		.is_equal({"ok": false, "code": "data_version", "guest": "27", "host": "29"})
	assert_str(str(Handshake.check(_guest({"content_hash": "zzz"}), HOST)["code"])).is_equal("content_hash")
	assert_dict(Handshake.check(_guest({"gen_version": 2}), HOST)) \
		.is_equal({"ok": false, "code": "gen_version", "guest": "2", "host": "1"})
	assert_dict(Handshake.check(_guest({"version_id": "0.1.0-b4-d29"}), HOST)) \
		.is_equal({"ok": false, "code": "game_version", "guest": "0.1.0-b4-d29", "host": "0.1.0-b3-d29"})


func test_data_version_is_checked_before_the_content_hash() -> void:
	var verdict := Handshake.check(_guest({"data_version": 27, "content_hash": "zzz", "gen_version": 9}), HOST)
	assert_str(str(verdict["code"])).is_equal("data_version")


func test_missing_or_garbage_fields_are_malformed() -> void:
	assert_str(str(Handshake.check({}, HOST)["code"])).is_equal("malformed")
	assert_str(str(Handshake.check(Handshake.decode_hello(PackedByteArray([1])), HOST)["code"])).is_equal("malformed")
	assert_str(str(Handshake.check({"protocol": Handshake.PROTOCOL_VERSION, "data_version": "29"}, HOST)["code"])) \
		.is_equal("malformed")
	var huge := PackedByteArray()
	huge.resize(Handshake.MAX_BYTES + 1)
	huge.encode_u16(0, Handshake.PROTOCOL_VERSION)
	assert_str(str(Handshake.check(Handshake.decode_hello(huge), HOST)["code"])).is_equal("malformed")


func test_hello_never_decodes_objects() -> void:
	# Arrange : un bonjour dont le corps est un objet encodé (refusé : jamais de bytes_to_var_with_objects)
	var body := var_to_bytes_with_objects(RefCounted.new())
	var bytes := PackedByteArray([Handshake.PROTOCOL_VERSION, 0])
	bytes.append_array(body)
	# Act
	var hello := Handshake.decode_hello(bytes)
	# Assert
	assert_dict(hello).is_equal({"protocol": Handshake.PROTOCOL_VERSION})


func test_accept_reply_carries_slot_and_secret_to_the_guest() -> void:
	var secret := PackedByteArray()
	secret.resize(16)
	secret.fill(7)
	var reply := Handshake.decode_reply(Handshake.encode_accept(3, secret))
	assert_bool(bool(reply["ok"])).is_true()
	assert_int(int(reply["slot"])).is_equal(3)
	assert_bool(reply["secret"] == secret).is_true()


func test_refuse_reply_carries_the_reason() -> void:
	var reply := Handshake.decode_reply(Handshake.encode_refuse(Handshake.refusal("data_version", "27", "29")))
	assert_dict(reply).is_equal({"ok": false, "code": "data_version", "guest": "27", "host": "29"})
	assert_str(Handshake.reason_key("data_version")).is_equal("net.refuse.data_version")


func test_local_info_uses_the_game_versions() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var info := Handshake.local_info("severe")
	assert_int(int(info["data_version"])).is_equal(GameData.data_version)
	assert_str(str(info["content_hash"])).is_equal(GameData.content_hash)
	assert_int(int(info["gen_version"])).is_equal(ArenaLayout.GEN_VERSION)
	assert_str(str(info["version_id"])).ends_with("-d%d" % GameData.data_version)
	assert_bool(bool(Handshake.check(Handshake.decode_hello(Handshake.encode_hello(info)), Handshake.local_info(""))["ok"])).is_true()
