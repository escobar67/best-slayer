extends GdUnitTestSuite
## Sons des 4 boss (2026-12-12, « le boss ne fait aucun bruit », « l'Astrarique fait le même bruit que tous les
## monstres ») : chaque boss a sa préparation, sa voix, sa matière quand on le frappe, ses pas lourds et sa présence
## continue (boss_soundscape.gd), faits de fichiers présents dans la banque.

const AudioService := preload("res://src/core/audio_service.gd")
const BossSoundscape := preload("res://src/gameplay/bosses/boss_soundscape.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const BOSSES := ["contremaitre", "mere_crachat", "astrarique", "grand_recycleur"]
const SFX := "res://assets/audio/sfx/"


func _cfg() -> Dictionary:
	return JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/audio.json"))


func _assert_event_files_exist(cfg: Dictionary, event_id: String) -> void:
	var ev: Dictionary = (cfg["events"] as Dictionary).get(event_id, {})
	assert_bool(ev.is_empty()).override_failure_message("événement absent : " + event_id).is_false()
	for f: String in ev.get("files", []):
		assert_bool(ResourceLoader.exists(SFX + f)).override_failure_message("fichier absent : " + f).is_true()


func test_each_boss_has_its_own_windup_sound_not_the_monsters_one() -> void:
	# Arrange
	var cfg := _cfg()
	var seen := {}
	for b: String in BOSSES:
		# Act
		var ev := AudioService.boss_telegraph_event(cfg, b)
		# Assert
		assert_str(ev).is_not_equal("telegraph")
		assert_bool(seen.has(ev)).is_false()
		seen[ev] = true
		_assert_event_files_exist(cfg, ev)
		assert_int(int(cfg["events"][ev]["priority"])).is_equal(1)   # jamais coupée


func test_unknown_boss_keeps_the_common_windup() -> void:
	assert_str(AudioService.boss_telegraph_event(_cfg(), "inconnu")).is_equal("telegraph")


func test_each_boss_has_a_voice_and_heavy_steps_made_of_files() -> void:
	var cfg := _cfg()
	for b: String in BOSSES:
		var voc := AudioService.boss_vocal_event(cfg, b)
		assert_str(voc).is_not_empty()
		_assert_event_files_exist(cfg, voc)
	for b: String in ["contremaitre", "mere_crachat", "grand_recycleur"]:
		var step: Dictionary = cfg["events"]["bos_%s_step" % b]
		_assert_event_files_exist(cfg, "bos_%s_step" % b)
		# Audible à distance de caméra (avant : −13 dB, synthèse, inaudible)
		assert_float(float(step["volume_db"])).is_greater_equal(-6.0)


func test_hitting_a_boss_plays_its_own_material() -> void:
	# Arrange
	var cfg := _cfg()
	var p: RefCounted = DamagePacket.make(10.0, Vector3.ZERO, 0.0)
	p.set("team", "hero")
	p.set("final_damage", 10)
	for b: String in BOSSES:
		var boss: Node = auto_free(Node3D.new())
		boss.set_script(load("res://tests/unit/audio/fixtures/fake_boss.gd"))
		boss.set("boss_id", b)
		boss.add_to_group("boss")
		# Act
		var layers := AudioService.impact_layers(cfg, p, boss)
		# Assert
		assert_array(layers).contains_exactly(["imp_" + b])
		_assert_event_files_exist(cfg, "imp_" + b)


func test_each_boss_has_a_continuous_presence_made_of_loops() -> void:
	var all: Dictionary = _cfg()["boss_soundscape"]
	for b: String in BOSSES:
		var c: Dictionary = all[b]
		assert_array(c["loops"]).is_not_empty()
		for loop: Dictionary in c["loops"]:
			_assert_event_files_exist(_cfg(), str(loop["event"]))
		var span: Array = c["idle_vocal_s"]
		for n in 12:
			assert_float(BossSoundscape.vocal_delay(n, span)).is_between(float(span[0]), float(span[1]))


func test_loops_get_louder_when_the_boss_walks() -> void:
	var loop := {"db": -17.0, "moving_db": 10.0}
	assert_float(BossSoundscape.loop_db(loop, 0.0)).is_equal(-17.0)
	assert_float(BossSoundscape.loop_db(loop, 1.0)).is_equal(-7.0)
	assert_float(BossSoundscape.loop_db(loop, 3.0)).is_equal(-7.0)


func test_saw_whine_pitch_follows_the_gear_speed() -> void:
	var loop: Dictionary = (_cfg()["boss_soundscape"]["grand_recycleur"]["loops"] as Array)[1]
	assert_float(BossSoundscape.loop_pitch(loop, float(loop["rpm_ref"]))).is_equal_approx(1.0, 0.001)
	assert_float(BossSoundscape.loop_pitch(loop, float(loop["rpm_ref"]) * 4.0)).is_equal(float(loop["pitch_max"]))
	assert_float(BossSoundscape.loop_pitch({"db": 0.0}, 5000.0)).is_equal(1.0)
