extends GdUnitTestSuite
## Couvre : GDD Monnaies & matériaux (n° 20) « UI Requirements » — barre compacte et détail de la fiche Tab.
## Story : production/epics/monnaies-et-materiaux/story-004-hud-et-profil.md

const WalletModel := preload("res://src/ui/wallet_model.gd")
const GameData := preload("res://src/core/game_data.gd")

const CONFIG := {
	"order": ["gold", "ferrite", "rift_dust"],
	"hud_always": ["gold"],
	"resources": {
		"gold": {"label": "Or", "color": "#ffc94d", "cap": 100, "icon": "res_or", "usage": "Boutiques", "rare": false},
		"ferrite": {"label": "Ferrite", "color": "#9fb4c8", "cap": 5, "usage": "Forge", "rare": false},
		"rift_dust": {"label": "Poussière", "color": "#a45cff", "cap": 5, "usage": "Pactes", "rare": true},
	},
}


func test_rows_follow_the_data_order_with_amount_cap_and_usage() -> void:
	var rows := WalletModel.rows(CONFIG, {"gold": 40, "rift_dust": 5})
	assert_array(rows.map(func(r: Dictionary) -> String: return r["id"])).is_equal(["gold", "ferrite", "rift_dust"])
	assert_int(rows[0]["amount"]).is_equal(40)
	assert_int(rows[0]["cap"]).is_equal(100)
	assert_str(rows[0]["usage"]).is_equal("Boutiques")
	assert_bool(rows[0]["at_cap"]).is_false()
	assert_bool(rows[2]["at_cap"]).is_true()
	assert_bool(rows[2]["rare"]).is_true()


func test_compact_bar_shows_held_resources_and_the_always_listed_ones() -> void:
	var rows := WalletModel.rows(CONFIG, {"gold": 0, "ferrite": 0, "rift_dust": 1})
	assert_bool(rows[0]["compact"]).is_true()
	assert_bool(rows[1]["compact"]).is_false()
	assert_bool(rows[2]["compact"]).is_true()


func test_rare_gains_lists_only_rare_resources_actually_gained() -> void:
	assert_array(WalletModel.rare_gains(CONFIG, {"gold": 13, "rift_dust": 1})).is_equal(["rift_dust"])
	assert_array(WalletModel.rare_gains(CONFIG, {"gold": 13, "rift_dust": 0})).is_empty()


func test_shipped_feedback_sounds_exist_in_audio_data() -> void:
	var fx: Dictionary = GameData.get_domain("currencies")["feedback"]
	var events: Dictionary = GameData.get_domain("audio")["events"]
	for key: String in ["sound_gold", "sound_material", "sound_rare"]:
		assert_bool(events.has(str(fx[key]))).is_true()
