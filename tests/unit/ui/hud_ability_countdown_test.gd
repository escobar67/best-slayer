extends GdUnitTestSuite
## Audit du 2026-12-04, point 39 : recharges chiffrées (secondes entières au-delà d'1 s, rien en dessous),
## pourcentage d'ultime pendant la charge, halo net et pas de chiffre quand il est plein.

const M := preload("res://src/ui/combat_hud_model.gd")
const Icon := preload("res://src/ui/hud_ability_icon.gd")
const GameData_ := preload("res://src/core/game_data.gd")


func _fr(key: String) -> String:
	return "%d %%" if key == "hud.ult_percent" else key


func _cfg() -> Dictionary:
	return GameData_.get_domain("hud").get("ability_icon", {})


func test_cooldown_text_rounds_up_whole_seconds_above_one_second() -> void:
	var min_s := float(_cfg().get("seconds_min_s", -1.0))
	assert_float(min_s).is_equal(1.0)
	assert_str(M.cooldown_text(3.2, min_s)).is_equal("4")
	assert_str(M.cooldown_text(1.4, min_s)).is_equal("2")


func test_cooldown_text_is_empty_under_one_second_and_when_ready() -> void:
	assert_str(M.cooldown_text(0.6, 1.0)).is_empty()
	assert_str(M.cooldown_text(1.0, 1.0)).is_empty()
	assert_str(M.cooldown_text(0.0, 1.0)).is_empty()


func test_ult_percent_while_charging_and_empty_when_full() -> void:
	assert_str(M.ult_percent_text(0.734, _fr)).is_equal("73 %")
	assert_str(M.ult_percent_text(0.0, _fr)).is_equal("0 %")
	# 99,6 % ne s'affiche pas « 100 % » tant que l'ultime n'est pas prêt
	assert_str(M.ult_percent_text(0.996, _fr)).is_equal("99 %")
	assert_str(M.ult_percent_text(1.0, _fr)).is_empty()


func test_icon_count_label_is_at_least_16_px_and_shows_text() -> void:
	var icon: Control = auto_free(Icon.new())
	add_child(icon)
	await await_idle_frame()
	icon.call("set_count", "4", int(_cfg().get("seconds_px", 0)))
	var label := icon.get("_count_label") as Label
	assert_object(label).is_not_null()
	assert_str(label.text).is_equal("4")
	assert_int(label.get_theme_font_size("font_size")).is_greater_equal(16)
	icon.call("set_count", "", 18)
	assert_str(label.text).is_empty()


func test_full_ult_has_a_steady_halo_flag() -> void:
	var icon: Control = auto_free(Icon.new())
	add_child(icon)
	await await_idle_frame()
	icon.set("glow", true)
	assert_bool(bool(icon.call("has_full_halo"))).is_true()
	icon.set("glow", false)
	assert_bool(bool(icon.call("has_full_halo"))).is_false()
