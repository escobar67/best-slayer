extends GdUnitTestSuite
## Session réseau et changements de scène (`NetSession.scene_change_action`, « Rejouer ensemble », retour du premier
## test entre amis du 2026-11-22) : après une partie finie, l'accueil garde la session (son salon s'y rouvre), toute
## autre scène la ferme ; pendant une partie, quitter l'arène la ferme.

const NetSession := preload("res://src/net/net_session.gd")
const HUB := "res://src/levels/hub/hub.tscn"


func test_after_a_finished_match_home_keeps_the_session_and_other_scenes_close_it() -> void:
	assert_str(NetSession.scene_change_action(true, false, NetSession.MENU)).is_equal("lobby")
	assert_str(NetSession.scene_change_action(true, false, HUB)).is_equal("leave")
	assert_str(NetSession.scene_change_action(true, false, "")).is_equal("leave")
	assert_str(NetSession.scene_change_action(true, false, NetSession.ARENA)).is_empty()   # l'écran de fin, encore


func test_during_a_match_leaving_the_arena_closes_the_session() -> void:
	assert_str(NetSession.scene_change_action(false, true, NetSession.MENU)).is_equal("leave")
	assert_str(NetSession.scene_change_action(false, true, HUB)).is_equal("leave")
	assert_str(NetSession.scene_change_action(false, true, NetSession.ARENA)).is_empty()


func test_without_a_match_scene_changes_do_nothing() -> void:
	assert_str(NetSession.scene_change_action(false, false, NetSession.MENU)).is_empty()
	assert_str(NetSession.scene_change_action(false, false, HUB)).is_empty()


func test_the_match_map_scene_counts_as_the_arena() -> void:
	# Arrange
	var radome := "res://src/levels/radome/radome_arena.tscn"
	# Act / Assert : pendant une partie au Radôme, le Radôme est l'arène ; la Cour ne l'est plus
	assert_str(NetSession.scene_change_action(false, true, radome, radome)).is_empty()
	assert_str(NetSession.scene_change_action(false, true, NetSession.ARENA, radome)).is_equal("leave")
	# Après la partie, `setup` est vidé (arène par défaut) : l'écran de fin du Radôme ne ferme pas la session
	assert_str(NetSession.scene_change_action(true, false, radome)).is_empty()
