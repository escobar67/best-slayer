extends GdUnitTestSuite
## Audit du 2026-12-04, point 67 : sans le décor détaillé (profil « AAA » vide), le Radôme ignorait les cases SSAO et
## lueur des options vidéo. Elles doivent couper / remettre l'effet dans l'environnement, avec ou sans profil « AAA ».

const RadomeLook := preload("res://src/levels/radome/radome_look.gd")


func _look_with_env(look_profile: Dictionary) -> Node:
	var look: Node = auto_free(RadomeLook.new())
	var we: WorldEnvironment = auto_free(WorldEnvironment.new())
	we.environment = RadomeLook.day_environment(not look_profile.is_empty())
	look.set("_we", we)
	look.set("_look", look_profile)
	return look


func _env(look: Node) -> Environment:
	return (look.get("_we") as WorldEnvironment).environment


func test_options_off_cut_ssao_and_glow_without_detailed_decor() -> void:
	var look := _look_with_env({})
	look.call("apply_quality", {"ssao": false, "glow": false, "fx_quality": 2})
	assert_bool(_env(look).ssao_enabled).is_false()
	assert_bool(_env(look).glow_enabled).is_false()


func test_options_on_restore_ssao_and_glow_without_detailed_decor() -> void:
	var look := _look_with_env({})
	look.call("apply_quality", {"ssao": false, "glow": false, "fx_quality": 2})
	look.call("apply_quality", {"ssao": true, "glow": true, "fx_quality": 2})
	assert_bool(_env(look).ssao_enabled).is_true()
	assert_bool(_env(look).glow_enabled).is_true()


func test_low_quality_cuts_ssao_but_keeps_glow_without_detailed_decor() -> void:
	var look := _look_with_env({})
	look.call("apply_quality", {"ssao": true, "glow": true, "fx_quality": 0})
	assert_bool(_env(look).ssao_enabled).is_false()
	assert_bool(_env(look).glow_enabled).is_true()


func test_options_follow_with_detailed_decor() -> void:
	var look := _look_with_env({"glow_intensity": 0.35})
	look.call("apply_quality", {"ssao": false, "glow": false, "fx_quality": 2})
	assert_bool(_env(look).ssao_enabled).is_false()
	assert_bool(_env(look).glow_enabled).is_false()
	look.call("apply_quality", {"ssao": true, "glow": true, "fx_quality": 2})
	assert_bool(_env(look).ssao_enabled).is_true()
	assert_bool(_env(look).glow_enabled).is_true()
