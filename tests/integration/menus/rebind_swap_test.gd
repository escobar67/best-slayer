extends GdUnitTestSuite
## Couvre : GDD Menus & hub R9, CA-07 — dash sur Maj, saut sur Espace : remapper dash sur Espace PROPOSE l'échange ;
## accepté, saut passe sur Maj et le réglage est gardé au rechargement de settings.cfg ; refusé, rien ne change.
## Options écrites une seule fois à la fermeture du menu (Profil R4).

const OptionsMenu := preload("res://src/ui/options_menu.gd")
const Model := preload("res://src/core/settings_model.gd")
const ServiceScript := preload("res://src/core/settings_service.gd")

var _dir := ""
var _saved_path := ""
var _saved_bindings := {}
var _layer: CanvasLayer
var _menu: Control


func before_test() -> void:
	_dir = "user://test_rebind_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	_saved_path = Settings.save_path
	_saved_bindings = Settings.bindings.duplicate(true)
	Settings.save_path = _dir.path_join("settings.cfg")
	Settings.bindings = Model.default_bindings()
	Settings.apply_input()
	_layer = auto_free(CanvasLayer.new())
	add_child(_layer)
	_menu = OptionsMenu.new()
	_layer.add_child(_menu)


func after_test() -> void:
	_menu.visible = false
	Settings.hold_writes = false
	Settings.save_path = _saved_path
	Settings.bindings = _saved_bindings
	Settings.apply_input()
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func _kb(action: String) -> int:
	return int(((Settings.bindings[action] as Dictionary).get(Model.SLOT_KB, {}) as Dictionary).get("c", -1))


func test_conflict_proposes_swap_and_accepting_swaps_and_persists() -> void:
	assert_int(_kb("dash")).is_equal(KEY_SHIFT)
	assert_int(_kb("jump")).is_equal(KEY_SPACE)
	var dialog: Control = _menu.call("request_rebind", "dash", {"t": "key", "c": KEY_SPACE})
	assert_object(dialog).is_not_null()
	assert_int(_kb("dash")).is_equal(KEY_SHIFT)   # rien ne change avant la réponse
	(dialog.get("_confirm_button") as Button).pressed.emit()
	assert_int(_kb("dash")).is_equal(KEY_SPACE)
	assert_int(_kb("jump")).is_equal(KEY_SHIFT)
	assert_bool(FileAccess.file_exists(_dir.path_join("settings.cfg"))).is_false()   # menu encore ouvert
	_menu.visible = false   # fermeture du menu → une écriture
	var reloaded: Node = auto_free(ServiceScript.new())
	reloaded.call("load_settings", _dir.path_join("settings.cfg"))
	var b: Dictionary = reloaded.get("bindings")
	assert_int(int(b["jump"][Model.SLOT_KB]["c"])).is_equal(KEY_SHIFT)
	assert_int(int(b["dash"][Model.SLOT_KB]["c"])).is_equal(KEY_SPACE)


func test_refusing_swap_changes_nothing() -> void:
	var dialog: Control = _menu.call("request_rebind", "dash", {"t": "key", "c": KEY_SPACE})
	dialog.call("_cancel")
	assert_int(_kb("dash")).is_equal(KEY_SHIFT)
	assert_int(_kb("jump")).is_equal(KEY_SPACE)


func test_free_key_is_applied_without_dialog() -> void:
	var dialog: Variant = _menu.call("request_rebind", "dash", {"t": "key", "c": KEY_G})
	assert_object(dialog).is_null()
	assert_int(_kb("dash")).is_equal(KEY_G)
