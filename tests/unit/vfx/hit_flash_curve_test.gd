extends GdUnitTestSuite
## Flash AAA d'un ennemi touché (2026-12-03) : pic blanc tenu 2 images, déclin expo vers la couleur d'attaque,
## critique plus fort et plus long, repli photosensible, écrasement du corps borné et revenu à 1.

const HitFlashCurve := preload("res://src/vfx/hit_flash_curve.gd")
const HitSquash := preload("res://src/vfx/hit_squash.gd")
const FlashGate := preload("res://src/core/feedback/flash_gate.gd")
const RimFlash := preload("res://src/vfx/rim_flash.gd")
const GameData := preload("res://src/core/game_data.gd")

const HOLD_S := 0.033
const DECAY_S := 0.11
const TINT := Color(1.0, 0.4, 0.3)


func before_test() -> void:
	FlashGate.reset_rim_history()


func _flash_cfg() -> Dictionary:
	return GameData.get_domain("feedback").get("flash", {})


func _rim_cfg() -> Dictionary:
	return GameData.get_domain("feedback").get("rim", {})


func test_curve_is_full_during_hold() -> void:
	assert_float(HitFlashCurve.level(0.0, HOLD_S, DECAY_S)).is_equal(1.0)
	assert_float(HitFlashCurve.level(HOLD_S, HOLD_S, DECAY_S)).is_equal(1.0)


func test_curve_decays_fast_then_reaches_zero() -> void:
	var early := HitFlashCurve.level(HOLD_S + DECAY_S * 0.1, HOLD_S, DECAY_S, "expo_out")
	var mid := HitFlashCurve.level(HOLD_S + DECAY_S * 0.5, HOLD_S, DECAY_S, "expo_out")
	assert_float(early).is_less(1.0)
	assert_float(early).is_greater(mid)
	assert_float(mid).is_less(0.05)   # expo : l'essentiel est retombé à mi-déclin
	assert_float(HitFlashCurve.level(HOLD_S + DECAY_S, HOLD_S, DECAY_S)).is_equal(0.0)
	assert_float(HitFlashCurve.level(1.0, HOLD_S, DECAY_S)).is_equal(0.0)


func test_color_is_white_at_peak_and_attack_color_after() -> void:
	assert_object(HitFlashCurve.color(1.0, Color.WHITE, TINT)).is_equal(Color.WHITE)
	assert_object(HitFlashCurve.color(0.0, Color.WHITE, TINT)).is_equal(TINT)


func test_data_matches_the_aaa_curve() -> void:
	var s := HitFlashCurve.settings(_flash_cfg(), _rim_cfg(), false, 1.0, true, false)
	assert_float(float(s["hold_s"])).is_equal_approx(0.033, 0.0001)
	assert_float(float(s["decay_s"])).is_equal_approx(0.11, 0.0001)
	assert_str(str(s["curve"])).is_equal("expo_out")
	# DA 2026-12-14 (« éléments kitsch ») : le corps ne se remplit plus de blanc au pic (statue blanche sur les
	# modèles sombres) ; le liseré seul porte le coup, avec un léger éclat du corps
	assert_float(float(s["core"])).is_equal(0.0)
	assert_float(float(s["emission"])).is_less_equal(0.15)


func test_crit_is_stronger_and_longer() -> void:
	var n := HitFlashCurve.settings(_flash_cfg(), _rim_cfg(), false, 1.0, true, false)
	var c := HitFlashCurve.settings(_flash_cfg(), _rim_cfg(), true, 1.0, true, false)
	assert_float(float(c["strength"])).is_greater(float(n["strength"]))
	assert_float(float(c["emission"])).is_greater(float(n["emission"]))
	assert_float(float(c["hold_s"]) + float(c["decay_s"])).is_greater(float(n["hold_s"]) + float(n["decay_s"]))


func test_photosensitive_has_no_white_peak() -> void:
	var g := FlashGate.resolve(0.45, true, _flash_cfg())
	assert_bool(bool(g["peak"])).is_false()
	var s := HitFlashCurve.settings(_flash_cfg(), _rim_cfg(), false, float(g["mix"]), false, false)
	assert_float(float(s["hold_s"])).is_equal(0.0)
	assert_float(float(s["core"])).is_equal(0.0)


func test_photosensitive_over_limit_falls_back_to_faint_rim() -> void:
	var g := FlashGate.resolve(0.0, true, _flash_cfg())
	assert_bool(bool(g["rim_only"])).is_true()
	assert_float(float(g["mix"])).is_equal_approx(0.3, 0.0001)
	var s := HitFlashCurve.settings(_flash_cfg(), _rim_cfg(), false, float(g["mix"]), false, true)
	assert_float(float(s["emission"])).is_equal(0.0)
	assert_float(float(s["core"])).is_equal(0.0)
	assert_float(float(s["strength"])).is_greater(0.0)


func test_photosensitive_rim_fallback_is_rate_capped() -> void:
	# Coup de zone sur 60 ennemis, tous au-delà de la limite de flashs : au plus rim_max liserés dans la seconde.
	var cfg := _flash_cfg()
	var rim_max := int(cfg.get("photosensitive_rim_max_per_s", -1))
	assert_int(rim_max).is_equal(6)
	var shown := 0
	for i in 60:
		var g := FlashGate.resolve(0.0, true, cfg, 10.0 + i * 0.01)
		if float(g["mix"]) > 0.0:
			shown += 1
			assert_bool(bool(g["peak"])).is_false()
			assert_bool(bool(g["rim_only"])).is_true()
	assert_int(shown).is_equal(rim_max)
	# Le dernier coup refusé ne montre rien, sans pic blanc.
	var refused := FlashGate.resolve(0.0, true, cfg, 10.7)
	assert_float(float(refused["mix"])).is_equal(0.0)
	assert_bool(bool(refused["peak"])).is_false()
	# La fenêtre glisse : une seconde après le premier liseré, la cadence revient.
	assert_float(float(FlashGate.resolve(0.0, true, cfg, 11.05)["mix"])).is_equal_approx(0.3, 0.0001)


func test_normal_mode_keeps_the_peak_and_no_fallback() -> void:
	assert_bool(bool(FlashGate.resolve(1.0, false, _flash_cfg())["peak"])).is_true()
	assert_float(float(FlashGate.resolve(0.0, false, _flash_cfg())["mix"])).is_equal(0.0)
	assert_float(float(FlashGate.resolve(0.0, true, {"photosensitive_fallback": "none"})["mix"])).is_equal(0.0)


func test_rim_hit_lights_the_core_at_peak_then_detaches() -> void:
	var mat := StandardMaterial3D.new()
	var rim := RimFlash.new(self, [mat])
	rim.hit(Color.WHITE, TINT, 2.5, 0.55, HOLD_S, DECAY_S, "expo_out", 0.9)
	var m := rim.material()
	assert_float(float(m.get_shader_parameter("core"))).is_equal_approx(0.55, 0.0001)
	assert_object(m.get_shader_parameter("color")).is_equal(Vector3(1.0, 1.0, 1.0))
	assert_float(mat.emission_energy_multiplier).is_equal_approx(0.9, 0.0001)
	rim.call("_set_hit_t", HOLD_S + DECAY_S)
	assert_bool(rim.is_attached()).is_false()
	assert_float(mat.emission_energy_multiplier).is_equal(0.0)
	rim.clear()


func test_squash_keeps_volume_and_is_bounded() -> void:
	var cfg: Dictionary = (GameData.get_domain("feedback").get("hit_common", {}) as Dictionary).get("squash", {})
	var light := HitSquash.amount(cfg, false)
	var heavy := HitSquash.amount(cfg, true)
	assert_float(light).is_equal_approx(0.06, 0.0001)
	assert_float(heavy).is_greater(light)
	var v := HitSquash.scale_for(heavy)
	assert_float(v.y).is_less(1.0)
	assert_float(v.x).is_greater(1.0)
	assert_float(v.x * v.y * v.z).is_equal_approx(1.0, 0.0001)
	assert_float(HitSquash.scale_for(5.0).y).is_equal_approx(1.0 - HitSquash.MAX_AMOUNT, 0.0001)
	assert_object(HitSquash.scale_for(0.0)).is_equal(Vector3.ONE)


## Revue 2026-12-03 : relance au pic max(courant, nouveau) depuis le facteur courant ; l'écrasement multiplie le pop.
func test_squash_retrigger_and_pop_composition() -> void:
	assert_float(HitSquash.peak(0.10, 0.06)).is_equal_approx(0.10, 0.0001)
	assert_float(HitSquash.peak(0.03, 0.06)).is_equal_approx(0.06, 0.0001)
	assert_float(HitSquash.peak(0.0, 9.0)).is_equal_approx(HitSquash.MAX_AMOUNT, 0.0001)
	assert_float(HitSquash.start_fraction(0.03, 0.06)).is_equal_approx(0.5, 0.0001)
	assert_float(HitSquash.start_fraction(0.0, 0.06)).is_equal(0.0)
	assert_float(HitSquash.start_fraction(0.1, 0.0)).is_equal(0.0)
	assert_object(HitSquash.body_scale(2.0, 1.0, 0.0)).is_equal(Vector3.ONE * 2.0)
	var v := HitSquash.body_scale(2.0, 0.5, 0.12)
	assert_vector(v).is_equal_approx(HitSquash.scale_for(0.12), Vector3.ONE * 0.0001)
