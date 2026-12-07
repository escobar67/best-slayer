extends GdUnitTestSuite
## Modèle Tripo du Fantassin (2026-12-07, « nouvelle pose de base », « applique les nouvelles animations ») : la garde
## d'épée de la Universal Animation Library (Quaternius, CC0) devient l'idle, le saut et le coup reçu viennent de la
## même banque (`hero_animator.gd > TRIPO_CLIPS`). Pieds au sol et sans glissement au repos.

const MODEL := preload("res://assets/models/characters/chr_fantassin_tripo.tscn")
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const FEET := ["mixamorig_LeftFoot", "mixamorig_RightFoot"]
## Semelle : os le plus bas du pied et des orteils, comparé au plus bas au repos (méthode de `mesure_pieds_fantassin.gd`)
const SOLE := ["mixamorig_LeftFoot", "mixamorig_RightFoot", "mixamorig_LeftToeBase", "mixamorig_RightToeBase"]
## Tolérances (m) : pied jamais plus de 3 cm sous son repos, glissement au repos sous 1 cm.
const SINK_MAX := 0.03
const SLIDE_MAX := 0.01

var _model: Node3D
var _player: AnimationPlayer
var _sk: Skeleton3D


func before_test() -> void:
	_model = MODEL.instantiate() as Node3D
	add_child(_model)
	_player = _model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	_sk = _model.find_child("Skeleton3D", true, false) as Skeleton3D


func after_test() -> void:
	_model.queue_free()


func _foot(f: String) -> Vector3:
	return (_sk.global_transform * _sk.get_bone_global_pose(_sk.find_bone(f))).origin


func _rest_foot(f: String) -> Vector3:
	return (_sk.global_transform * _sk.get_bone_global_rest(_sk.find_bone(f))).origin


func test_install_posture_returns_the_sword_guard_idle_on_the_tripo_model() -> void:
	assert_bool(HeroAnimator.is_tripo(_player)).is_true()
	var clip := HeroAnimator.install_posture(_player)
	assert_str(clip).is_equal(str(HeroAnimator.TRIPO_CLIPS["idle"]))
	assert_int(_player.get_animation(clip).loop_mode).is_equal(Animation.LOOP_LINEAR)


func test_every_replacement_clip_exists_once_installed() -> void:
	HeroAnimator.install_posture(_player)
	for key: String in HeroAnimator.TRIPO_CLIPS:
		assert_bool(_player.has_animation(str(HeroAnimator.TRIPO_CLIPS[key]))).override_failure_message(key).is_true()


func test_idle_keeps_feet_on_the_ground_without_sliding() -> void:
	var clip := HeroAnimator.install_posture(_player)
	var anim := _player.get_animation(clip)
	var start := {}
	_player.play(clip)
	for i in 31:
		_player.seek(anim.length * i / 30.0, true)
		var low := INF
		var rest_low := INF
		for b: String in SOLE:
			low = minf(low, _foot(b).y)
			rest_low = minf(rest_low, _rest_foot(b).y)
		assert_float(low - rest_low).override_failure_message("semelle enfoncée à %d/30" % i).is_greater_equal(-SINK_MAX)
		for f: String in FEET:
			var p := _foot(f)
			p.y = 0.0
			if i == 0:
				start[f] = p
			assert_float(p.distance_to(start[f])).override_failure_message("%s glisse à %d/30" % [f, i]) \
				.is_less(SLIDE_MAX)
