extends GdUnitTestSuite
## Couvre : GDD Profil & sauvegarde R14, CA-12 — une clé de volume invalide reprend sa valeur par défaut,
## sans abîmer les autres réglages ni les touches remappées.
## Story : production/epics/profil-et-sauvegarde/story-004-settings-et-icone-de-sauvegarde.md
## Chaque test écrit dans son propre dossier user://test_settings_<uuid>/ (d'autres suites tournent en parallèle).

const ServiceScript := preload("res://src/core/settings_service.gd")
const Model := preload("res://src/core/settings_model.gd")

var _dir := ""


func before_test() -> void:
	_dir = "user://test_settings_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))


func after_test() -> void:
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func _write_cfg(master_value: Variant) -> String:
	var bindings := Model.default_bindings()
	Model.assign(bindings, "dash", {"t": "key", "c": KEY_G})   # touche remappée par le joueur
	var cfg := ConfigFile.new()
	cfg.set_value("input", "bindings", bindings)
	cfg.set_value("audio", "master", master_value)
	cfg.set_value("audio", "music", 0.5)
	var p := _dir.path_join("settings.cfg")
	cfg.save(p)
	return p


func test_text_volume_falls_back_to_default() -> void:
	# Arrange
	var p := _write_cfg("abc")
	var svc: Node = auto_free(ServiceScript.new())
	# Act
	svc.call("load_settings", p)
	# Assert — valeur par défaut, pas 0 (bus coupé)
	var audio: Dictionary = svc.get("audio")
	assert_float(float(audio["master"])).is_equal(float(Model.AUDIO_DEFAULTS["master"]))


func test_nan_volume_falls_back_to_default() -> void:
	var p := _write_cfg(NAN)
	var svc: Node = auto_free(ServiceScript.new())
	svc.call("load_settings", p)
	assert_float(float((svc.get("audio") as Dictionary)["master"])).is_equal(float(Model.AUDIO_DEFAULTS["master"]))


func test_invalid_volume_keeps_other_volumes_and_rebinds() -> void:
	var p := _write_cfg("abc")
	var svc: Node = auto_free(ServiceScript.new())
	svc.call("load_settings", p)
	assert_float(float((svc.get("audio") as Dictionary)["music"])).is_equal(0.5)
	var dash: Dictionary = (svc.get("bindings") as Dictionary)["dash"]
	assert_int(int(dash["kb"]["c"])).is_equal(KEY_G)


func test_out_of_range_volume_is_clamped() -> void:
	# Valeur numérique hors bornes : bornée (comportement existant conservé)
	var p := _write_cfg(3.0)
	var svc: Node = auto_free(ServiceScript.new())
	svc.call("load_settings", p)
	assert_float(float((svc.get("audio") as Dictionary)["master"])).is_equal(1.0)


## 2026-11-12 : un ancien fichier qui garde l'ancien champ de vision par défaut (75°) passe au nouveau (80°) ;
## un choix différent du joueur est conservé ; un fichier déjà à la version 2 n'est pas touché.
func test_old_default_fov_is_migrated_but_a_player_choice_is_kept() -> void:
	var p := _dir.path_join("settings.cfg")
	for case: Array in [[75.0, 1, 80.0], [92.0, 1, 92.0], [75.0, 2, 75.0]]:
		var cfg := ConfigFile.new()
		cfg.set_value("video", "fov", case[0])
		if int(case[1]) >= 2:
			cfg.set_value("meta", "version", case[1])
		cfg.save(p)
		var svc: Node = auto_free(ServiceScript.new())
		svc.call("load_settings", p)
		assert_float(float((svc.get("video") as Dictionary)["fov"])).is_equal(float(case[2]))


func test_interface_scale_defaults_to_a_readable_size_on_the_1080p_base() -> void:
	assert_float(float(Model.GAMEPLAY_DEFAULTS["ui_scale"])).is_equal(1.25)
	assert_int(int(ProjectSettings.get_setting("display/window/size/viewport_width"))).is_equal(1920)
	assert_int(int(ProjectSettings.get_setting("display/window/size/viewport_height"))).is_equal(1080)
