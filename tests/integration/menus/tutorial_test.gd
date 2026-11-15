extends GdUnitTestSuite
## Couvre : tâche de nuit du 2026-11-15, mission 2 — accueil (Tutoriel, Lancer une partie, Options, Quitter ;
## Reprendre en tête), tutoriel (mannequins, touches, checklist, « Échap : menu », menu Échap sans abandon).

const GameData := preload("res://src/core/game_data.gd")
const TUTORIAL := "res://src/levels/tutorial/tutorial.tscn"

var tuto: Node3D


func after_test() -> void:
	get_tree().paused = false
	if ProfileService.has_suspend():
		ProfileService.take_suspend(-1, "")
	if tuto != null and is_instance_valid(tuto):
		tuto.queue_free()
	await get_tree().process_frame


func _main_buttons(menu: Node) -> Array[String]:
	var out: Array[String] = []
	for c in (menu.get("_main_box") as Control).get_children():
		if c is Button:
			out.append((c as Button).text)
	return out


func _tutorial() -> Node3D:
	tuto = (load(TUTORIAL) as PackedScene).instantiate()
	add_child(tuto)
	await await_idle_frame()
	return tuto


func test_home_lists_tutorial_launch_options_quit_in_order() -> void:
	var menu: Control = auto_free((load("res://src/ui/main_menu.tscn") as PackedScene).instantiate())
	add_child(menu)
	await await_idle_frame()
	assert_array(_main_buttons(menu)).contains_exactly([tr("menu.tutorial"), tr("menu.new_game"), tr("pause.options"),
		tr("pause.quit")])


func test_home_puts_resume_first_when_a_run_is_suspended() -> void:
	ProfileService.save_suspend({"data_version": GameData.data_version, "content_hash": GameData.content_hash,
		"wave": 3, "elapsed": 100.0, "seed": 5, "hero": "fantassin", "mode": "complete"})
	var menu: Control = auto_free((load("res://src/ui/main_menu.tscn") as PackedScene).instantiate())
	add_child(menu)
	await await_idle_frame()
	var names := _main_buttons(menu)
	assert_int(names.size()).is_equal(5)
	assert_str(names[0]).contains("vague 3")
	assert_str(names[1]).is_equal(tr("menu.tutorial"))


func test_tutorial_has_several_dummies_keys_and_the_menu_hint() -> void:
	var t := await _tutorial()
	assert_int((t.get("dummies") as Array).size()).is_greater_equal(3)
	var hint := t.find_child("MenuHint", true, false) as Control
	assert_object(hint).is_not_null()
	assert_str((hint.get_child(0) as Label).text).is_equal("Échap : menu")
	assert_object(t.find_child("KeysPanel", true, false)).is_not_null()
	assert_str((t.find_child("Checklist", true, false) as Label).text).contains("○")


func test_hitting_a_dummy_ticks_the_checklist() -> void:
	var t := await _tutorial()
	var dummy: Node = (t.get("dummies") as Array)[0]
	var packet: RefCounted = load("res://src/gameplay/combat/damage_packet.gd").new()
	packet.source = t.get("player")
	dummy.emit_signal("struck", packet)
	assert_bool(t.get("model").is_done("hit")).is_true()
	assert_str((t.find_child("Checklist", true, false) as Label).text).contains("✓  " + tr("tuto.goal.hit"))


func test_hero_signals_tick_jump_dash_skill_and_ult() -> void:
	var t := await _tutorial()
	var p: Node = t.get("player")
	p.emit_signal("jumped")
	p.emit_signal("dashed", Vector3.FORWARD)
	p.emit_signal("skill_used")
	p.emit_signal("ultimate_used")
	p.emit_signal("attacked", 0)   # premier coup : pas encore le combo
	var m: RefCounted = t.get("model")
	for id in ["jump", "dash", "skill", "ult"]:
		assert_bool(m.is_done(id)).is_true()
	assert_bool(m.is_done("combo")).is_false()
	p.emit_signal("attacked", (p.get("combo_damage") as Array).size() - 1)
	assert_bool(m.is_done("combo")).is_true()


func test_escape_menu_in_tutorial_offers_home_but_no_abandon() -> void:
	var t := await _tutorial()
	var pause: CanvasLayer = t.get("pause_menu")
	pause.call("open")
	assert_bool(get_tree().paused).is_true()
	var visible: Array[String] = []
	for b: Node in pause.find_children("*", "Button", true, false):
		if (b as Button).is_visible_in_tree():
			visible.append((b as Button).text)
	assert_array(visible).contains([tr("pause.resume"), tr("pause.back_home"), tr("pause.options")])
	assert_array(visible).not_contains([tr("pause.abandon"), tr("pause.back_to_hub")])
	pause.call("close")
	assert_bool(get_tree().paused).is_false()


func test_back_home_asks_for_confirmation() -> void:
	var t := await _tutorial()
	var pause: CanvasLayer = t.get("pause_menu")
	pause.call("open")
	(pause.get("_home_button") as Button).pressed.emit()
	var dialogs := pause.find_children("*", "Control", true, false).filter(func(c: Node) -> bool:
		return c.has_signal("confirmed"))
	assert_int(dialogs.size()).is_equal(1)
	pause.call("close")
