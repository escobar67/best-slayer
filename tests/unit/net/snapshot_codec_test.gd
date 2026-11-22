extends GdUnitTestSuite
## Plan multijoueur E12 / ADR-0015 point 5 : le codec d'instantanés rend ce qu'on lui donne (à la quantification près),
## tient dans un datagramme de 1 200 octets avec 4 héros et 90 entités, borne ce qui sort de l'arène, et un instantané
## d'un tick déjà appliqué est jeté. L'empreinte d'état ne dépend que des ennemis vivants et de leurs PV.

const SnapshotCodec := preload("res://src/net/snapshot_codec.gd")

## Erreur de position admise après quantification sur 16 bits de l'arène entière (mètres).
const POS_TOLERANCE := 0.002
const YAW16_TOLERANCE := 0.0002
const YAW8_TOLERANCE := TAU / 256.0
const TICK := 4321
const HEROES := 4
const ENEMIES := 60
const EXTRA := 30


func _hero(slot: int) -> Dictionary:
	return {"slot": slot, "pos": Vector3(-31.4 + slot, 1.25, 12.7 - slot), "yaw": 0.3 * slot, "hp": 80.0 + slot,
		"hp_max": 120.0, "flags": SnapshotCodec.HERO_DASHING if slot == 2 else 0}


func _entity(id: int) -> Dictionary:
	return {"id": id, "pos": Vector3(float(id) * 0.7 - 40.0, 0.5, 63.9 - float(id) * 0.9), "yaw": float(id) * 0.1,
		"hp_ratio": fmod(float(id) * 0.37, 1.0), "state": id % 7}


func _entities(count: int) -> Array:
	var out: Array = []
	for i in count:
		out.append(_entity(i + 1))
	return out


func test_encode_then_decode_gives_back_the_heroes_and_entities_within_quantization() -> void:
	# Arrange
	var heroes: Array = [_hero(1), _hero(2)]
	var entities := _entities(5)
	# Act
	var snap := SnapshotCodec.decode(SnapshotCodec.encode(TICK, heroes, entities))
	# Assert
	assert_int(int(snap["tick"])).is_equal(TICK)
	assert_int(int(snap["hash"])).is_equal(-1)
	assert_int((snap["heroes"] as Array).size()).is_equal(2)
	for i in 2:
		var got: Dictionary = snap["heroes"][i]
		var want: Dictionary = heroes[i]
		assert_int(int(got["slot"])).is_equal(int(want["slot"]))
		assert_float((got["pos"] as Vector3).distance_to(want["pos"])).is_less_equal(POS_TOLERANCE)
		assert_float(absf(angle_difference(float(got["yaw"]), float(want["yaw"])))).is_less_equal(YAW16_TOLERANCE)
		assert_float(float(got["hp"])).is_equal(roundf(float(want["hp"])))
		assert_float(float(got["hp_max"])).is_equal(float(want["hp_max"]))
		assert_int(int(got["flags"])).is_equal(int(want["flags"]))
	assert_int((snap["entities"] as Array).size()).is_equal(5)
	for i in 5:
		var got: Dictionary = snap["entities"][i]
		var want: Dictionary = entities[i]
		assert_int(int(got["id"])).is_equal(int(want["id"]))
		assert_float((got["pos"] as Vector3).distance_to(want["pos"])).is_less_equal(POS_TOLERANCE)
		assert_float(absf(angle_difference(float(got["yaw"]), float(want["yaw"])))).is_less_equal(YAW8_TOLERANCE)
		assert_float(float(got["hp_ratio"])).is_equal_approx(float(want["hp_ratio"]), 1.0 / 65535.0)
		assert_int(int(got["state"])).is_equal(int(want["state"]))


func test_positions_outside_the_arena_are_clamped_to_its_bounds() -> void:
	# Arrange : un ennemi tombé sous l'arène et un autre parti au loin (piège vu par le prototype : bouclage).
	var entities: Array = [{"id": 1, "pos": Vector3(500.0, -90.0, -500.0), "hp_ratio": 1.0},
		{"id": 2, "pos": Vector3(NAN, 2.0, 1.0), "hp_ratio": 1.0}]
	# Act
	var snap := SnapshotCodec.decode(SnapshotCodec.encode(TICK, [], entities))
	# Assert
	var far: Vector3 = snap["entities"][0]["pos"]
	assert_vector(far).is_equal_approx(Vector3(SnapshotCodec.DEFAULT_MAX.x, SnapshotCodec.DEFAULT_MIN.y,
		SnapshotCodec.DEFAULT_MIN.z), Vector3.ONE * POS_TOLERANCE)
	assert_float((snap["entities"][1]["pos"] as Vector3).x).is_equal_approx(SnapshotCodec.DEFAULT_MIN.x, POS_TOLERANCE)


func test_bounds_from_config_change_the_quantized_range() -> void:
	# Arrange
	var bounds := SnapshotCodec.bounds_from({"snapshot_bounds_min": [-10, 0, -10], "snapshot_bounds_max": [10, 5, 10]})
	var entities: Array = [{"id": 3, "pos": Vector3(9.5, 4.0, -9.5), "hp_ratio": 0.5}]
	# Act
	var snap := SnapshotCodec.decode(SnapshotCodec.encode(TICK, [], entities, -1, bounds), bounds)
	# Assert : sur une arène de 20 m, la précision est dix fois meilleure.
	assert_float((snap["entities"][0]["pos"] as Vector3).distance_to(entities[0]["pos"])).is_less_equal(0.0003)
	assert_vector(SnapshotCodec.bounds_from({})["min"]).is_equal(SnapshotCodec.DEFAULT_MIN)


func test_four_heroes_and_ninety_entities_fit_in_one_datagram() -> void:
	# Arrange
	var heroes: Array = []
	for slot in range(1, HEROES + 1):
		heroes.append(_hero(slot))
	var entities := _entities(ENEMIES + EXTRA)
	# Act
	var bytes := SnapshotCodec.encode(TICK, heroes, entities, SnapshotCodec.hash_of(entities))
	# Assert
	assert_int(bytes.size()).is_equal(SnapshotCodec.HEADER_BYTES + HEROES * SnapshotCodec.HERO_BYTES
		+ (ENEMIES + EXTRA) * SnapshotCodec.ENTITY_BYTES)
	assert_int(bytes.size()).is_less_equal(SnapshotCodec.MAX_BYTES)
	assert_int((SnapshotCodec.decode(bytes)["entities"] as Array).size()).is_equal(ENEMIES + EXTRA)


func test_entities_beyond_the_datagram_are_cut_lowest_priority_first() -> void:
	# Arrange
	var entities := _entities(200)
	# Act
	var bytes := SnapshotCodec.encode(TICK, [_hero(1)], entities)
	var snap := SnapshotCodec.decode(bytes)
	# Assert
	assert_int(bytes.size()).is_less_equal(SnapshotCodec.MAX_BYTES)
	var got: Array = snap["entities"]
	assert_int(got.size()).is_equal(SnapshotCodec.max_entities(1))
	assert_int(int(got[0]["id"])).is_equal(1)
	assert_int(int(got.back()["id"])).is_equal(SnapshotCodec.max_entities(1))


func test_a_packet_whose_size_does_not_match_its_header_is_refused() -> void:
	# Arrange
	var bytes := SnapshotCodec.encode(TICK, [_hero(1)], _entities(3))
	var short := bytes.slice(0, bytes.size() - 1)
	var huge := PackedByteArray()
	huge.resize(SnapshotCodec.MAX_BYTES + 1)
	# Act / Assert
	assert_dict(SnapshotCodec.decode(short)).is_empty()
	assert_dict(SnapshotCodec.decode(huge)).is_empty()
	assert_dict(SnapshotCodec.decode(PackedByteArray([1, 2, 3]))).is_empty()


func test_a_snapshot_of_an_already_applied_tick_is_dropped() -> void:
	# Arrange / Act / Assert
	assert_bool(SnapshotCodec.is_newer(TICK + 1, TICK)).is_true()
	assert_bool(SnapshotCodec.is_newer(TICK, TICK)).is_false()
	assert_bool(SnapshotCodec.is_newer(TICK - 3, TICK)).is_false()
	assert_bool(SnapshotCodec.is_newer(0, -1)).is_true()


func test_the_fingerprint_travels_in_the_header() -> void:
	# Arrange
	var entities := _entities(4)
	var h := SnapshotCodec.hash_of(entities)
	# Act
	var snap := SnapshotCodec.decode(SnapshotCodec.encode(TICK, [], entities, h))
	# Assert
	assert_int(int(snap["hash"])).is_equal(h)


func test_fingerprint_ignores_order_but_sees_a_different_health() -> void:
	# Arrange
	var a: Array = [[3, 100], [1, 65535], [2, 7]]
	var same: Array = [[1, 65535], [2, 7], [3, 100]]
	var hurt: Array = [[1, 65535], [2, 7], [3, 99]]
	var missing: Array = [[1, 65535], [2, 7]]
	# Act / Assert
	assert_int(SnapshotCodec.fingerprint(a)).is_equal(SnapshotCodec.fingerprint(same))
	assert_int(SnapshotCodec.fingerprint(a)).is_not_equal(SnapshotCodec.fingerprint(hurt))
	assert_int(SnapshotCodec.fingerprint(a)).is_not_equal(SnapshotCodec.fingerprint(missing))


func test_hero_ultimate_gauge_cooldowns_and_status_flags_travel() -> void:
	# Arrange (E13d) : invulnérable et clignotant, jauge aux deux tiers, dash en recharge
	var flags := SnapshotCodec.HERO_INVULN | SnapshotCodec.HERO_BLINK
	var hero := {"slot": 2, "pos": Vector3.ZERO, "hp": 50.0, "hp_max": 100.0, "flags": flags, "ult": 0.66, "dash_cd": 0.4,
		"skill_cd": 1.0}
	# Act
	var got: Dictionary = SnapshotCodec.decode(SnapshotCodec.encode(TICK, [hero], []))["heroes"][0]
	# Assert
	assert_int(int(got["flags"])).is_equal(flags)
	assert_float(float(got["ult"])).is_equal_approx(0.66, 1.0 / 255.0)
	assert_float(float(got["dash_cd"])).is_equal_approx(0.4, 1.0 / 255.0)
	assert_float(float(got["skill_cd"])).is_equal(1.0)
