extends GdUnitTestSuite
## Story boss-002 — Phases par seuils de PV (GDD Boss scriptés R5, cas limites ; CA-05).

const Phases := preload("res://src/gameplay/bosses/boss_phases.gd")
const GameData := preload("res://src/core/game_data.gd")

const MID_HP := 5000.0


func test_hit_from_51_percent_to_30_percent_stops_at_50_percent() -> void:  # CA-05
	# Arrange : Contremaître de 10:00 à 51 %
	var ph: RefCounted = Phases.new([0.5])
	var health := MID_HP * 0.51
	# Act : un coup qui l'amènerait à 30 %
	var dealt: float = ph.clamp_damage(health, MID_HP, MID_HP * 0.21)
	health -= dealt
	# Assert
	assert_float(health).is_equal_approx(MID_HP * 0.5, 0.001)
	assert_bool(ph.reached(health, MID_HP)).is_true()
	assert_int(ph.advance()).is_equal(2)


func test_last_phase_has_no_threshold_and_takes_full_damage() -> void:
	var ph: RefCounted = Phases.new([0.5])
	ph.advance()
	assert_float(ph.next_threshold_hp(MID_HP)).is_equal(-1.0)
	assert_float(ph.clamp_damage(100.0, MID_HP, 900.0)).is_equal(900.0)
	assert_bool(ph.reached(0.0, MID_HP)).is_false()


func test_final_boss_three_phases_cannot_skip_a_phase() -> void:
	var ph: RefCounted = Phases.new([0.66, 0.33])
	var max_hp := 40000.0
	var health := max_hp * 0.70
	# Un coup énorme de 70 % → arrêt à 66 %
	health -= ph.clamp_damage(health, max_hp, max_hp * 0.70)
	assert_float(health).is_equal_approx(max_hp * 0.66, 0.01)
	ph.advance()
	health -= ph.clamp_damage(health, max_hp, max_hp)
	assert_float(health).is_equal_approx(max_hp * 0.33, 0.01)
	assert_int(ph.advance()).is_equal(3)
	assert_int(ph.advance()).is_equal(3)  # pas de 4ᵉ phase


## Audit 2026-12-04 point 7 (décision de Juan David) : seuil atteint pendant l'Étourdi → les coups suivants font
## des dégâts jusqu'au seuil SUIVANT (jamais deux phases sautées), au lieu de 0.
func test_pending_change_lets_damage_through_down_to_the_following_threshold() -> void:
	var ph: RefCounted = Phases.new([0.66, 0.33])
	var max_hp := 40000.0
	var health := max_hp * 0.66
	ph.pending = true
	# Un petit coup passe en entier
	assert_float(ph.clamp_damage(health, max_hp, 500.0)).is_equal(500.0)
	# Un coup énorme s'arrête au seuil suivant (33 %), le reste est perdu
	health -= ph.clamp_damage(health, max_hp, max_hp)
	assert_float(health).is_equal_approx(max_hp * 0.33, 0.01)
	assert_bool(ph.reached(health, max_hp)).is_true()
	# Une seule phase à la fois : la fin de l'Étourdi joue la phase 2, pas la 3
	assert_int(ph.advance()).is_equal(2)
	assert_bool(ph.pending).is_false()


func test_pending_change_before_last_phase_never_kills_the_boss() -> void:
	# Boss à 2 phases : pas de seuil suivant, il ne peut pas mourir avant d'avoir joué sa dernière phase
	var ph: RefCounted = Phases.new([0.5])
	ph.pending = true
	var health := MID_HP * 0.5
	assert_float(ph.clamp_damage(health, MID_HP, 300.0)).is_equal(300.0)
	health -= ph.clamp_damage(health, MID_HP, MID_HP)
	assert_float(health).is_greater(0.0)
	assert_bool(ph.reached(health, MID_HP)).is_false()
	assert_int(ph.advance()).is_equal(2)


func test_boss_data_thresholds_match_gdd() -> void:
	var all := GameData.get_domain("bosses")
	assert_float(float((all["contremaitre"] as Dictionary)["phase2_at"])).is_equal(0.5)
	assert_float(float((all["mere_crachat"] as Dictionary)["phase2_at"])).is_equal(0.5)
	assert_array((all["grand_recycleur"] as Dictionary)["phases"]).is_equal([0.66, 0.33])
	assert_float(float((all["contremaitre"] as Dictionary)["phase_transition"])).is_equal(1.5)
