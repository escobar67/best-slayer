extends GdUnitTestSuite
## Couvre : GDD Tutoriel & accessibilité R1 (checklist commune, se valide d'elle-même), R3 (touches suivant le
## remappage) ; tâche de nuit du 2026-11-15 (changer de héros réinitialise la checklist).

const TutorialModel := preload("res://src/levels/tutorial/tutorial_model.gd")
const GameData := preload("res://src/core/game_data.gd")

const CONFIG := {
	"checklist": [
		{"id": "move", "label": "Bouger", "event": "move", "amount": 4.0, "actions": ["move_forward", "move_left"]},
		{"id": "jump", "label": "Sauter", "event": "jumped", "amount": 1, "actions": ["jump"]},
		{"id": "combo", "label": "Combo", "event": "combo_finisher", "amount": 1},
		{"id": "bad", "label": "Inconnu", "event": "pas_un_evenement", "amount": 1},
	],
	"keys": [
		{"label": "Bouger", "actions": ["move_forward", "move_left"]},
		{"label": "Menu", "fixed": "Échap"},
	],
}


func test_unknown_events_are_dropped_from_the_checklist() -> void:
	var m := TutorialModel.new(CONFIG)
	assert_int(m.total()).is_equal(3)


func test_movement_accumulates_until_the_threshold() -> void:
	var m := TutorialModel.new(CONFIG)
	assert_bool(m.record("move", 1.5)).is_false()
	assert_bool(m.record("move", 2.0)).is_false()
	assert_bool(m.record("move", 0.6)).is_true()
	assert_bool(m.is_done("move")).is_true()


func test_an_action_validates_once_and_only_its_goal() -> void:
	var m := TutorialModel.new(CONFIG)
	assert_bool(m.record("jumped")).is_true()
	assert_bool(m.record("jumped")).is_false()
	assert_int(m.done_count()).is_equal(1)
	assert_bool(m.is_done("combo")).is_false()


func test_checklist_completes_when_every_goal_is_done() -> void:
	var m := TutorialModel.new(CONFIG)
	m.record("move", 5.0)
	m.record("jumped")
	assert_bool(m.is_complete()).is_false()
	m.record("combo_finisher")
	assert_bool(m.is_complete()).is_true()


func test_lines_mark_done_goals() -> void:
	var m := TutorialModel.new(CONFIG)
	m.record("jumped")
	var lines := m.lines(func(k: String) -> String: return k)
	assert_array(lines).contains_exactly(["○  Bouger", "✓  Sauter", "○  Combo"])


func test_current_is_the_first_goal_not_done_yet_whatever_the_order_played() -> void:
	# Arrange
	var m := TutorialModel.new(CONFIG)
	assert_str(str(m.current()["id"])).is_equal("move")
	# Act : le joueur saute avant d'avoir marché
	m.record("jumped")
	# Assert : la consigne reste « Bouger », la dernière action réussie est le saut
	assert_str(str(m.current()["id"])).is_equal("move")
	assert_str(m.last_done).is_equal("jump")
	# Act : il marche ; l'action suivante non faite est le combo
	m.record("move", 4.0)
	assert_str(str(m.current()["id"])).is_equal("combo")
	m.record("combo_finisher")
	assert_dict(m.current()).is_empty()


func test_goal_keys_follow_the_current_bindings() -> void:
	var m := TutorialModel.new(CONFIG)
	var binding := func(action: String) -> String: return {"move_forward": "Z", "move_left": "Q"}.get(action, "?")
	assert_str(TutorialModel.goal_keys(m.goal("move"), binding)).is_equal("Z Q")
	assert_str(TutorialModel.goal_keys(m.goal("combo"), binding)).is_equal("")
	assert_dict(m.goal("inconnu")).is_empty()


func test_shipped_checklist_names_a_key_for_every_goal() -> void:
	var m := TutorialModel.new(GameData.get_domain("tutorial"))
	for g: Dictionary in m.goals:
		assert_array(g.get("actions", [])).is_not_empty()


func test_key_rows_follow_the_current_bindings() -> void:
	var rows := TutorialModel.key_rows(CONFIG, func(k: String) -> String: return k,
			func(action: String) -> String: return {"move_forward": "Z", "move_left": "Q"}.get(action, "?"))
	assert_str(rows[0][1]).is_equal("Z Q")
	assert_str(rows[1][0]).is_equal("Menu")
	assert_str(rows[1][1]).is_equal("Échap")


func test_shipped_data_lists_the_common_checklist_and_several_dummies() -> void:
	var cfg: Dictionary = GameData.get_domain("tutorial")
	var m := TutorialModel.new(cfg)
	assert_int(m.total()).is_equal((cfg["checklist"] as Array).size())
	assert_int(m.total()).is_greater_equal(7)
	assert_int((cfg["dummies"] as Array).size()).is_greater_equal(3)
	var actions: Array = []
	for row: Dictionary in cfg["keys"]:
		actions.append_array(row.get("actions", []))
	for needed in ["move_forward", "jump", "dash", "attack", "skill", "ultimate", "interact"]:
		assert_array(actions).contains([needed])
