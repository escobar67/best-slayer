extends GdUnitTestSuite
## Audit AAA 2026-12-09, constat 9 (« animations du héros pauvres ») : sur le modèle Tripo du Fantassin, chaque pièce
## du kit a son clip dédié et aucun clip n'est joué à une vitesse hors [0,9 ; 1,15] pour simuler un geste (la course
## seule suit la vitesse au sol). Réaction au coup par direction, figée par le gel sur coup comme les lecteurs.

const MODEL := preload("res://assets/models/characters/chr_fantassin_tripo.tscn")
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const HeroFlinch := preload("res://src/gameplay/player/hero_flinch.gd")
const FeedbackService := preload("res://src/core/feedback_service.gd")
const SPEED_MIN := 0.9
const SPEED_MAX := 1.15
## Pièces du kit du Fantassin : chacune son geste (pas deux pièces sur le même clip).
const PIECES := ["attack_1", "attack_2", "attack_3", "charge", "charge_release", "rising", "spin", "dash_attack",
	"plunge", "skill", "ultimate"]


## Héros minimal : les signaux que lit l'animateur et ses données (`heroes/fantassin.json`).
class FakeHero extends CharacterBody3D:
	signal attacked(combo_step: int)
	signal special_attack(kind: String)
	signal plunge_landed(hits: int)
	signal skill_used
	signal ultimate_used
	signal dashed(direction: Vector3)
	signal jumped
	signal landed
	signal died
	signal respawned
	signal health_changed(current: float, maximum: float)
	signal hurt(origin: Vector3, knockback: float)
	var hero := {}
	var _attack_runner: RefCounted = null


var _hero: FakeHero
var _model: Node3D
var _anim: Node
var _player: AnimationPlayer


func before_test() -> void:
	_hero = auto_free(FakeHero.new())
	_hero.hero = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/heroes/fantassin.json"))
	add_child(_hero)
	_model = MODEL.instantiate() as Node3D
	_hero.add_child(_model)
	_anim = auto_free(HeroAnimator.new())
	_hero.add_child(_anim)
	_anim.setup(_hero, _model)
	_player = _anim.anim_player()


func _assert_dedicated(key: String) -> void:
	var clip := str(HeroAnimator.KIT_CLIPS[key])
	assert_str(_player.current_animation).override_failure_message("%s joue %s" % [key, _player.current_animation]) \
		.is_equal(clip)
	assert_float(_player.speed_scale).override_failure_message("%s à la vitesse %f" % [key, _player.speed_scale]) \
		.is_between(SPEED_MIN, SPEED_MAX)


func test_tripo_model_installs_the_kit_library() -> void:
	# Assert
	assert_bool(_anim.kit).is_true()
	assert_object(_anim.flinch).is_not_null()


func test_every_kit_piece_and_locomotion_moment_has_its_clip() -> void:
	# Assert
	for key: String in HeroAnimator.KIT_CLIPS:
		assert_str(_anim.kit_clip(key)).override_failure_message("clip absent : " + key).is_not_empty()


func test_no_two_kit_pieces_share_a_clip() -> void:
	# Arrange
	var seen := {}
	# Assert
	for key: String in PIECES:
		var clip := str(HeroAnimator.KIT_CLIPS[key])
		assert_bool(seen.has(clip)).override_failure_message("%s et %s jouent %s" % [key, seen.get(clip, ""), clip]) \
			.is_false()
		seen[clip] = key


func test_strike_clips_carry_their_impact_time() -> void:
	# Assert
	for key: String in ["attack_1", "attack_2", "attack_3", "charge_release", "rising", "spin", "dash_attack", "skill"]:
		var anim := _player.get_animation(str(HeroAnimator.KIT_CLIPS[key]))
		var impact := float(anim.get_meta("impact", -1.0))
		assert_float(impact).override_failure_message(key).is_between(0.0, anim.length)


func test_combo_hits_play_their_own_clip_at_normal_speed() -> void:
	for step in 3:
		# Act
		_hero.attacked.emit(step)
		# Assert
		_assert_dedicated("attack_%d" % (step + 1))


func test_special_moves_play_their_own_clip_at_normal_speed() -> void:
	var cases := {"charge": "charge", "charge_release": "charge_release", "rising": "rising", "spin": "spin",
		"dash": "dash_attack", "plunge": "plunge"}
	for kind: String in cases:
		# Act
		_hero.special_attack.emit(kind)
		# Assert
		_assert_dedicated(str(cases[kind]))


func test_plunge_landing_plants_the_blade_at_normal_speed() -> void:
	# Arrange
	_hero.special_attack.emit("plunge")
	# Act
	_hero.plunge_landed.emit(1)
	# Assert
	_assert_dedicated("plunge_land")


func test_skill_ultimate_dash_and_jump_play_their_own_clip_at_normal_speed() -> void:
	# Act / Assert
	_hero.skill_used.emit()
	_assert_dedicated("skill")
	_hero.ultimate_used.emit()
	_assert_dedicated("ultimate")
	_hero.dashed.emit(Vector3.FORWARD)
	_assert_dedicated("dash")
	_anim.resume()
	_hero.jumped.emit()
	_assert_dedicated("jump")


func test_light_hit_plays_the_front_reaction_and_leans_away_from_the_attacker() -> void:
	# Act : coup léger venu de la droite du héros
	_hero.hurt.emit(_hero.global_position + Vector3.RIGHT * 2.0, 4.0)
	# Assert
	_assert_dedicated("hit")
	assert_float(_anim.flinch.call("envelope", 0.0, 0.05, 0.3)).is_equal(0.0)
	_anim.flinch.call("_process_modification_with_delta", 0.05)
	assert_float(_anim.flinch.call("amount")).is_greater(0.0)


func test_heavy_hit_plays_the_broken_guard() -> void:
	# Arrange
	var heavy := float(_hero.hero["poses"]["kit"]["heavy_knockback"])
	# Act
	_hero.hurt.emit(_hero.global_position + Vector3.FORWARD, heavy)
	# Assert
	_assert_dedicated("hit_heavy")


func test_flinch_envelope_rises_then_returns_to_zero() -> void:
	# Assert
	assert_float(HeroFlinch.envelope(0.025, 0.05, 0.3)).is_equal_approx(0.5, 0.001)
	assert_float(HeroFlinch.envelope(0.05, 0.05, 0.3)).is_equal_approx(1.0, 0.001)
	assert_float(HeroFlinch.envelope(0.2, 0.05, 0.3)).is_between(0.0, 1.0)
	assert_float(HeroFlinch.envelope(0.35, 0.05, 0.3)).is_equal(0.0)


func test_hitstop_freezes_the_flinch_with_the_animation_player() -> void:
	# Arrange
	var svc: Node = auto_free(FeedbackService.new())
	add_child(svc)
	svc.set_process(false)
	svc.enabled = true
	_anim.flinch.call("push", Vector3.BACK)
	_anim.flinch.call("_process_modification_with_delta", 0.03)
	var before := float(_anim.flinch.call("amount"))
	# Act : gel sur coup du corps du héros (comme `player._hit_stop`)
	svc.hitstop(100, [_model])
	_anim.flinch.call("_process_modification_with_delta", 0.03)
	# Assert : tous les lecteurs du modèle sont figés, et la réaction avec eux
	for m: Node in _model.find_children("*", "AnimationMixer", true, false):
		assert_int((m as AnimationMixer).callback_mode_process) \
			.is_equal(AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL)
	assert_bool(_anim.flinch.call("frozen")).is_true()
	assert_float(float(_anim.flinch.call("amount"))).is_equal(before)
	svc.release_all(false)
	_anim.flinch.call("_process_modification_with_delta", 0.03)
	assert_float(float(_anim.flinch.call("amount"))).is_not_equal(before)


func test_flinch_leans_the_head_away_from_the_attacker() -> void:
	# Arrange : tête suivie par une attache d'os (pose finale, modificateurs compris)
	var sk := _model.find_child("Skeleton3D", true, false) as Skeleton3D
	var head := BoneAttachment3D.new()
	sk.add_child(head)
	head.bone_name = "mixamorig_Head"
	_player.stop()
	await get_tree().process_frame
	var before := head.global_position
	# Act : poussé vers +X (attaquant sur sa gauche, côté -X), réaction gelée au sommet
	_anim.flinch.call("push", Vector3.RIGHT)
	_anim.flinch.set("_t", 0.05)
	_player.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
	await get_tree().process_frame
	await get_tree().process_frame
	# Assert : la tête part du côté de la poussée, de quelques centimètres
	var moved := head.global_position - before
	assert_float(moved.x).is_greater(0.03)
	assert_float(absf(moved.z)).is_less(moved.x)
