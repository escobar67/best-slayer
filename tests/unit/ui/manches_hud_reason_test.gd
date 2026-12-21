extends GdUnitTestSuite
## Motif d'une fin de manche (analyse complète du 2026-12-21, HUD P2) : le sous-titre dépend du point de vue, une
## manche perdue ne dit jamais « Équipe adverse éliminée ».

const Hud := preload("res://src/ui/manches_hud.gd")


func test_lost_round_uses_the_lost_key() -> void:
	assert_str(Hud.reason_key("elimination", "bleu", "rouge")).is_equal("manches.reason.elimination.lost")


func test_won_round_uses_the_won_key() -> void:
	assert_str(Hud.reason_key("braise", "rouge", "rouge")).is_equal("manches.reason.braise.won")


func test_draw_keeps_the_neutral_key() -> void:
	assert_str(Hud.reason_key("timeout", "", "rouge")).is_equal("manches.reason.timeout")


func test_every_viewpoint_key_is_translated() -> void:
	TranslationServer.set_locale("fr")
	for reason in ["elimination", "braise", "timeout", "wipe"]:
		for side in ["won", "lost"]:
			var key := "manches.reason.%s.%s" % [reason, side]
			assert_str(tr(key)).is_not_equal(key)
