extends GdUnitTestSuite
## Modèle pur du HUD de combat (GDD HUD de combat) : F1, F2, touches, textes, alertes, barres ennemies, fin, échelle.

const M := preload("res://src/ui/combat_hud_model.gd")


# --- Story hud-001 -------------------------------------------------------------------------

## CA-03 : 61 % vert, 45 % jaune, 25 % rouge.
func test_hp_color_bands_follow_f1_thresholds() -> void:
	# Arrange / Act / Assert
	assert_str(M.hp_band(0.61)).is_equal("high")
	assert_str(M.hp_band(0.45)).is_equal("mid")
	assert_str(M.hp_band(0.25)).is_equal("low")
	assert_object(M.hp_color(0.61)).is_equal(M.HP_HIGH_COLOR)
	assert_object(M.hp_color(0.45)).is_equal(M.HP_MID_COLOR)
	assert_object(M.hp_color(0.25)).is_equal(M.HP_LOW_COLOR)


## Bornes exactes de F1 : 0,6 est jaune, 0,3 est rouge.
func test_hp_band_boundaries_are_inclusive_on_the_low_side() -> void:
	assert_str(M.hp_band(0.6)).is_equal("mid")
	assert_str(M.hp_band(0.3)).is_equal("low")
	assert_str(M.hp_band(0.31)).is_equal("mid")


func test_hp_text_always_shows_numbers() -> void:
	assert_str(M.hp_text(24.2, 100.0)).is_equal("25 / 100")
	assert_str(M.hp_text(-3.0, 100.0)).is_equal("0 / 100")


## F2 : remplissage = 1 − restant / total.
func test_ability_fill_is_one_minus_remaining_ratio() -> void:
	var st := M.ability_state(0.25)
	assert_float(st["fill"]).is_equal_approx(0.75, 0.0001)
	assert_bool(st["ready"]).is_false()
	assert_bool(st["barred"]).is_false()
	assert_bool(M.ability_state(0.0)["ready"]).is_true()


## CA-04 : lame en vol → icône pleine et barrée ; à son retour la recharge s'affiche.
func test_skill_in_flight_is_full_and_barred_then_shows_cooldown() -> void:
	var flying := M.ability_state(1.0, true)
	assert_float(flying["fill"]).is_equal(1.0)
	assert_bool(flying["barred"]).is_true()
	assert_bool(flying["ready"]).is_false()
	var back := M.ability_state(0.5, false)
	assert_float(back["fill"]).is_equal_approx(0.5, 0.0001)
	assert_bool(back["barred"]).is_false()


func test_ult_state_ready_only_when_full() -> void:
	assert_bool(M.ult_state(99.0, 100.0)["ready"]).is_false()
	assert_bool(M.ult_state(100.0, 100.0)["ready"]).is_true()
	assert_float(M.ult_state(5.0, 0.0)["fill"]).is_equal(0.0)


## CA-05 : la touche affichée vient de la liaison (ultime remappé sur F → « F »).
func test_short_key_keeps_remapped_key_and_shortens_mouse() -> void:
	assert_str(M.short_key("F")).is_equal("F")
	assert_str(M.short_key("Clic droit")).is_equal("Clic D")
	assert_str(M.short_key("")).is_equal("—")


func test_just_ready_is_a_rising_edge() -> void:
	assert_bool(M.just_ready(false, true)).is_true()
	assert_bool(M.just_ready(true, true)).is_false()
	assert_bool(M.just_ready(true, false)).is_false()


# --- Story hud-002 -------------------------------------------------------------------------

func test_wave_text_shows_number_and_special_type() -> void:
	assert_str(M.wave_text(3, 20)).is_equal("Vague 3 / 20")
	assert_str(M.wave_text(3, 20, "Essaim")).is_equal("Vague 3 / 20  ·  Essaim")
	assert_str(M.wave_text(0, 20)).is_equal("Prépare-toi…")


func test_wave_time_text_is_empty_outside_waves_and_rounds_up() -> void:
	assert_str(M.wave_time_text(-1.0)).is_empty()
	assert_str(M.wave_time_text(41.2)).is_equal("reste 0:42")
	assert_str(M.format_clock(125.9)).is_equal("2:05")


func test_corner_counters_texts() -> void:
	assert_str(M.lives_text(2)).is_equal("♥ ×2")
	assert_str(M.lives_text(-1)).is_equal("♥ ×0")
	assert_str(M.rerolls_text(3)).is_equal("Relances : 3")
	assert_str(M.pending_offers_text(0)).is_empty()
	assert_str(M.pending_offers_text(2)).is_equal("Offre ×2 [Tab]")
