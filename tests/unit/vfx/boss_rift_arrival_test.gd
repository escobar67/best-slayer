extends GdUnitTestSuite
## Apparition A2 de l'Astrarique (très grande Faille, 2026-12-11) : règles pures et données de la séquence.

const GameData := preload("res://src/core/game_data.gd")
const BossRiftArrival := preload("res://src/vfx/boss_rift_arrival.gd")


func _boss() -> Dictionary:
	return GameData.get_domain("bosses")["astrarique"]


func test_opening_cracks_then_opens_then_closes() -> void:
	# Arrange
	var a: Dictionary = _boss()["arrival"]
	var o: Array = a["open"]
	# Act / Assert : rien, fente fine, grande ouverte, refermée
	assert_float(BossRiftArrival.opening(float(a["crack_t"]) - 0.05, a)).is_equal(0.0)
	assert_float(BossRiftArrival.opening(float(o[0]) - 0.01, a)).is_equal_approx(float(a["crack_open"]), 0.0001)
	assert_float(BossRiftArrival.opening(float(o[1]), a)).is_equal_approx(1.0, 0.0001)
	assert_float(BossRiftArrival.opening(float(a["close_t"]) + float(a["close_s"]), a)).is_equal_approx(0.0, 0.0001)


func test_rift_is_many_times_a_wave_rift() -> void:
	# Arrange : « une faille vraiment très grande »
	var wave: Dictionary = (GameData.get_domain("arena_waves")["rift"] as Dictionary)["look"]
	# Act
	var big := BossRiftArrival.portal_cfg(_boss()["arrival"])
	# Assert
	assert_float(float(big["length"])).is_greater_equal(float(wave["length"]) * 2.5)
	assert_float(float(big["half_width"])).is_greater_equal(float(wave["half_width"]) * 2.5)
	assert_bool(big.has("_doc")).is_true()
	assert_float(float(big["rim"])).is_equal(float(wave["rim"]))


func test_sequence_fits_inside_the_boss_intro() -> void:
	# Arrange
	var b := _boss()
	var a: Dictionary = b["arrival"]
	var o: Array = a["open"]
	var em: Array = a["emerge"]
	# Act / Assert : fissure, ouverture, sortie, cri, carte, fermeture — dans cet ordre, avant la fin de l'entrée
	assert_str(str(a["style"])).is_equal("rift")
	assert_float(float(o[0])).is_greater(float(a["crack_t"]))
	assert_float(float(em[0])).is_greater_equal(float(o[1]))
	assert_float(float(a["roar_t"])).is_greater_equal(float(em[1]))
	assert_float(float(a["reveal_t"])).is_greater_equal(float(a["roar_t"]))
	assert_float(float(a["close_t"]) + float(a["close_s"])).is_less(float(b["intro_time"]))
	assert_float(float(a["roar_shake"])).is_greater(float(a["tremor_max"]))


func test_rift_is_the_faille_violet() -> void:
	# Act / Assert : le violet est réservé à la Faille
	assert_str(str(_boss()["arrival"]["color"]).to_lower()).is_equal("#a45cff")


func test_clips_follow_the_exit() -> void:
	# Arrange
	var a: Dictionary = _boss()["arrival"]
	var em: Array = a["emerge"]
	var rift: Node = auto_free(BossRiftArrival.new())
	rift.set("cfg", a)
	# Act / Assert : attente dans la Faille, marche, cri
	var seen: Array[String] = []
	for time: float in [0.1, float(em[0]) + 0.1, float(a["roar_t"]) + 0.05]:
		rift.set("t", time)
		seen.append(str((rift.call("clip_request") as Array)[0]))
	assert_array(seen).is_equal(["idle", "move", "intro"])


func test_rift_sounds_are_declared_and_exist() -> void:
	# Arrange
	var events: Dictionary = GameData.get_domain("audio")["events"]
	# Act / Assert
	for e: String in ["faille_fissure", "faille_dechirure", "faille_sortie", "faille_fermeture"]:
		assert_bool(events.has(e)).override_failure_message(e).is_true()
		for f: String in (events[e] as Dictionary)["files"]:
			assert_bool(FileAccess.file_exists("res://assets/audio/sfx/" + f)).override_failure_message(f).is_true()
