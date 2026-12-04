extends GdUnitTestSuite
## Audit du 2026-12-04, point 12 (GDD Gestion de partie, abandon ; ADR-0015 sans migration d'hôte) : l'avertissement
## d'« Abandonner » dit la vérité. L'hôte d'une coop en ligne qui abandonne termine la partie de tous : le texte
## « vos alliés continuent sans vous » était faux pour lui.

const PauseMenu := preload("res://src/ui/pause_menu.gd")


func test_solo_warns_of_a_defeat() -> void:
	assert_str(PauseMenu.abandon_warning_key(true, false)).is_equal("pause.abandon_warning")


func test_coop_guest_or_local_warns_that_allies_continue() -> void:
	assert_str(PauseMenu.abandon_warning_key(false, false)).is_equal("pause.abandon_warning_coop")


func test_online_host_warns_that_the_match_ends_for_everyone() -> void:
	assert_str(PauseMenu.abandon_warning_key(false, true)).is_equal("pause.abandon_warning_host")


func test_every_warning_key_is_translated() -> void:
	for key: String in ["pause.abandon_warning", "pause.abandon_warning_coop", "pause.abandon_warning_host"]:
		assert_str(TranslationServer.translate(key)).override_failure_message(key).is_not_equal(key)
