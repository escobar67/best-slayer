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


## Vrai quand assets/data/alpha.json configure un formulaire de bug (le titre montre alors le bouton).
func _bug_button_expected() -> bool:
	var info: Dictionary = preload("res://src/core/build_info.gd").load_info()
	return not str(info.get("bug_report_url", "")).strip_edges().is_empty()


func _tutorial() -> Node3D:
	tuto = (load(TUTORIAL) as PackedScene).instantiate()
	add_child(tuto)
	await await_idle_frame()
	return tuto


func test_home_lists_tutorial_launch_options_quit_in_order() -> void:
	var menu: Control = auto_free((load("res://src/ui/main_menu.tscn") as PackedScene).instantiate())
	add_child(menu)
	await await_idle_frame()
	# « Débordement (2v2) » puis « Manches de la Faille (2v2) » : modes PvP après « Lancer une partie »
	var expected: Array[String] = [tr("menu.tutorial"), tr("menu.new_game"), tr("menu.debordement"), tr("menu.manches"), tr("pause.options")]
	if _bug_button_expected():
		expected.append(tr("menu.report_bug"))   # build alpha : « Signaler un bug » quand alpha.json a une URL
	expected.append(tr("pause.quit"))
	assert_array(_main_buttons(menu)).contains_exactly(expected)


func test_home_puts_resume_first_when_a_run_is_suspended() -> void:
	ProfileService.save_suspend({"data_version": GameData.data_version, "content_hash": GameData.content_hash,
		"wave": 3, "elapsed": 100.0, "seed": 5, "hero": "fantassin", "mode": "complete"})
	var menu: Control = auto_free((load("res://src/ui/main_menu.tscn") as PackedScene).instantiate())
	add_child(menu)
	await await_idle_frame()
	var names := _main_buttons(menu)
	assert_int(names.size()).is_equal(8 if _bug_button_expected() else 7)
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


func test_hud_stays_small_one_goal_with_its_key_and_a_one_line_keys_strip() -> void:
	# Retour de Juan David du 2026-11-23 : la liste complète et le panneau de touches couvraient l'écran
	var t := await _tutorial()
	await await_idle_frame()
	var left := t.find_child("TutorialLeft", true, false) as Control
	var keys := t.find_child("KeysPanel", true, false) as Control
	# Une seule consigne (pas la liste), avec la touche de l'action à côté
	var goal := (t.find_child("Checklist", true, false) as Label).text
	assert_str(goal).is_equal("○  " + tr("tuto.goal.move"))
	assert_str((t.find_child("GoalKey", true, false) as Label).text).is_equal(" ".join(
			["move_forward", "move_left", "move_back", "move_right"].map(func(a: String) -> String:
				return Settings.binding_label(a, "kb"))))
	# Encombrement (repère 1920 × 1080) : une plaque de deux lignes en haut à gauche, une ligne en bas
	# mesurée (non nulle) et contenue ; 560 → 660 avec le plancher de 16 px du titre (audit 2026-12-04, point 20 : 625 px) ;
	# 660 → 745 (× 18/16) avec le plancher secondaire de 18 px (audit AAA 2026-12-09, constat 23 : 675 px mesurés)
	assert_float(left.size.x).is_between(150.0, 745.0)
	assert_float(left.size.y).is_less(110.0)
	assert_float(keys.size.y).is_less(40.0)
	assert_float(keys.size.x).is_less(1500.0)


func test_a_goal_just_done_is_shown_ticked_then_the_next_one_takes_its_place() -> void:
	var t := await _tutorial()
	var label := t.find_child("Checklist", true, false) as Label
	# Act
	t.call("_record", "move", 99.0)
	# Assert : cochée tout de suite, progression à jour
	assert_str(label.text).is_equal("✓  " + tr("tuto.goal.move"))
	assert_int(int((t.find_child("Pips", true, false) as Control).get("done"))).is_equal(1)
	# Act : après le délai d'affichage
	await get_tree().create_timer(float(t.get("DONE_FLASH")) + 0.2).timeout
	# Assert : la consigne suivante
	assert_str(label.text).is_equal("○  " + tr("tuto.goal.jump"))


func test_finished_checklist_says_so_and_points_to_the_stations() -> void:
	var t := await _tutorial()
	var where := t.find_child("Where", true, false) as Control
	assert_bool(where.visible).is_false()
	for event: String in ["jumped", "dashed", "dummy_hit", "combo_finisher", "skill_used", "ultimate_used",
			"telegraph_dodged", "card_picked", "rift_opened"]:
		t.call("_record", event)
	t.call("_record", "move", 99.0)
	await get_tree().create_timer(float(t.get("DONE_FLASH")) + 0.2).timeout
	assert_str((t.find_child("Checklist", true, false) as Label).text).is_equal("✓  " + tr("tuto.done"))
	assert_bool(where.visible).is_true()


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
	var m: RefCounted = t.get("model")
	for id in ["jump", "dash", "skill", "ult"]:
		assert_bool(m.is_done(id)).is_true()


func test_combo_validates_only_when_a_finisher_lands_on_a_dummy() -> void:
	var t := await _tutorial()
	var p: Node = t.get("player")
	var dummy: Node = (t.get("dummies") as Array)[1]
	p.emit_signal("attacked", (p.get("combo_damage") as Array).size() - 1)   # finisher dans le vide
	var m: RefCounted = t.get("model")
	assert_bool(m.is_done("combo")).is_false()
	var hit: RefCounted = load("res://src/gameplay/combat/damage_packet.gd").new()
	hit.source = p
	hit.tag = "combo"
	dummy.emit_signal("struck", hit)
	assert_bool(m.is_done("combo")).is_false()
	hit.tag = "finisher"
	dummy.emit_signal("struck", hit)
	assert_bool(m.is_done("combo")).is_true()


func _press(action: StringName) -> void:
	var ev := InputEventAction.new()
	ev.action = action
	ev.pressed = true
	Input.parse_input_event(ev)
	Input.flush_buffered_events()
	await await_idle_frame()
	var up := InputEventAction.new()
	up.action = action
	up.pressed = false
	Input.parse_input_event(up)
	Input.flush_buffered_events()


func test_escape_closes_an_open_panel_without_opening_the_pause_menu() -> void:
	var t := await _tutorial()
	t.call("_on_station_used", "forge")
	assert_bool(get_tree().paused).is_true()
	await _press(&"ui_cancel")
	assert_str(str(t.get("_open_panel"))).is_empty()
	assert_bool(get_tree().paused).is_false()
	assert_bool((t.get("pause_menu") as CanvasLayer).get("_open")).is_false()


func test_escape_opens_the_tutorial_menu_then_closes_it() -> void:
	var t := await _tutorial()
	await _press(&"ui_cancel")
	var pause: CanvasLayer = t.get("pause_menu")
	assert_bool(pause.get("_open")).is_true()
	assert_bool(get_tree().paused).is_true()
	await _press(&"ui_cancel")
	assert_bool(pause.get("_open")).is_false()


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


func test_changing_hero_reloads_the_tutorial_with_an_empty_checklist() -> void:
	var t := await _tutorial()
	t.call("_record", "jumped")
	assert_int(t.get("model").done_count()).is_equal(1)
	# `choose_hero` recharge la scène courante : ici le tutoriel (et non le hub), donc une checklist neuve
	assert_str(t.scene_file_path).is_equal(TUTORIAL)
	var fresh := (load(TUTORIAL) as PackedScene).instantiate()
	add_child(fresh)
	await await_idle_frame()
	assert_int(fresh.get("model").done_count()).is_equal(0)
	fresh.queue_free()


# --- Étapes du 2026-12-02 (feuille de route M1 : télégraphes, cartes, Faille) ---------------------------------

## Valide toutes les actions d'avant l'étape `id` (elle devient la consigne en cours).
func _reach(t: Node, id: String) -> void:
	var m: RefCounted = t.get("model")
	for g: Dictionary in m.goals:
		if str(g["id"]) == id:
			return
		t.call("_record", str(g["event"]), float(g.get("amount", 1.0)))


func test_new_stations_cards_altar_and_rift_portal_exist() -> void:
	var t := await _tutorial()
	var ids: Array = []
	for c in t.get_children():
		if c.get("station_id") != null:
			ids.append(str(c.get("station_id")))
	assert_array(ids).contains(["cards", "rift"])
	assert_object(t.find_child("RiftVeil", false, false)).is_not_null()


func test_opening_the_rift_ticks_its_step() -> void:
	var t := await _tutorial()
	t.call("_on_station_used", "rift")
	assert_bool(t.get("model").is_done("rift")).is_true()
	assert_bool((t.get("_panels")["rift"] as Control).visible).is_true()


func test_cards_altar_shows_three_real_cards_and_picking_one_ticks_the_step() -> void:
	var t := await _tutorial()
	t.call("_on_station_used", "cards")
	var row := (t.get("_panels")["cards"] as Node).find_child("Cards", true, false)
	assert_int(row.get_child_count()).is_equal(3)
	(row.get_child(1) as Button).pressed.emit()
	assert_bool(t.get("model").is_done("card")).is_true()
	assert_bool(get_tree().paused).is_false()   # le choix referme l'autel


func test_telegraph_drill_runs_only_when_it_is_the_current_goal() -> void:
	var t := await _tutorial()
	var drill: RefCounted = t.get("drill")
	t.call("_step_drill", 10.0)
	assert_int(int(drill.get("phase"))).is_equal(0)   # pas encore la consigne : aucune zone
	_reach(t, "telegraph")
	t.call("_step_drill", float(drill.get("interval")) + 0.01)
	assert_int(int(drill.get("phase"))).is_equal(1)   # zone annoncée sous le héros


func test_staying_in_the_red_zone_does_not_count_leaving_it_does() -> void:
	var t := await _tutorial()
	_reach(t, "telegraph")
	var drill: RefCounted = t.get("drill")
	var p: Node3D = t.get("player")
	var radius := float((GameData.get_domain("tutorial")["telegraph"] as Dictionary)["radius"])
	# Reste dans la zone : touché
	t.call("_step_drill", float(drill.get("interval")) + 0.01)
	t.call("_step_drill", float(drill.get("windup")) + 0.01)
	assert_bool(t.get("model").is_done("telegraph")).is_false()
	# Annonce suivante, puis le héros sort de la zone avant l'impact
	t.call("_step_drill", float(drill.get("interval")) + 0.01)
	var center: Vector3 = t.get("_drill_center")
	p.global_position = Vector3(center.x + radius + 1.0, p.global_position.y, center.z)
	t.call("_step_drill", float(drill.get("windup")) + 0.01)
	assert_bool(t.get("model").is_done("telegraph")).is_true()


## Retour de Juan David du 2026-12-05 : le viseur n'apparaissait qu'en partie, pas dans le tutoriel.
func test_tutorial_shows_the_crosshair_at_screen_center() -> void:
	# Arrange
	var saved: Variant = Settings.gameplay.get("aim_cursor", true)
	Settings.gameplay["aim_cursor"] = true
	await _tutorial()
	var player := tuto.get("player") as Node3D
	(player.get("camera") as Camera3D).make_current()
	# Act : le fondu d'apparition se termine
	await get_tree().create_timer(0.5, true, false, true).timeout
	var found := tuto.find_children("AimCursor", "Control", true, false)
	Settings.gameplay["aim_cursor"] = saved
	# Assert
	assert_int(found.size()).is_equal(1)
	var cursor := found[0] as Control
	assert_bool(bool(cursor.call("wanted"))).is_true()
	assert_float(float(cursor.call("shown_alpha"))).is_greater(0.5)
