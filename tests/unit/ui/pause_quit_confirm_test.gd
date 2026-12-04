extends GdUnitTestSuite
## Audit du 2026-12-04, point 54 (GDD Menus & hub R7, CA-06) : « Quitter » en partie fermait le jeu sans confirmation,
## en pleine vague. Il ouvre maintenant une boîte de confirmation ; seule la confirmation ferme le jeu, l'annulation
## rend le focus au bouton Quitter. La sortie est injectée (`quit_fn`) pour ne jamais fermer le jeu de test.

const PauseMenu := preload("res://src/ui/pause_menu.gd")
const ConfirmDialog := preload("res://src/ui/confirm_dialog.gd")

var pause: CanvasLayer
var quits := 0


func before_test() -> void:
	quits = 0
	pause = auto_free(PauseMenu.new())
	add_child(pause)
	await get_tree().process_frame


func after_test() -> void:
	if is_instance_valid(pause) and bool(pause.get("_open")):
		pause.close()
	get_tree().paused = false


func _dialog() -> Control:
	for n: Node in pause.find_children("*", "Control", true, false):
		if n.get_script() == ConfirmDialog and not n.is_queued_for_deletion():
			return n as Control
	return null


func _quit_button() -> Button:
	for b: Node in pause.find_children("*", "Button", true, false):
		if (b as Button).text == tr("pause.quit"):
			return b as Button
	return null


## Ouvre le menu et appuie sur Quitter ; faux si la sortie n'est pas injectable (on ne ferme pas le jeu de test).
func _press_quit() -> bool:
	if not ("quit_fn" in pause):
		return false
	pause.set("quit_fn", func() -> void: quits += 1)
	pause.open()
	_quit_button().pressed.emit()
	return true


func test_quit_in_match_asks_confirmation_instead_of_quitting() -> void:
	assert_bool(_press_quit()).override_failure_message("sortie non injectable : Quitter ferme le jeu directement").is_true()
	assert_int(quits).is_equal(0)
	assert_object(_dialog()).is_not_null()


func test_confirm_quits() -> void:
	if not _press_quit():
		fail("sortie non injectable")
		return
	_dialog().emit_signal("confirmed")
	assert_int(quits).is_equal(1)


func test_cancel_keeps_the_game_and_refocuses_quit() -> void:
	if not _press_quit():
		fail("sortie non injectable")
		return
	_dialog().call("_cancel")
	await get_tree().process_frame
	assert_int(quits).is_equal(0)
	assert_object(pause.get_viewport().gui_get_focus_owner()).is_same(_quit_button())


func test_warning_keys_by_role() -> void:
	if not pause.has_method("quit_warning_key"):
		fail("pas de texte d'avertissement propre à Quitter")
		return
	assert_str(pause.call("quit_warning_key", true, false)).is_equal("pause.quit_warning")
	assert_str(pause.call("quit_warning_key", false, false)).is_equal("pause.quit_warning_coop")
	assert_str(pause.call("quit_warning_key", false, true)).is_equal("pause.quit_warning_host")
	for key: String in ["pause.quit_warning", "pause.quit_warning_coop", "pause.quit_warning_host", "pause.quit_yes"]:
		assert_str(TranslationServer.translate(key)).override_failure_message(key).is_not_equal(key)
