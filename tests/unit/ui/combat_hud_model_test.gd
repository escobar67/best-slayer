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


# --- Story hud-003 -------------------------------------------------------------------------

## CA-03 : pulsation du bord à 25 %, pas à 45 % ; jamais quand le héros est à 0.
func test_low_health_alert_below_threshold_only() -> void:
	assert_bool(M.low_health_alert(0.25, 0.3)).is_true()
	assert_bool(M.low_health_alert(0.45, 0.3)).is_false()
	assert_bool(M.low_health_alert(0.0, 0.3)).is_false()


## Perte en deux temps : la traînée tient `hold`, puis rejoint la vie actuelle en `fade` secondes.
func test_damage_trail_holds_then_fades_in_fade_time() -> void:
	# Arrange : coup de 1,0 → 0,6
	var trail := 1.0
	var held := 0.0
	var dt := 1.0 / 60.0
	# Act / Assert : pendant le maintien, rien ne bouge
	trail = M.trail_step(trail, 0.6, 0.4, 0.1, dt, 0.15, 0.4)
	assert_float(trail).is_equal(1.0)
	# Act : 0,4 s de fonte
	held = 0.15
	for i in 24:
		trail = M.trail_step(trail, 0.6, 0.4, held, dt, 0.15, 0.4)
		held += dt
	# Assert
	assert_float(trail).is_equal_approx(0.6, 0.001)


func test_trail_never_below_current_health() -> void:
	assert_float(M.trail_step(0.5, 0.7, 0.2, 1.0, 0.016)).is_equal(0.7)


func test_pulse_alpha_stays_in_range_and_cycles() -> void:
	assert_float(M.pulse_alpha(0.0, 0.9, 0.25, 0.6)).is_equal_approx(0.25, 0.0001)
	assert_float(M.pulse_alpha(0.45, 0.9, 0.25, 0.6)).is_equal_approx(0.6, 0.0001)
	assert_float(M.pulse_alpha(0.9, 0.9, 0.25, 0.6)).is_equal_approx(0.25, 0.0001)


func test_flash_alpha_decays_to_zero() -> void:
	assert_float(M.flash_alpha(0.0, 0.3)).is_equal(1.0)
	assert_float(M.flash_alpha(0.15, 0.3)).is_equal_approx(0.5, 0.0001)
	assert_float(M.flash_alpha(0.4, 0.3)).is_equal(0.0)


# --- Story hud-006 : écrans de fin ------------------------------------------------------------

## CA-08 : défaite par temps écoulé → titre, cause « Temps écoulé », et les quatre chiffres du bilan.
func test_end_summary_defeat_by_time_names_the_cause_and_four_stats() -> void:
	# Arrange / Act
	var s := M.end_summary(false, "time", 2400.0, 37, 18, 12)
	# Assert
	assert_str(s["title"]).is_equal("DÉFAITE")
	assert_str(s["cause"]).is_equal("Temps écoulé")
	assert_array(s["lines"]).contains_exactly(["Temps : 40:00", "Kills : 37", "Niveau : 18", "Vague atteinte : 12"])
	var stats: Array = s["stats"]
	assert_int(stats.size()).is_equal(4)
	assert_dict(stats[0]).is_equal({"label": "Temps", "value": "40:00"})
	assert_dict(stats[1]).is_equal({"label": "Kills", "value": "37"})
	assert_dict(stats[2]).is_equal({"label": "Niveau", "value": "18"})
	assert_dict(stats[3]).is_equal({"label": "Vague atteinte", "value": "12"})


func test_end_summary_victory_has_no_cause() -> void:
	var s := M.end_summary(true, "", 266.0, 120, 9, 8)
	assert_str(s["title"]).is_equal("VICTOIRE")
	assert_str(s["cause"]).is_empty()
	assert_dict((s["stats"] as Array)[0]).is_equal({"label": "Temps", "value": "4:26"})


## Le serveur de partie donne « abandoned » pour un abandon et « no_lives » quand il n'y a plus de réapparition.
func test_end_summary_recognises_the_reasons_sent_by_the_match_server() -> void:
	assert_str(M.end_summary(false, "abandoned", 10.0, 0, 1, 1)["cause"]).is_equal("Partie abandonnée")
	assert_str(M.end_summary(false, "abandon", 10.0, 0, 1, 1)["cause"]).is_equal("Partie abandonnée")
	assert_str(M.end_summary(false, "no_lives", 10.0, 0, 1, 1)["cause"]).is_equal("Plus de réapparition")
	assert_str(M.end_summary(false, "", 10.0, 0, 1, 1)["cause"]).is_equal("Plus de réapparition")
	assert_str(M.end_summary(false, "boss_missing", 10.0, 0, 1, 1)["cause"]).is_equal("Boss final introuvable")


## Verrou des boutons, sans appui du joueur : fermés avant `lock` secondes, ouverts à partir de `lock`.
func test_end_buttons_stay_locked_until_the_lock_time() -> void:
	assert_bool(M.end_buttons_unlocked(0.0, INF, 0.8, 0.35, 2.5)).is_false()
	assert_bool(M.end_buttons_unlocked(0.79, INF, 0.8, 0.35, 2.5)).is_false()
	assert_bool(M.end_buttons_unlocked(0.8, INF, 0.8, 0.35, 2.5)).is_true()
	assert_bool(M.end_buttons_unlocked(0.0, INF, 0.0, 0.35, 2.5)).is_true()
	assert_bool(M.end_buttons_unlocked(0.0, INF, -1.0, 0.35, 2.5)).is_true()


## Un joueur qui martèle une touche garde le verrou fermé : il faut `quiet` secondes de calme, au plus `max_lock`.
func test_end_buttons_wait_for_quiet_after_presses_but_never_past_the_maximum() -> void:
	assert_bool(M.end_buttons_unlocked(1.0, 0.1, 0.8, 0.35, 2.5)).is_false()
	assert_bool(M.end_buttons_unlocked(1.0, 0.35, 0.8, 0.35, 2.5)).is_true()
	assert_bool(M.end_buttons_unlocked(2.4, 0.0, 0.8, 0.35, 2.5)).is_false()
	assert_bool(M.end_buttons_unlocked(2.5, 0.0, 0.8, 0.35, 2.5)).is_true()


## Apparition en fondu pendant le verrou : 0 au départ, 1 à la fin, jamais au-delà.
func test_end_reveal_grows_from_zero_to_one_during_the_lock() -> void:
	assert_float(M.end_reveal(0.0, 0.8)).is_equal(0.0)
	assert_float(M.end_reveal(0.4, 0.8)).is_equal_approx(0.5, 0.0001)
	assert_float(M.end_reveal(0.8, 0.8)).is_equal(1.0)
	assert_float(M.end_reveal(5.0, 0.8)).is_equal(1.0)
	assert_float(M.end_reveal(0.0, 0.0)).is_equal(1.0)
