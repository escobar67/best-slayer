extends Node
## Service de réglages (autoload « Settings ») : possède l'InputMap (ADR-0010), les réglages vidéo/audio/jeu,
## persistés dans user://settings.cfg. La logique pure est dans settings_model.gd.

const Model := preload("res://src/core/settings_model.gd")
const PATH := "user://settings.cfg"
const DEADZONE := 0.25

signal bindings_changed
signal video_changed
signal gameplay_changed

var bindings: Dictionary = {}
var video: Dictionary = {}
var audio: Dictionary = {}
var gameplay: Dictionary = {}
var save_path: String = PATH


func _ready() -> void:
	load_settings()
	apply_all()


func load_settings(path: String = "") -> void:
	if path != "":
		save_path = path
	var cfg := ConfigFile.new()
	var ok := cfg.load(save_path) == OK
	var saved_bind: Dictionary = cfg.get_value("input", "bindings", {}) if ok else {}
	var saved_video: Dictionary = {}
	for k: String in Model.VIDEO_DEFAULTS:
		if ok and cfg.has_section_key("video", k):
			saved_video[k] = cfg.get_value("video", k)
	bindings = Model.merge_bindings(saved_bind)
	video = Model.clamp_video(saved_video)
	audio = Model.AUDIO_DEFAULTS.duplicate()
	for k: String in audio:
		if ok and cfg.has_section_key("audio", k):
			var av: Variant = cfg.get_value("audio", k)
			# CA-12 : une valeur invalide (texte, NaN) reprend la valeur par défaut au lieu de couper le bus.
			if (typeof(av) == TYPE_FLOAT or typeof(av) == TYPE_INT) and not is_nan(float(av)):
				audio[k] = clampf(float(av), 0.0, 1.0)
	gameplay = Model.GAMEPLAY_DEFAULTS.duplicate()
	for k: String in gameplay:
		if ok and cfg.has_section_key("gameplay", k):
			var v: Variant = cfg.get_value("gameplay", k)
			if typeof(v) == typeof(gameplay[k]):
				gameplay[k] = v
	# Ancien format du menu pause : section « feedback »
	if ok and cfg.has_section_key("feedback", "shake") and not cfg.has_section_key("gameplay", "screen_shake"):
		gameplay["screen_shake"] = float(cfg.get_value("feedback", "shake"))
	if ok and cfg.has_section_key("feedback", "hitstop") and not cfg.has_section_key("gameplay", "hitstop"):
		gameplay["hitstop"] = bool(cfg.get_value("feedback", "hitstop"))


func save_settings() -> void:
	var cfg := ConfigFile.new()
	cfg.set_value("input", "bindings", bindings)
	for k: String in video:
		cfg.set_value("video", k, video[k])
	for k: String in audio:
		cfg.set_value("audio", k, audio[k])
	for k: String in gameplay:
		cfg.set_value("gameplay", k, gameplay[k])
	cfg.save(save_path)


func apply_all() -> void:
	apply_input()
	apply_video()
	apply_audio()
	apply_gameplay()


# --- Entrées ---------------------------------------------------------------------

func apply_input() -> void:
	for id: String in Model.action_ids():
		if not InputMap.has_action(id):
			InputMap.add_action(id, DEADZONE)
		InputMap.action_erase_events(id)
		for slot in [Model.SLOT_KB, Model.SLOT_PAD]:
			var d: Dictionary = (bindings.get(id, {}) as Dictionary).get(slot, {})
			if d.is_empty():
				continue
			var ev := Model.dict_to_event(d)
			if ev != null:
				InputMap.action_add_event(id, ev)
	bindings_changed.emit()


func rebind(action_id: String, d: Dictionary) -> String:
	var swapped := Model.assign(bindings, action_id, d)
	apply_input()
	save_settings()
	return swapped


func reset_bindings() -> void:
	bindings = Model.default_bindings()
	apply_input()
	save_settings()


func binding_label(action_id: String, slot: String) -> String:
	return Model.label_of((bindings.get(action_id, {}) as Dictionary).get(slot, {}))


# --- Vidéo / audio / jeu ---------------------------------------------------------------

func set_video(key: String, value: Variant) -> void:
	video[key] = value
	video = Model.clamp_video(video)
	apply_video()
	save_settings()


func apply_video() -> void:
	if DisplayServer.get_name() == "headless":
		video_changed.emit()
		return
	match int(video["window_mode"]):
		0:
			DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_WINDOWED)
			DisplayServer.window_set_flag(DisplayServer.WINDOW_FLAG_BORDERLESS, false)
		1:
			DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_EXCLUSIVE_FULLSCREEN)
		2:
			DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_WINDOWED)
			DisplayServer.window_set_flag(DisplayServer.WINDOW_FLAG_BORDERLESS, true)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_ENABLED if video["vsync"] else DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = int(video["fps_cap"])
	var vp := get_viewport()
	if vp:
		vp.msaa_3d = [Viewport.MSAA_DISABLED, Viewport.MSAA_2X, Viewport.MSAA_4X, Viewport.MSAA_8X][int(video["msaa_3d"])]
		vp.scaling_3d_scale = float(video["scale_3d"])
	video_changed.emit()


func set_audio(key: String, linear: float) -> void:
	audio[key] = clampf(linear, 0.0, 1.0)
	apply_audio()
	save_settings()


func apply_audio() -> void:
	var names := {"master": "Master", "music": "Musique", "sfx": "Effets", "ui": "Interface"}
	for k: String in names:
		var idx := AudioServer.get_bus_index(names[k])
		if idx >= 0:
			var v := float(audio[k])
			AudioServer.set_bus_mute(idx, v <= 0.001)
			AudioServer.set_bus_volume_db(idx, linear_to_db(maxf(v, 0.001)))


func set_gameplay(key: String, value: Variant) -> void:
	gameplay[key] = value
	apply_gameplay()
	save_settings()


func apply_gameplay() -> void:
	Feedback.enabled = bool(gameplay["hitstop"])
	for hero in get_tree().get_nodes_in_group("player"):
		hero.set("shake_strength", 0.35 * float(gameplay["screen_shake"]))
	gameplay_changed.emit()


## Applique les réglages d'environnement/caméra à une scène 3D (FOV, SSAO, glow, ombres).
func apply_to_world(env: Environment, camera: Camera3D, sun: DirectionalLight3D) -> void:
	if env:
		env.ssao_enabled = bool(video["ssao"])
		env.glow_enabled = bool(video["glow"])
	if camera:
		camera.fov = float(video["fov"])
	if sun:
		sun.shadow_enabled = int(video["shadows"]) > 0
