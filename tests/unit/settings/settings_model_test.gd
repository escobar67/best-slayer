extends GdUnitTestSuite

const M := preload("res://src/core/settings_model.gd")


func test_defaults_cover_all_actions() -> void:
	var b := M.default_bindings()
	assert_int(b.size()).is_equal(M.ACTIONS.size())
	assert_bool(b.has("sheet")).is_true()
	assert_array(M.missing_keyboard_actions(b)).is_empty()


func test_event_roundtrip() -> void:
	for d in [{"t": "key", "c": KEY_Q}, {"t": "mouse", "c": MOUSE_BUTTON_RIGHT}, {"t": "pad", "c": JOY_BUTTON_X}, {"t": "axis", "c": JOY_AXIS_LEFT_X, "v": -1}]:
		var ev := M.dict_to_event(d)
		assert_object(ev).is_not_null()
		assert_dict(M.event_to_dict(ev)).is_equal(d)


func test_assign_swaps_on_conflict() -> void:
	var b := M.default_bindings()
	var swapped := M.assign(b, "jump", {"t": "key", "c": KEY_E})  # E = ultime
	assert_str(swapped).is_equal("ultimate")
	assert_int(int(b["jump"]["kb"]["c"])).is_equal(KEY_E)
	assert_int(int(b["ultimate"]["kb"]["c"])).is_equal(KEY_SPACE)


func test_assign_without_conflict() -> void:
	var b := M.default_bindings()
	assert_str(M.assign(b, "dash", {"t": "key", "c": KEY_G})).is_empty()
	assert_int(int(b["dash"]["kb"]["c"])).is_equal(KEY_G)


func test_pad_and_keyboard_slots_independent() -> void:
	var b := M.default_bindings()
	assert_str(M.find_conflict(b, "dash", {"t": "pad", "c": JOY_BUTTON_A})).is_equal("jump")
	assert_str(M.find_conflict(b, "dash", {"t": "key", "c": KEY_G})).is_empty()


func test_capture_rules() -> void:
	var esc := InputEventKey.new()
	esc.physical_keycode = KEY_ESCAPE
	esc.pressed = true
	assert_bool(M.is_capturable(esc)).is_false()
	var k := InputEventKey.new()
	k.physical_keycode = KEY_G
	k.pressed = true
	assert_bool(M.is_capturable(k)).is_true()
	var weak := InputEventJoypadMotion.new()
	weak.axis_value = 0.3
	assert_bool(M.is_capturable(weak)).is_false()


func test_merge_ignores_garbage_and_duplicates() -> void:
	var saved := {"jump": {"kb": {"t": "key", "c": KEY_W}}, "dash": "oops", "nope": {}}
	var b := M.merge_bindings(saved)
	assert_int(b.size()).is_equal(M.ACTIONS.size())
	assert_str(M.find_conflict(b, "jump", b["jump"]["kb"])).is_empty()


func test_clamp_video() -> void:
	var v := M.clamp_video({"fov": 500.0, "scale_3d": 0.1, "msaa_3d": 9, "fps_cap": -3, "vsync": "x"})
	assert_float(v["fov"]).is_equal(110.0)
	assert_float(v["scale_3d"]).is_equal(0.5)
	assert_int(v["msaa_3d"]).is_equal(3)
	assert_int(v["fps_cap"]).is_equal(0)
	assert_bool(v["vsync"]).is_true()


# --- Plein écran pour les testeurs (2026-11-15) ----------------------------------------------------

func test_game_opens_in_fullscreen_by_default() -> void:
	assert_int(int(M.VIDEO_DEFAULTS["window_mode"])).is_equal(1)
	assert_int(int(M.clamp_video({})["window_mode"])).is_equal(1)


func test_3d_is_rendered_at_1080p_at_most() -> void:
	assert_float(M.effective_scale_3d(1080, 1.0)).is_equal(1.0)        # écran Full HD : rendu natif
	assert_float(M.effective_scale_3d(900, 0.8)).is_equal(0.8)         # fenêtre plus petite : choix du joueur
	assert_float(M.effective_scale_3d(2160, 1.0)).is_equal_approx(0.5, 0.0001)    # 4K → 1080p
	assert_float(M.effective_scale_3d(1440, 1.0)).is_equal_approx(0.75, 0.0001)   # 1440p → 1080p
	assert_float(M.effective_scale_3d(2160, 0.5)).is_equal_approx(0.25, 0.0001)   # le choix du joueur se cumule


func test_f11_is_reserved_for_fullscreen() -> void:
	var f11 := InputEventKey.new()
	f11.physical_keycode = KEY_F11
	f11.pressed = true
	assert_bool(M.is_capturable(f11)).is_false()


## Grain du Radôme (2026-11-27) : lissage temporel activé par défaut, et gardé tel quel pour un profil d'avant.
func test_taa_is_on_by_default_and_old_profiles_get_it() -> void:
	assert_bool(bool(M.clamp_video({})["taa"])).is_true()
	assert_bool(bool(M.clamp_video({"msaa_3d": 2})["taa"])).is_true()
	assert_bool(bool(M.clamp_video({"taa": false})["taa"])).is_false()


## Audit du 2026-12-04, point 34 : 80° vertical ≈ 111° horizontal en 16:9, trop large ; défaut entre 65 et 70°.
func test_default_vertical_fov_is_between_65_and_70() -> void:
	assert_float(float(M.VIDEO_DEFAULTS["fov"])).is_between(65.0, 70.0)
	assert_float(float(M.clamp_video({})["fov"])).is_between(65.0, 70.0)


# --- Pile de rendu par défaut (audit 2026-12-04, point 47) -------------------------------------------

## MSAA 2x + TAA était redondant : par défaut, TAA seul, MSAA coupé ; la résolution native est une option, coupée.
func test_render_defaults_are_taa_without_msaa_and_capped_resolution() -> void:
	var v := M.clamp_video({})
	assert_int(int(v["msaa_3d"])).is_equal(0)
	assert_bool(bool(v["taa"])).is_true()
	assert_bool(bool(v["native_resolution"])).is_false()


func test_scaling_mode_is_fsr2_below_full_scale_and_bilinear_at_full_scale() -> void:
	assert_int(M.scaling_3d_mode(0.75, "forward_plus")).is_equal(Viewport.SCALING_3D_MODE_FSR2)
	assert_int(M.scaling_3d_mode(0.5, "mobile")).is_equal(Viewport.SCALING_3D_MODE_FSR2)
	assert_int(M.scaling_3d_mode(1.0, "forward_plus")).is_equal(Viewport.SCALING_3D_MODE_BILINEAR)
	# Rendu de compatibilité : pas de FSR dans le moteur
	assert_int(M.scaling_3d_mode(0.75, "gl_compatibility")).is_equal(Viewport.SCALING_3D_MODE_BILINEAR)


func test_native_resolution_ignores_the_1080p_cap_and_the_scale_slider() -> void:
	assert_float(M.effective_scale_3d(2160, 1.0, true)).is_equal(1.0)
	assert_float(M.effective_scale_3d(1440, 0.6, true)).is_equal(1.0)
	assert_float(M.effective_scale_3d(2160, 1.0, false)).is_equal_approx(0.5, 0.0001)


## Migration douce : seul l'ancien défaut exact (MSAA 2x avec TAA) passe en TAA seul ; les choix du joueur restent.
func test_old_msaa_default_is_migrated_but_player_choices_are_kept() -> void:
	# [vidéo lue, version du fichier, MSAA attendu]
	for case: Array in [
			[{"msaa_3d": 1, "taa": true}, 3, 0],      # ancien défaut → TAA seul
			[{"msaa_3d": 1}, 2, 0],                   # TAA absent du fichier (avant le 2026-11-27) : défaut actif
			[{"msaa_3d": 1, "taa": false}, 3, 1],     # TAA coupé par le joueur : il garde son MSAA
			[{"msaa_3d": 2, "taa": true}, 3, 2],      # MSAA 4x choisi : gardé
			[{"msaa_3d": 1, "taa": true}, 4, 1],      # fichier déjà à la version 4 : choix du joueur
			[{"msaa_3d": "abc", "taa": "x"}, 3, 0]]:  # fichier abîmé : pas d'erreur, défaut
		var v := M.clamp_video(M.migrate_video(case[0], int(case[1])))
		assert_int(int(v["msaa_3d"])).override_failure_message(str(case)).is_equal(int(case[2]))
