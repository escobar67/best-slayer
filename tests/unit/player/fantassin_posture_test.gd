extends GdUnitTestSuite
## Posture de repos du Fantassin (2026-11-27, `tools/art/fabriquer_posture_fantassin.gd`) : idle ancré sans
## dandinement, variantes d'attente propres (pointe au sol sans la traverser, lame hors du corps, pieds plantés,
## départ et arrivée sur l'idle), épée lancée qui revient en main, et choix des variantes par `hero_animator.gd`.

const MODEL := preload("res://assets/models/characters/chr_fantassin_anim.glb")
const LIB := "res://assets/animations/fantassin_posture.res"
const Measure := preload("res://tools/qa/posture_measure.gd")
const HeroAnimator := preload("res://src/gameplay/player/hero_animator.gd")
const VARIANTS := ["idle_pointe", "idle_canne", "idle_nuque", "idle_moulinet", "idle_lancer", "idle_epaule",
	"idle_danse", "idle_poignet"]
## Variante qui décolle les pieds (petit saut) : seul le glissement HORIZONTAL y est mesuré
const HOPS := ["idle_danse"]
const EPEE := "Fantassin_Rig/Skeleton3D/mixamorig_RightHand/Epee"

var _model: Node3D
var _player: AnimationPlayer


func before_test() -> void:
	_model = MODEL.instantiate() as Node3D
	add_child(_model)
	_player = _model.find_child("AnimationPlayer", true, false) as AnimationPlayer


func after_test() -> void:
	_model.queue_free()


func _measure(clip: String) -> Dictionary:
	HeroAnimator.install_posture(_player)
	return Measure.measure(_model, _player, "posture/" + clip, 90)


func test_library_has_the_idle_loop_and_the_variants() -> void:
	var lib := load(LIB) as AnimationLibrary
	assert_bool(lib.has_animation("idle")).is_true()
	assert_int(lib.get_animation("idle").loop_mode).is_equal(Animation.LOOP_LINEAR)
	for v: String in VARIANTS:
		assert_bool(lib.has_animation(v)).override_failure_message(v).is_true()
		assert_int(lib.get_animation(v).loop_mode).is_equal(Animation.LOOP_NONE)


func test_every_rest_variant_in_the_data_exists_in_the_library() -> void:
	var lib := load(LIB) as AnimationLibrary
	var data: Dictionary = (load("res://src/core/game_data.gd") as GDScript).call("get_domain", "hero_fantassin")
	var variants: Dictionary = data.poses.rest.variants
	assert_int(variants.size()).is_greater_equal(8)
	for v: String in variants:
		assert_bool(lib.has_animation(v)).override_failure_message(v).is_true()
		assert_float(float(variants[v])).is_greater(0.0)


func test_install_posture_returns_the_new_idle() -> void:
	assert_str(HeroAnimator.install_posture(_player)).is_equal("posture/idle")


## 2026-11-27, 2e passe (« la pose est trop sérieuse ») : l'idle est animé (rebond sur les appuis, épée qui se
## balance, tête qui penche) mais ne se dandine pas : bassin sans balancement latéral ni roulis, pieds plantés.
func test_idle_is_lively_but_does_not_sway() -> void:
	var m := _measure("idle")
	print("idle : ", m)
	assert_float(m.hips_up_cm).override_failure_message("rebond %s" % m.hips_up_cm).is_greater_equal(2.0)
	assert_float(m.hips_side_cm).is_less_equal(1.0)
	assert_float(m.pelvis_roll_deg).is_less_equal(1.0)
	assert_float(m.shoulder_roll_deg).is_less_equal(2.0)
	assert_float(m.torso_yaw_deg).is_less_equal(8.0)
	assert_float(m.head_cm).is_less_equal(8.0)
	assert_float(m.feet_slide_cm).is_less_equal(0.5)


func test_idle_loop_closes_and_keeps_the_blade_off_the_ground_and_body() -> void:
	var m := _measure("idle")
	assert_float(m.loop_gap_deg).is_less_equal(0.5)
	assert_float(m.loop_gap_hips_cm).is_less_equal(0.1)
	assert_float(m.tip_above_ground_cm).is_greater(3.0)
	assert_float(m.blade_body_clear_cm).is_greater(5.0)


func test_variants_keep_feet_planted_blade_out_of_ground_and_body() -> void:
	for v: String in VARIANTS:
		var m := _measure(v)
		var slide: float = m.feet_slide_h_cm if v in HOPS else m.feet_slide_cm
		assert_float(slide).override_failure_message("%s pieds %s" % [v, slide]).is_less_equal(0.5)
		assert_float(m.tip_above_ground_cm).override_failure_message("%s pointe %s" % [v, m.tip_above_ground_cm]) \
			.is_greater_equal(-0.5)
		assert_float(m.blade_body_clear_cm).override_failure_message("%s lame/corps %s" % [v, m.blade_body_clear_cm]) \
			.is_greater_equal(0.0)


func test_scrape_and_cane_really_touch_the_ground() -> void:
	HeroAnimator.install_posture(_player)
	for v: String in ["idle_pointe", "idle_canne"]:
		var anim := _player.get_animation("posture/" + v)
		_player.play("posture/" + v)
		var touching := 0.0
		var step := 1.0 / 30.0
		var t := 0.0
		while t <= anim.length:
			_player.seek(t, true)
			var pts := Measure.blade_points(_model)
			if absf(pts[pts.size() - 1].y) <= 0.01:
				touching += step
			t += step
		assert_float(touching).override_failure_message("%s : %.2f s au contact" % [v, touching]).is_greater(1.0)


func test_variants_start_and_end_on_the_idle_pose() -> void:
	HeroAnimator.install_posture(_player)
	var sk := _model.find_child("Skeleton3D", true, false) as Skeleton3D
	var idle := _pose_at("posture/idle", 0.0, sk)
	for v: String in VARIANTS:
		var length := _player.get_animation("posture/" + v).length
		for t: float in [0.0, length]:
			var p := _pose_at("posture/" + v, t, sk)
			var worst := 0.0
			for b in p.size():
				worst = maxf(worst, rad_to_deg(p[b].angle_to(idle[b])))
			assert_float(worst).override_failure_message("%s à %.2f s : %.1f°" % [v, t, worst]).is_less(2.0)


func test_right_fingers_are_never_animated() -> void:
	var lib := load(LIB) as AnimationLibrary
	for clip: StringName in lib.get_animation_list():
		var anim := lib.get_animation(clip)
		for t in anim.get_track_count():
			var path := str(anim.track_get_path(t))
			assert_bool(path.contains("RightHandIndex") or path.contains("RightHandThumb") \
				or path.contains("RightHandMiddle")).override_failure_message(path).is_false()


func test_thrown_sword_leaves_the_hand_and_comes_back() -> void:
	HeroAnimator.install_posture(_player)
	var sword := _model.find_child("Epee", true, false) as Node3D
	var rest := sword.transform
	_player.play("posture/idle_lancer")
	_player.seek(1.25, true)
	assert_float(sword.transform.origin.distance_to(rest.origin)).is_greater(0.5)
	_player.seek(_player.get_animation("posture/idle_lancer").length, true)
	assert_float(sword.transform.origin.distance_to(rest.origin)).is_less(0.005)


func test_sword_returns_to_the_hand_when_another_clip_interrupts_the_throw() -> void:
	HeroAnimator.install_posture(_player)
	var sword := _model.find_child("Epee", true, false) as Node3D
	var rest := sword.transform
	_player.play("posture/idle_lancer")
	_player.advance(1.2)
	_player.play("run", 0.1)
	for i in 20:
		_player.advance(1.0 / 60.0)
	assert_float(sword.transform.origin.distance_to(rest.origin)).is_less(0.001)
	assert_float(sword.quaternion.angle_to(rest.basis.get_rotation_quaternion())).is_less(0.01)


func test_animator_plays_a_variant_after_the_delay_then_returns_to_idle() -> void:
	var holder := CharacterBody3D.new()
	holder.set_script(load("res://tools/qa/pose_holder.gd"))
	var data: Dictionary = (load("res://src/core/game_data.gd") as GDScript).call("get_domain", "hero_fantassin")
	holder.set("hero", data)
	add_child(holder)
	remove_child(_model)
	holder.add_child(_model)
	var animator: Node = HeroAnimator.new()
	holder.add_child(animator)
	animator.call("setup", holder, _model)
	animator.set_process(false)
	var rest: Dictionary = data.poses.rest
	var dt := 1.0 / 30.0
	var t := 0.0
	var seen := ""
	while t < float(rest.delay_s[1]) + 0.5:
		animator.call("_rest", dt)
		_player.advance(dt)
		if str(_player.current_animation).begins_with("posture/idle_"):
			seen = str(_player.current_animation)
			break
		t += dt
	assert_bool(seen != "").override_failure_message("aucune variante après %.1f s" % t).is_true()
	assert_float(t).is_greater_equal(float(rest.delay_s[0]) - dt)
	assert_bool((rest.variants as Dictionary).has(seen.trim_prefix("posture/"))).is_true()
	var length := _player.get_animation(seen).length
	var u := 0.0
	while u < length + 1.0:
		animator.call("_rest", dt)
		_player.advance(dt)
		u += dt
	assert_str(_player.current_animation).is_equal("posture/idle")
	holder.queue_free()


func _pose_at(clip: String, t: float, sk: Skeleton3D) -> Array[Quaternion]:
	_player.play(clip)
	_player.seek(minf(t, _player.get_animation(clip).length), true)
	var out: Array[Quaternion] = []
	for b in sk.get_bone_count():
		out.append(sk.get_bone_pose_rotation(b))
	return out
