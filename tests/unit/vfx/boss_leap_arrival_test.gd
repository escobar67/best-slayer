extends GdUnitTestSuite
## Apparition M2 de la Mère-Crachat (saut géant, 2026-12-11) : règles pures et données de la séquence.

const GameData := preload("res://src/core/game_data.gd")
const BossLeapArrival := preload("res://src/vfx/boss_leap_arrival.gd")


func _boss() -> Dictionary:
	return GameData.get_domain("bosses")["mere_crachat"]


func test_arc_starts_and_ends_on_its_points_and_peaks_halfway() -> void:
	# Arrange
	var from := Vector3(30.0, 9.0, 0.0)
	# Act / Assert
	assert_vector(BossLeapArrival.arc(from, Vector3.ZERO, 22.0, 0.0)).is_equal_approx(from, Vector3.ONE * 0.001)
	assert_vector(BossLeapArrival.arc(from, Vector3.ZERO, 22.0, 1.0)).is_equal_approx(Vector3.ZERO, Vector3.ONE * 0.001)
	assert_vector(BossLeapArrival.arc(from, Vector3.ZERO, 22.0, 0.5)).is_equal_approx(Vector3(15.0, 26.5, 0.0),
			Vector3.ONE * 0.001)
	assert_vector(BossLeapArrival.arc(from, Vector3.ZERO, 22.0, 2.0)).is_equal_approx(Vector3.ZERO, Vector3.ONE * 0.001)


func test_squash_hits_at_contact_then_settles() -> void:
	# Act / Assert : écrasé au choc, rebond amorti, rien avant le contact ni après sa durée
	assert_float(BossLeapArrival.squash(0.0, 0.5)).is_equal_approx(1.0, 0.0001)
	assert_float(BossLeapArrival.squash(-0.1, 0.5)).is_equal(0.0)
	assert_float(BossLeapArrival.squash(0.5, 0.5)).is_equal(0.0)
	assert_float(absf(BossLeapArrival.squash(0.4, 0.5))).is_less(0.1)


func test_landing_shakes_harder_than_everything_else() -> void:
	# Arrange : demande de Juan David, « que la vibration de l'atterrissage secoue l'écran »
	var a: Dictionary = _boss()["arrival"]
	# Act / Assert
	assert_float(float(a["land_shake"])).is_greater_equal(0.9)
	assert_float(float(a["land_kick_m"])).is_greater(0.0)
	for s: Array in a["aftershocks"]:
		assert_float(float(s[1])).is_less(float(a["land_shake"]))
	assert_float(float(a["roar_shake"])).is_less(float(a["land_shake"]))


func test_sequence_fits_inside_the_boss_intro() -> void:
	# Arrange
	var b := _boss()
	var a: Dictionary = b["arrival"]
	var intro := float(b["intro_time"])
	# Act / Assert : saut, sifflement assez tôt, contact, répliques, cri, carte, fin — dans cet ordre
	assert_str(str(a["style"])).is_equal("leap")
	assert_float(float(a["land_t"])).is_greater(float(a["launch_t"]))
	assert_float(float(a["land_t"]) - float(a["whistle_lead_s"])).is_greater_equal(0.0)
	for s: Array in a["aftershocks"]:
		assert_float(float(s[0])).is_greater(float(a["land_t"]))
	assert_float(float(a["roar_t"])).is_greater(float(a["land_t"]))
	assert_float(float(a["reveal_t"])).is_greater_equal(float(a["roar_t"]))
	assert_float(float(a["reveal_t"])).is_less(intro)


func test_clips_follow_the_jump() -> void:
	# Arrange
	var a: Dictionary = _boss()["arrival"]
	var leap: Node = auto_free(BossLeapArrival.new())
	leap.set("cfg", a)
	leap.set("intro", float(_boss()["intro_time"]))
	# Act / Assert : attente, vol (« hop » étiré sur le vol), pose, cri
	var seen: Array[String] = []
	for time: float in [0.1, float(a["launch_t"]) + 0.1, float(a["land_t"]) + 0.1, float(a["roar_t"]) + 0.1]:
		leap.set("t", time)
		seen.append(str((leap.call("clip_request") as Array)[0]))
	assert_array(seen).is_equal(["idle", "hop", "idle", "intro"])


func test_leap_sounds_are_declared_and_exist() -> void:
	# Arrange
	var events: Dictionary = GameData.get_domain("audio")["events"]
	# Act / Assert
	for e: String in ["crachat_saut", "crachat_chute", "crachat_atterrissage"]:
		assert_bool(events.has(e)).override_failure_message(e).is_true()
		for f: String in (events[e] as Dictionary)["files"]:
			assert_bool(FileAccess.file_exists("res://assets/audio/sfx/" + f)).override_failure_message(f).is_true()
