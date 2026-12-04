extends GdUnitTestSuite
## Couvre : audit point 37 — chaque curseur des options affiche sa valeur (« 75 % », « 80° ») et la met à jour en
## direct ; l'option « Mode daltonien » écrit Settings.gameplay["colorblind_mode"].

const OptionsMenu := preload("res://src/ui/options_menu.gd")

var _layer: CanvasLayer
var _menu: Control
var _saved_audio := {}
var _saved_gameplay := {}
var _saved_path := ""
var _dir := ""


func before_test() -> void:
	_dir = "user://test_optvals_%s" % Crypto.new().generate_random_bytes(8).hex_encode()
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_dir))
	_saved_path = Settings.save_path
	Settings.save_path = _dir.path_join("settings.cfg")
	_saved_audio = Settings.audio.duplicate()
	_saved_gameplay = Settings.gameplay.duplicate()
	_layer = auto_free(CanvasLayer.new())
	add_child(_layer)
	_menu = OptionsMenu.new()
	_layer.add_child(_menu)


func after_test() -> void:
	_menu.visible = false
	Settings.hold_writes = false
	Settings.save_path = _saved_path
	for k: String in _saved_audio:
		Settings.set_audio(k, float(_saved_audio[k]))
	Settings.gameplay = _saved_gameplay
	for f in DirAccess.get_files_at(_dir):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir.path_join(f)))
	DirAccess.remove_absolute(ProjectSettings.globalize_path(_dir))


func _sliders() -> Array[HSlider]:
	var out: Array[HSlider] = []
	for n in _menu.find_children("*", "HSlider", true, false):
		out.append(n as HSlider)
	return out


func test_slider_text_formats() -> void:
	assert_str(OptionsMenu.slider_text(0.75)).is_equal("75 %")
	assert_str(OptionsMenu.slider_text(80.0, OptionsMenu.VALUE_DEGREES)).is_equal("80°")
	assert_str(OptionsMenu.slider_text(0.0025, OptionsMenu.VALUE_PERCENT, 0.0025)).is_equal("100 %")


func test_every_slider_shows_its_value() -> void:
	var sliders := _sliders()
	assert_int(sliders.size()).is_greater(10)
	for s in sliders:
		assert_bool(s.has_meta(&"value_label")).is_true()
		var label: Label = s.get_meta(&"value_label")
		assert_str(label.text).is_not_empty()
		assert_object(label.get_parent()).is_same(s.get_parent())


func test_value_updates_live() -> void:
	var master: HSlider = _sliders()[0]
	for s in _sliders():
		if s.get_parent().get_child(0) is Label and (s.get_parent().get_child(0) as Label).text == tr("options.volume_general"):
			master = s
	master.value = 0.75 if not is_equal_approx(master.value, 0.75) else 0.5
	var expected := OptionsMenu.slider_text(master.value)
	assert_str((master.get_meta(&"value_label") as Label).text).is_equal(expected)
	master.value = 0.3
	assert_str((master.get_meta(&"value_label") as Label).text).is_equal("30 %")


func test_colorblind_option_sets_mode() -> void:
	var found: OptionButton = null
	for o in _menu.find_children("*", "OptionButton", true, false):
		var ob := o as OptionButton
		if ob.item_count == 4 and ob.get_item_text(1) == tr("options.colorblind.protanopia"):
			found = ob
	assert_object(found).is_not_null()
	assert_str(found.get_item_text(0)).is_equal("Aucun")
	found.select(3)
	found.item_selected.emit(3)
	assert_str(str(Settings.gameplay["colorblind_mode"])).is_equal("tritanopia")
