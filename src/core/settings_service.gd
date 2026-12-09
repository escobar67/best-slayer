extends Node
## Service de réglages (autoload « Settings ») : possède l'InputMap (ADR-0010), les réglages vidéo/audio/jeu,
## persistés dans user://settings.cfg. La logique pure est dans settings_model.gd.

const Model := preload("res://src/core/settings_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const DangerPalette := preload("res://src/core/danger_palette.gd")
const Loc := preload("res://src/core/loc.gd")
const PATH := "user://settings.cfg"
const DEADZONE := 0.25

signal bindings_changed
signal video_changed
signal gameplay_changed
## Émis quand la langue du jeu change (les écrans déjà construits se reconstruisent à leur prochaine ouverture).
signal language_changed
## Émis quand settings.cfg n'a pas pu être écrit ou remplacé (audit 2026-12-04, point 32).
signal save_failed(reason: String)

var bindings: Dictionary = {}
var video: Dictionary = {}
var audio: Dictionary = {}
var gameplay: Dictionary = {}
var save_path: String = PATH
## Vrai pendant que le menu d'options est ouvert : les changements sont appliqués tout de suite mais écrits
## une seule fois à la fermeture (GDD Profil R4 — pas d'écriture à chaque mouvement de curseur).
var hold_writes := false
var _dirty := false
## Nombre d'écritures de settings.cfg (tests et diagnostic).
var write_count := 0


func _ready() -> void:
	# F11 doit marcher aussi dans un menu en pause
	process_mode = Node.PROCESS_MODE_ALWAYS
	load_settings()
	apply_all()
	if DisplayServer.get_name() != "headless":
		get_tree().root.size_changed.connect(_apply_render_scale)


## F11 ou Alt+Entrée : bascule plein écran ⇄ fenêtre (les testeurs n'ont pas à chercher dans les options).
func _input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key == null or not key.pressed or key.echo:
		return
	if key.physical_keycode == KEY_F11 or (key.physical_keycode == KEY_ENTER and key.alt_pressed):
		set_video("window_mode", 0 if int(video["window_mode"]) != 0 else 1)
		get_viewport().set_input_as_handled()


func load_settings(path: String = "") -> void:
	if path != "":
		save_path = path
	var cfg := ConfigFile.new()
	var ok := _is_plain_config(save_path) and cfg.load(save_path) == OK
	# Audit 2026-11-15 : un settings.cfg abîmé ou modifié à la main (touches qui ne sont pas un dictionnaire, nombres
	# NaN, textes) ne doit jamais interrompre le chargement : chaque valeur au mauvais type reprend sa valeur par défaut
	var bind_value: Variant = cfg.get_value("input", "bindings", {}) if ok else {}
	var saved_bind: Dictionary = bind_value if typeof(bind_value) == TYPE_DICTIONARY else {}
	var saved_video: Dictionary = {}
	for k: String in Model.VIDEO_DEFAULTS:
		if ok and cfg.has_section_key("video", k):
			saved_video[k] = cfg.get_value("video", k)
	bindings = Model.merge_bindings(saved_bind)
	var version := int(cfg.get_value("meta", "version", 1)) if ok else Model.SETTINGS_VERSION
	video = Model.clamp_video(Model.migrate_video(saved_video, version))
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
			if typeof(v) == TYPE_FLOAT and (is_nan(v) or is_inf(v)):
				continue
			if typeof(v) == typeof(gameplay[k]):
				gameplay[k] = v
			elif typeof(gameplay[k]) == TYPE_FLOAT and typeof(v) == TYPE_INT:
				gameplay[k] = float(v)
	# Mode daltonien inconnu (fichier édité à la main, version future) : couleurs de l'art bible (audit point 37)
	if not DangerPalette.MODES.has(str(gameplay["colorblind_mode"])):
		gameplay["colorblind_mode"] = DangerPalette.MODE_NONE
	# Ancien format du menu pause : section « feedback »
	if ok and cfg.has_section_key("feedback", "shake") and not cfg.has_section_key("gameplay", "screen_shake"):
		var shake: Variant = cfg.get_value("feedback", "shake")
		if (typeof(shake) == TYPE_FLOAT or typeof(shake) == TYPE_INT) and is_finite(float(shake)):
			gameplay["screen_shake"] = float(shake)
	if ok and cfg.has_section_key("feedback", "hitstop") and not cfg.has_section_key("gameplay", "hitstop"):
		var hitstop: Variant = cfg.get_value("feedback", "hitstop")
		if typeof(hitstop) == TYPE_BOOL:
			gameplay["hitstop"] = hitstop


## Écrit settings.cfg tout de suite, ou le marque à écrire si `hold_writes` est vrai.
func persist() -> void:
	if hold_writes:
		_dirty = true
		return
	save_settings()


## Suspend les écritures (ouverture du menu d'options). Exemple : `Settings.begin_edit()` … `Settings.end_edit()`.
func begin_edit() -> void:
	hold_writes = true


## Reprend les écritures et écrit une seule fois ce qui a changé (fermeture du menu d'options).
func end_edit() -> void:
	hold_writes = false
	if _dirty:
		save_settings()


## Vrai si `file` ne contient que des valeurs simples. ConfigFile sait recréer des objets et charger des ressources
## (`Object(…)`, `Resource(…)`) : un settings.cfg piégé partagé en ligne pourrait ainsi faire charger un script.
## Le jeu n'écrit jamais ces formes ; un fichier qui en contient est ignoré (options par défaut). Audit 2026-11-15.
## Exemple : `_is_plain_config("user://settings.cfg")` → false si le fichier contient `Object(Node, …)`.
static func _is_plain_config(file: String) -> bool:
	if not FileAccess.file_exists(file):
		return false
	var text := FileAccess.get_file_as_string(file)
	for form: String in ["Object(", "Resource(", "Callable(", "Signal("]:
		if text.contains(form):
			push_warning("settings.cfg contient « %s » : fichier ignoré, options par défaut." % form)
			return false
	return true


## Écrit settings.cfg de façon atomique (.tmp puis renommage, comme le profil). Renvoie false et émet
## `save_failed` si l'écriture ou le remplacement échoue (audit 2026-12-04, point 32).
## Exemple : `if not save_settings(): push_warning("options non enregistrées")`.
func save_settings() -> bool:
	_dirty = false
	write_count += 1
	var cfg := ConfigFile.new()
	cfg.set_value("meta", "version", Model.SETTINGS_VERSION)
	cfg.set_value("input", "bindings", bindings)
	for k: String in video:
		cfg.set_value("video", k, video[k])
	for k: String in audio:
		cfg.set_value("audio", k, audio[k])
	for k: String in gameplay:
		cfg.set_value("gameplay", k, gameplay[k])
	var tmp := save_path + ".tmp"
	var err := cfg.save(tmp)
	if err == OK:
		var d := DirAccess.open(save_path.get_base_dir())
		if d == null:
			err = ERR_CANT_OPEN
		else:
			var target := save_path.get_file()
			if d.file_exists(target):
				err = d.remove(target)
			if err == OK:
				err = d.rename(tmp.get_file(), target)
	if err != OK:
		push_warning("settings.cfg non enregistré (erreur %d)" % err)
		save_failed.emit("Impossible d'enregistrer les options")
		return false
	return true


func apply_all() -> void:
	apply_input()
	apply_video()
	apply_audio()
	apply_gameplay()


# --- API ADR-0009 : clés « section/nom » ------------------------------------------------

## Valeur d'un réglage. Exemple : `Settings.get_setting("audio/music")` → 0.8 ; clé inconnue → `fallback`.
func get_setting(key: String, fallback: Variant = null) -> Variant:
	var parts := key.split("/")
	if parts.size() != 2:
		return fallback
	var section: Variant = _section(parts[0])
	if section == null:
		return fallback
	return (section as Dictionary).get(parts[1], fallback)


## Change un réglage, l'applique et le persiste. Exemple : `Settings.set_setting("video/fov", 90.0)`.
## Renvoie faux si la clé n'existe pas (aucune clé inventée n'est écrite).
func set_setting(key: String, value: Variant) -> bool:
	var parts := key.split("/")
	if parts.size() != 2 or _section(parts[0]) == null or not (_section(parts[0]) as Dictionary).has(parts[1]):
		return false
	match parts[0]:
		"video":
			set_video(parts[1], value)
		"audio":
			set_audio(parts[1], float(value))
		"gameplay":
			set_gameplay(parts[1], value)
		_:
			return false
	return true


## Applique tous les réglages (alias ADR de `apply_all`).
func apply() -> void:
	apply_all()


func _section(name: String) -> Variant:
	match name:
		"video":
			return video
		"audio":
			return audio
		"gameplay":
			return gameplay
		"input":
			return bindings
	return null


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
		# Liaisons fixes en plus (ex. Souris 4 pour ouvrir les offres), sauf si le joueur les a données à une autre action
		for d: Dictionary in Model.effective_extras(bindings, id):
			var extra := Model.dict_to_event(d)
			if extra != null:
				InputMap.action_add_event(id, extra)
	bindings_changed.emit()


func rebind(action_id: String, d: Dictionary) -> String:
	var swapped := Model.assign(bindings, action_id, d)
	apply_input()
	persist()
	return swapped


func reset_bindings() -> void:
	bindings = Model.default_bindings()
	apply_input()
	persist()


func binding_label(action_id: String, slot: String) -> String:
	return Model.label_of((bindings.get(action_id, {}) as Dictionary).get(slot, {}))


# --- Vidéo / audio / jeu ---------------------------------------------------------------

func set_video(key: String, value: Variant) -> void:
	video[key] = value
	video = Model.clamp_video(video)
	apply_video()
	persist()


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
			# plein écran fenêtré : couvre l'écran sans le prendre en exclusivité (Alt+Tab plus rapide)
			DisplayServer.window_set_flag(DisplayServer.WINDOW_FLAG_BORDERLESS, false)
			DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_FULLSCREEN)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_ENABLED if video["vsync"] else DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = int(video["fps_cap"])
	var vp := get_viewport()
	if vp:
		vp.msaa_3d = [Viewport.MSAA_DISABLED, Viewport.MSAA_2X, Viewport.MSAA_4X, Viewport.MSAA_8X][int(video["msaa_3d"])]
		# Lissage temporel : sans lui, occlusion ambiante et reflets d'écran laissent un grain sur toute l'image (Radôme 12,
		# signalement du 2026-11-27). Sans effet en rendu de compatibilité.
		vp.use_taa = bool(video["taa"])
		_apply_render_scale()
	video_changed.emit()


func set_audio(key: String, linear: float) -> void:
	audio[key] = clampf(linear, 0.0, 1.0)
	apply_audio()
	persist()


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
	persist()


func apply_gameplay() -> void:
	apply_language()
	Feedback.enabled = bool(gameplay["hitstop"])
	apply_ui_scale()
	for hero in get_tree().get_nodes_in_group("player"):
		hero.set("shake_strength", float(Feedback.cfg.get("shake_max_offset", 0.35)) * float(gameplay["screen_shake"]))
	gameplay_changed.emit()


## Applique la langue choisie (réglage « language ») : locale du TranslationServer puis rechargement des données, dont
## les textes sont traduits au chargement. Émet `language_changed` quand la langue a réellement changé.
func apply_language() -> void:
	var lang := str(gameplay.get("language", Loc.AUTO))
	if not Loc.LANGUAGES.has(lang):
		lang = Loc.AUTO
		gameplay["language"] = lang
	if Loc.apply(Loc.startup_language(lang)):
		GameData.reload_if_loaded()
		language_changed.emit()


## 3D calculée en 1920×1080 au plus (Model.RENDER_HEIGHT) puis agrandie en FSR 2 quand le moteur le permet, ou à la
## taille de l'écran avec « Résolution native » ; rappelée quand la fenêtre change de taille (plein écran, autre écran).
func _apply_render_scale() -> void:
	var vp := get_viewport()
	if vp == null or DisplayServer.get_name() == "headless":
		return
	apply_render_scale_to(vp, DisplayServer.window_get_size().y, RenderingServer.get_current_rendering_method())


## Pose l'échelle et le mode d'agrandissement 3D de `vp` pour une fenêtre de `window_height` lignes (testable sans
## écran). Exemple : `Settings.apply_render_scale_to(get_viewport(), 2160, "forward_plus")` → échelle 0,5 en FSR 2.
func apply_render_scale_to(vp: Viewport, window_height: int, rendering_method: String) -> void:
	var scale := Model.effective_scale_3d(window_height, float(video["scale_3d"]), bool(video["native_resolution"]))
	vp.scaling_3d_scale = scale
	vp.scaling_3d_mode = Model.scaling_3d_mode(scale, rendering_method)


## Échelle de toute l'interface (ADR-0014) : facteur du contenu 2D de la fenêtre, base 1920×1080, borné par hud.json.
func apply_ui_scale() -> void:
	var hud: Dictionary = GameData.get_domain("hud")
	var scale := clampf(float(gameplay.get("ui_scale", 1.25)), float(hud.get("ui_scale_min", 0.9)), float(hud.get("ui_scale_max", 1.6)))
	if get_tree() != null and get_tree().root != null:
		get_tree().root.content_scale_factor = scale


## Applique les réglages d'environnement/caméra à une scène 3D (FOV, SSAO, glow, ombres).
func apply_to_world(env: Environment, camera: Camera3D, sun: DirectionalLight3D) -> void:
	if env:
		env.ssao_enabled = bool(video["ssao"])
		env.glow_enabled = bool(video["glow"])
	if camera:
		camera.fov = float(video["fov"])
	if sun:
		sun.shadow_enabled = int(video["shadows"]) > 0
