# Audit 2026-12-04, point 33 : l'arrêt sur image ne fige que le corps, l'arme et la cible ; la caméra suit toujours la
# visée et le corps revient en douceur (GDD Feedback & juice R1 ; feedback.json > hitstop_return).
extends GdUnitTestSuite

const FeedbackService := preload("res://src/core/feedback_service.gd")

var _svc: Node
var _hero: Node3D
var _body: Node3D
var _pivot: Node3D
var _camera: Camera3D


func before_test() -> void:
	_svc = auto_free(FeedbackService.new())
	add_child(_svc)
	_svc.set_process(false)   # le test pilote le temps lui-même
	_svc.enabled = true
	_hero = auto_free(Node3D.new())
	add_child(_hero)
	_body = Node3D.new()
	_body.name = "Body"
	_hero.add_child(_body)
	_pivot = Node3D.new()
	_pivot.name = "CameraPivot"
	_hero.add_child(_pivot)
	_camera = Camera3D.new()
	_camera.position = Vector3(0.6, 1.6, 4.0)
	_pivot.add_child(_camera)


func after_test() -> void:
	if is_instance_valid(_svc):
		_svc.release_all(false)


func _return_s() -> float:
	return float((_svc.cfg.get("hitstop_return", {}) as Dictionary).get("s", 0.0))


func test_return_duration_comes_from_data() -> void:
	assert_float(_return_s()).is_greater(0.0)
	assert_float(_return_s()).is_less_equal(0.2)


func test_camera_keeps_following_aim_during_hitstop() -> void:
	_svc.hitstop(100, [_body, _camera])
	assert_bool(_camera.top_level).is_false()
	assert_bool(_body.top_level).is_true()
	# La souris tourne la visée pendant le gel : la caméra doit suivre tout de suite
	_pivot.rotation.y = deg_to_rad(30.0)
	var expected := _pivot.global_transform * Transform3D(Basis(), Vector3(0.6, 1.6, 4.0))
	assert_vector(_camera.global_position).is_equal_approx(expected.origin, Vector3.ONE * 0.001)


func test_hero_body_does_not_jump_on_release_then_settles() -> void:
	_svc.hitstop(100, [_body])
	var frozen_at := _body.global_position
	_hero.position += Vector3(0.9, 0.0, 0.0)   # la simulation continue : le héros avance pendant le gel
	_svc.release_all()
	assert_bool(_body.top_level).is_false()
	assert_vector(_body.global_position).is_equal_approx(frozen_at, Vector3.ONE * 0.001)
	var dur := _return_s()
	var prev := (_body.global_position - _hero.global_position).length()
	for i in 4:
		_svc.step_returns(dur / 4.0)
		var gap := (_body.global_position - _hero.global_position).length()
		assert_float(gap).is_less_equal(prev + 0.0001)   # rattrape sans jamais repartir en arrière
		prev = gap
	assert_vector(_body.position).is_equal_approx(Vector3.ZERO, Vector3.ONE * 0.001)


func test_return_is_additive_with_other_body_offsets() -> void:
	_svc.hitstop(100, [_body])
	_hero.position += Vector3(0.5, 0.0, 0.0)
	_svc.release_all()
	_body.position += Vector3(0.0, 0.1, 0.0)   # autre écriture visuelle (accroupi, recul) pendant le retour
	_svc.step_returns(_return_s() + 0.01)
	assert_vector(_body.position).is_equal_approx(Vector3(0.0, 0.1, 0.0), Vector3.ONE * 0.001)


func test_refreeze_during_return_keeps_shown_pose() -> void:
	_svc.hitstop(100, [_body])
	_hero.position += Vector3(0.6, 0.0, 0.0)
	_svc.release_all()
	_svc.step_returns(_return_s() / 3.0)
	var shown := _body.global_position
	_svc.hitstop(100, [_body])
	assert_vector(_body.global_position).is_equal_approx(shown, Vector3.ONE * 0.001)
	_svc.release_all(false)
	assert_vector(_body.position).is_equal_approx(Vector3.ZERO, Vector3.ONE * 0.001)


func test_teleport_during_freeze_snaps_instead_of_sliding() -> void:
	_svc.hitstop(100, [_body])
	var max_m := float((_svc.cfg.get("hitstop_return", {}) as Dictionary).get("max_m", 1.5))
	_hero.position += Vector3(max_m + 5.0, 0.0, 0.0)   # réapparition, téléporteur
	_svc.release_all()
	assert_vector(_body.position).is_equal_approx(Vector3.ZERO, Vector3.ONE * 0.001)
