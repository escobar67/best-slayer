extends GdUnitTestSuite
## Couvre : GDD Héros & compétences R1, R3, R4, R11, R12, CA-01 (fiche), CA-08 (étourdi) ; TR-heros-001/002.
## Story heros-et-competences-002.

const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")


func test_every_hero_sheet_has_the_four_named_pieces() -> void:
	for id in Roster.IDS:
		var errors := HeroKit.validate(Roster.data(id))
		assert_array(errors).override_failure_message(", ".join(errors)).is_empty()
		assert_int(HeroKit.piece_names(Roster.data(id)).size()).is_equal(4)


func test_missing_piece_is_reported_with_hero_name() -> void:
	var data := (Roster.data("fantassin") as Dictionary).duplicate(true)
	data.erase("passive")
	var errors := HeroKit.validate(data)
	assert_array(errors).contains(["fantassin : pièce « passive » manquante"])


## CA-01 : base du Fantassin (100 PV, 7 m/s, 10 armure, dash 0,7 s).
func test_fantassin_sheet_has_reference_stats() -> void:
	var st: Dictionary = Roster.data("fantassin")["stats"]
	assert_float(float(st["max_health"])).is_equal(100.0)
	assert_float(float(st["move_speed"])).is_equal(7.0)
	assert_float(float(st["armor"])).is_equal(10.0)
	assert_float(float(st["dash_cooldown"])).is_equal(0.7)
	assert_array(HeroKit.piece_names(Roster.data("fantassin"))).is_equal(
			["Combo d'épée", "Lame boomerang", "Tempête de ferraille", "Rouille mordante"])


func test_skill_is_accepted_when_ready() -> void:
	assert_str(HeroKit.skill_refusal({"authority": true, "cooldown_left": 0.0})).is_equal(HeroKit.OK)


## CA-08 : étourdi → rien ne part (ni compétence, ni relance, ni ultime).
func test_stunned_hero_cannot_cast_skill_recast_or_ultimate() -> void:
	assert_str(HeroKit.skill_refusal({"stunned": true})).is_equal(HeroKit.REFUSED_STUNNED)
	assert_str(HeroKit.skill_refusal({"stunned": true, "recast": true})).is_equal(HeroKit.REFUSED_STUNNED)
	assert_str(HeroKit.ultimate_refusal({"stunned": true, "gauge_full": true})).is_equal(HeroKit.REFUSED_STUNNED)


func test_dead_hero_cannot_cast() -> void:
	assert_str(HeroKit.skill_refusal({"dead": true})).is_equal(HeroKit.REFUSED_DEAD)
	assert_str(HeroKit.ultimate_refusal({"dead": true, "gauge_full": true})).is_equal(HeroKit.REFUSED_DEAD)


func test_cooldown_blocks_skill_but_not_recast() -> void:
	assert_str(HeroKit.skill_refusal({"cooldown_left": 1.2})).is_equal(HeroKit.REFUSED_COOLDOWN)
	assert_str(HeroKit.skill_refusal({"cooldown_left": 1.2, "recast": true})).is_equal(HeroKit.OK)


func test_ultimate_needs_full_gauge_and_no_cast_in_progress() -> void:
	assert_str(HeroKit.ultimate_refusal({"gauge_full": false})).is_equal(HeroKit.REFUSED_GAUGE)
	assert_str(HeroKit.ultimate_refusal({"gauge_full": true, "casting": true})).is_equal(HeroKit.REFUSED_BUSY)
	assert_str(HeroKit.ultimate_refusal({"gauge_full": true})).is_equal(HeroKit.OK)


## TR-heros-002 : un client ne décide pas d'un lancer.
func test_client_never_validates_a_cast() -> void:
	assert_str(HeroKit.skill_refusal({"authority": false})).is_equal(HeroKit.REFUSED_CLIENT)
	assert_str(HeroKit.ultimate_refusal({"authority": false, "gauge_full": true})).is_equal(HeroKit.REFUSED_CLIENT)


## F4 : recharge = base × skill_cooldown_mult.
func test_skill_cooldown_follows_f4() -> void:
	assert_float(HeroKit.skill_cooldown(4.0, 1.0)).is_equal(4.0)
	assert_float(HeroKit.skill_cooldown(4.0, 0.75)).is_equal(3.0)
