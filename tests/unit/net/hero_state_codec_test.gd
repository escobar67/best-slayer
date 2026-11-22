extends GdUnitTestSuite
## Plan multijoueur E10a (état des héros chez l'invité, avant le codec d'E12) : aller-retour exact, état ancien jeté
## (ADR-0016 point 9), message illisible refusé.

const HeroStateCodec := preload("res://src/net/hero_state_codec.gd")


func _states() -> Array:
	return [{"slot": 1, "pos": Vector3(1.5, 0.1, -3.25), "yaw": 0.5, "hp": 87.4, "hp_max": 120.0, "dead": false},
		{"slot": 3, "pos": Vector3(-40.0, 2.0, 12.0), "yaw": -3.0, "hp": 0.0, "hp_max": 95.0, "dead": true}]


func test_round_trip_keeps_slot_position_yaw_health_and_death() -> void:
	# Act
	var st := HeroStateCodec.decode(HeroStateCodec.encode(360, _states()))
	# Assert
	assert_int(int(st["tick"])).is_equal(360)
	var heroes: Array = st["heroes"]
	assert_int(heroes.size()).is_equal(2)
	assert_int(int(heroes[0]["slot"])).is_equal(1)
	assert_vector(heroes[0]["pos"]).is_equal_approx(Vector3(1.5, 0.1, -3.25), Vector3(0.0001, 0.0001, 0.0001))
	assert_float(float(heroes[0]["yaw"])).is_equal_approx(0.5, 0.0001)
	assert_float(float(heroes[0]["hp"])).is_equal(87.0)
	assert_float(float(heroes[0]["hp_max"])).is_equal(120.0)
	assert_bool(bool(heroes[0]["dead"])).is_false()
	assert_bool(bool(heroes[1]["dead"])).is_true()


func test_four_heroes_fit_in_a_small_message() -> void:
	var four := []
	for s in range(1, 5):
		four.append({"slot": s, "pos": Vector3(s, 0, s), "yaw": 0.0, "hp": 100.0, "hp_max": 100.0, "dead": false})
	var bytes := HeroStateCodec.encode(1, four)
	assert_int(bytes.size()).is_equal(HeroStateCodec.HEADER_BYTES + 4 * HeroStateCodec.HERO_BYTES)
	assert_int(bytes.size()).is_less(120)


func test_state_of_an_older_or_same_tick_is_dropped() -> void:
	assert_bool(HeroStateCodec.is_newer(363, 360)).is_true()
	assert_bool(HeroStateCodec.is_newer(360, 360)).is_false()
	assert_bool(HeroStateCodec.is_newer(357, 360)).is_false()
	assert_bool(HeroStateCodec.is_newer(0, -1)).is_true()


func test_malformed_message_is_refused() -> void:
	assert_dict(HeroStateCodec.decode(PackedByteArray([1, 2]))).is_empty()
	var bytes := HeroStateCodec.encode(1, _states())
	assert_dict(HeroStateCodec.decode(bytes.slice(0, bytes.size() - 1))).is_empty()
	bytes[4] = 9   # plus de héros annoncés que d'octets (et plus que MAX_HEROES)
	assert_dict(HeroStateCodec.decode(bytes)).is_empty()
	var nan := HeroStateCodec.encode(1, [{"slot": 1, "pos": Vector3(NAN, 0, 0)}])
	assert_dict(HeroStateCodec.decode(nan)).is_empty()
