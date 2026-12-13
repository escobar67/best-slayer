# Audit AAA 2026-12-09 (impacts) : la mise à mort qui vide une vague est ponctuée (Feedback.wave_finale),
# une vague finie au chronomètre ne l'est pas.
extends GdUnitTestSuite

const FeedbackService := preload("res://src/core/feedback_service.gd")
const GameData := preload("res://src/core/game_data.gd")

var _root: Node3D


func before_test() -> void:
	_root = auto_free(Node3D.new())
	add_child(_root)
	Feedback.set("_last_kill", {})


func after_test() -> void:
	Feedback.set("_last_kill", {})
	Feedback.release_all(false)


## Ennemi minimal : ce que la gerbe de mort lit (`is_elite`).
func _victim_script() -> GDScript:
	var s := GDScript.new()
	s.source_code = "extends Node3D\nvar is_elite := false\n"
	s.reload()
	return s


func _kill(group := "enemy") -> Node3D:
	var killer: Node3D = Node3D.new()
	killer.add_to_group("player")
	_root.add_child(killer)
	var victim: Node3D = _victim_script().new()
	victim.add_to_group(group)
	_root.add_child(victim)
	Feedback.call("_on_killed", victim, killer)
	return victim


func test_recent_window_boundaries() -> void:
	assert_bool(FeedbackService.is_finale_recent(1000, 1000, 0.35)).is_true()
	assert_bool(FeedbackService.is_finale_recent(1000, 1350, 0.35)).is_true()
	assert_bool(FeedbackService.is_finale_recent(1000, 1351, 0.35)).is_false()
	assert_bool(FeedbackService.is_finale_recent(1000, 900, 0.35)).is_false()


func test_no_kill_means_no_finale() -> void:
	assert_bool(Feedback.wave_finale()).is_false()


func test_kill_by_hero_just_before_wave_end_is_punctuated_once() -> void:
	_kill()
	assert_bool(Feedback.wave_finale()).is_true()
	assert_bool(Feedback.wave_finale()).is_false()   # consommée : pas deux fois pour la même vague


func test_wave_ended_by_timer_long_after_last_kill_is_not_punctuated() -> void:
	_kill()
	var k: Dictionary = Feedback.get("_last_kill")
	k["t_ms"] = Time.get_ticks_msec() - 5000
	assert_bool(Feedback.wave_finale()).is_false()


func test_boss_kill_is_left_to_the_boss_show() -> void:
	_kill("boss")
	assert_bool(Feedback.wave_finale()).is_false()


func test_data_has_last_kill_block_heavier_than_finisher() -> void:
	var fb: Dictionary = GameData.get_domain("feedback")
	var c: Dictionary = fb.get("last_kill", {})
	assert_bool(c.is_empty()).is_false()
	assert_int(int(c["hitstop_ms"])).is_greater(int((fb["hitstop_ms"] as Dictionary)["finisher"]))
	assert_float(float(c["trauma"])).is_greater(float((fb["shake"] as Dictionary)["finisher"]))
