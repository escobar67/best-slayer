extends GdUnitTestSuite
## Audit du 2026-12-04, point 18 : les icônes compétence et ultime du HUD ne sont plus orange feu pour tous les
## héros. L'accent suit la couleur du héros (`hero_roster.gd > COLORS`) ; si cette couleur tombe dans un code
## réservé de la bible (§ 4 : feu, foudre, faille, danger, récompense, lus dans `feedback.json`), il devient ivoire neutre.

const M := preload("res://src/ui/combat_hud_model.gd")
const Hud := preload("res://src/ui/hud.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const GameData := preload("res://src/core/game_data.gd")


func _accent(hero_id: String) -> Color:
	return M.hero_ability_accent(Roster.COLORS[hero_id], GameData.get_domain("feedback"), GameData.get_domain("hud"))


func _fire() -> Color:
	return Color(str((GameData.get_domain("feedback")["numbers"]["colors"] as Dictionary)["feu"]))


## Plus aucun emplacement compétence / ultime n'a d'orange feu écrit en dur.
func test_skill_and_ult_slots_have_no_fixed_fire_orange() -> void:
	for slot: Dictionary in Hud.ABILITY_SLOTS:
		if str(slot["id"]) in ["skill", "ult"]:
			assert_bool(slot.has("color")).override_failure_message("%s a encore une couleur fixe" % slot["id"]).is_false()


## Aucun héros n'a l'orange feu comme accent.
func test_no_hero_gets_fire_orange() -> void:
	for id: String in Roster.IDS:
		assert_bool(_accent(id).is_equal_approx(_fire())).override_failure_message(id).is_false()


## Le Fantassin garde son turquoise d'énergie (code qui lui est propre) ; Demain-9 son blanc argenté (neutre).
func test_heroes_with_free_color_keep_it() -> void:
	assert_object(_accent("fantassin")).is_equal(Roster.COLORS["fantassin"])
	assert_object(_accent("demain_9")).is_equal(Roster.COLORS["demain_9"])


## Sévère (rouge-orangé, entre le feu et le danger corps à corps) et Brèche (violet de la Faille) : ivoire.
func test_heroes_in_reserved_code_fall_back_to_ivory() -> void:
	assert_object(_accent("severe")).is_equal(UiTheme.IVORY)
	assert_object(_accent("breche")).is_equal(UiTheme.IVORY)


## Règle pure : une teinte à moins de la marge d'un code réservé saturé bascule en neutre ; une couleur peu
## saturée (gris, blanc) n'est jamais considérée comme un code réservé.
func test_rule_hue_margin_and_saturation() -> void:
	var reserved: Array[Color] = [Color(1.0, 0.0, 0.0)]
	var neutral := Color(0.5, 0.5, 0.5)
	assert_object(M.ability_accent(Color(1.0, 0.1, 0.0), reserved, neutral, 20.0, 0.25)).is_equal(neutral)
	assert_object(M.ability_accent(Color(0.0, 1.0, 0.0), reserved, neutral, 20.0, 0.25)).is_equal(Color(0.0, 1.0, 0.0))
	assert_object(M.ability_accent(Color(0.9, 0.85, 0.85), reserved, neutral, 20.0, 0.25)).is_equal(Color(0.9, 0.85, 0.85))


## Les codes réservés viennent des données (dégâts, flashs, télégraphes) et contiennent bien le feu.
func test_reserved_colors_read_from_feedback_data() -> void:
	var reserved := M.reserved_colors(GameData.get_domain("feedback"))
	assert_bool(reserved.any(func(c: Color) -> bool: return c.is_equal_approx(_fire()))).is_true()
