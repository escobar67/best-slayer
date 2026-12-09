# Audit AAA 2026-12-09, constat 2 : l'arrêt sur image fige aussi l'animation (pose et clip), pas seulement la position,
# puis rend la main aux animateurs ; la cible tremble un peu pendant le gel (feedback.json > hitstop_freeze).
extends GdUnitTestSuite

const FeedbackService := preload("res://src/core/feedback_service.gd")

var _svc: Node
var _hero: Node3D
var _body: Node3D
var _hero_anim: AnimationPlayer
var _enemy_body: Node3D
var _enemy_anim: AnimationPlayer


func before_test() -> void:
	_svc = auto_free(FeedbackService.new())
	add_child(_svc)
	_svc.set_process(false)   # le test pilote le temps lui-même
	_svc.enabled = true
	_hero = auto_free(Node3D.new())
	_hero.add_to_group("player")
	add_child(_hero)
	_body = Node3D.new()
	_hero.add_child(_body)
	_hero_anim = AnimationPlayer.new()
	_body.add_child(_hero_anim)
	_enemy_body = auto_free(Node3D.new())
	add_child(_enemy_body)
	_enemy_anim = AnimationPlayer.new()
	_enemy_anim.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS
	_enemy_body.add_child(_enemy_anim)


func after_test() -> void:
	if is_instance_valid(_svc):
		_svc.release_all(false)


func test_hitstop_pauses_animation_mixers_of_frozen_bodies() -> void:
	# Act
	_svc.hitstop(100, [_body, _enemy_body])
	# Assert
	assert_int(_hero_anim.callback_mode_process).is_equal(AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL)
	assert_int(_enemy_anim.callback_mode_process).is_equal(AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL)


func test_release_restores_previous_callback_mode() -> void:
	# Arrange
	_svc.hitstop(100, [_body, _enemy_body])
	# Act
	_svc.release_all()
	# Assert
	assert_int(_hero_anim.callback_mode_process).is_equal(AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_IDLE)
	assert_int(_enemy_anim.callback_mode_process).is_equal(AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS)


func test_refreeze_during_freeze_keeps_original_mode() -> void:
	# Arrange
	_svc.hitstop(100, [_enemy_body])
	# Act : second coup sur la même cible avant la libération
	_svc.hitstop(100, [_enemy_body])
	_svc.release_all()
	# Assert
	assert_int(_enemy_anim.callback_mode_process).is_equal(AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS)


func test_target_shakes_but_hero_does_not() -> void:
	# Arrange
	var amp := float((_svc.cfg.get("hitstop_freeze", {}) as Dictionary).get("shake_m", 0.0))
	_svc.hitstop(100, [_body, _enemy_body])
	var hero_at := _body.global_position
	var enemy_at := _enemy_body.global_position
	# Act
	_svc.step_freeze_shake(0.012)
	# Assert
	assert_float(amp).is_greater(0.0)
	assert_float(amp).is_less_equal(0.04)
	assert_vector(_body.global_position).is_equal(hero_at)
	var moved := _enemy_body.global_position.distance_to(enemy_at)
	assert_float(moved).is_greater(0.0)
	assert_float(moved).is_less_equal(amp + 0.0001)


func test_release_puts_shaken_target_back_on_its_frame() -> void:
	# Arrange
	_svc.hitstop(100, [_enemy_body])
	_svc.step_freeze_shake(0.012)
	# Act
	_svc.release_all(false)
	# Assert
	assert_vector(_enemy_body.position).is_equal(Vector3.ZERO)
