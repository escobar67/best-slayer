extends GdUnitTestSuite
## Couvre : GDD Profil & sauvegarde (Visual/Audio Requirements) — icône 1 s après une écriture réussie, message
## non technique sur save_failed / load_notice, messages enchaînés.
## Story : production/epics/profil-et-sauvegarde/story-004-settings-et-icone-de-sauvegarde.md

const Model := preload("res://src/ui/save_indicator_model.gd")

var m: RefCounted


func before_test() -> void:
	m = Model.new()
	m.call("configure", {"save_icon_seconds": 1.0, "save_notice_seconds": 5.0, "save_fade_seconds": 0.25})


func test_icon_shows_one_second_after_save() -> void:
	assert_bool(bool(m.call("icon_visible"))).is_false()
	m.call("on_saved", "match_won")
	m.call("tick", 0.5)
	assert_bool(bool(m.call("icon_visible"))).is_true()
	assert_float(float(m.call("icon_alpha"))).is_equal(1.0)
	m.call("tick", 0.4)
	assert_float(float(m.call("icon_alpha"))).is_less(1.0)
	m.call("tick", 0.2)
	assert_bool(bool(m.call("icon_visible"))).is_false()


func test_failed_save_shows_plain_message() -> void:
	m.call("on_failed", "Impossible d'écrire la sauvegarde")
	var text := str(m.call("message"))
	assert_str(text).contains("n'a pas pu être écrite")
	assert_str(text).contains("intacte")
	assert_str(text).not_contains("FileAccess")


func test_notices_are_queued_in_order() -> void:
	m.call("on_notice", "A")
	m.call("on_notice", "B")
	assert_str(str(m.call("message"))).is_equal("A")
	m.call("tick", 5.1)
	assert_str(str(m.call("message"))).is_equal("B")
	m.call("tick", 5.1)
	assert_str(str(m.call("message"))).is_empty()


func test_same_notice_twice_in_a_row_is_shown_once() -> void:
	m.call("on_notice", "A")
	m.call("on_notice", "A")
	m.call("tick", 5.1)
	assert_str(str(m.call("message"))).is_empty()
