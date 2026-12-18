extends Node
## Musique adaptative (autoload « Music », GDD Sons & musique R9, F1 ; ADR-0013) : 3 couches synchronisées par thème,
## volumes pilotés par MusicModel (pur, testé) à partir de l'intensité F1 lissée.
## Purement présentation : lit l'état de la partie (MatchServer, WaveManager, héros), n'écrit rien dans le gameplay.
## Repli : un thème sans ses 3 couches joue sa piste unique `<thème>.ogg|wav` ; sans rien, on se replie sur
## l'arène (hub, boss) ou on se tait proprement.

const Model := preload("res://src/core/music_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const BUS := "Musique"
const SILENT_DB := -80.0
const LOCAL_MENU_THEME := "home"

## theme -> {"mode": "layers"|"single"|"none", "players": Array[AudioStreamPlayer], "vol": Array[float]}
var _themes: Dictionary = {}
var _current_theme := ""
var _target_layers: Array = [0.0, 0.0, 0.0]
## Intensité F1 lissée (0..1) et brute (dernière mesure)
var intensity := 0.0
var raw_intensity := 0.0
var enabled := true
## Forçage par set_target(…, true) (tests, cinématiques) : la partie n'est plus suivie tant qu'il est actif
var _manual := false


## Piste externe des builds de test, activée par `music.test_track_file`.
var _override: AudioStreamPlayer
var _low_health: AudioStreamPlayer
var _low_health_checked := false
## Boss épiques : boss entendu en dernier et heure locale de son arrivée (couches de l'entrée).
var _boss_seen_id := 0
var _boss_seen_at := 0.0
## Calage sur la mesure (audit point 66, 2026-12-04) : `_current_theme` / `_target_layers` sont la cible demandée ;
## `_applied_theme` / `_applied_layers` celle qu'on entend. Un changement attend la prochaine barre de mesure du thème
## entendu (`audio.json > music > tempo`) avant que ses fondus ne commencent. `_bar_wait` < 0 : rien en attente.
var _applied_theme := ""
var _applied_layers: Array = [0.0, 0.0, 0.0]
var _bar_wait := -1.0


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	Model.configure(GameData.get_domain("audio").get("music", {}))
	set_process(true)
	if DisplayServer.get_name() == "headless":
		return
	var stream := _override_stream()
	if stream != null and Audio.local_wav("music/" + LOCAL_MENU_THEME + ".wav") == null:
		stream.loop = true
		_override = AudioStreamPlayer.new()
		_override.stream = stream
		_override.bus = BUS if AudioServer.get_bus_index(BUS) >= 0 else "Master"
		_override.volume_db = -6.0
		add_child(_override)
		_override.play()


## Piste de test posée à côté de l'exécutable et activée dans `audio.json`.
func _override_stream() -> AudioStreamMP3:
	var music: Dictionary = GameData.get_domain("audio").get("music", {})
	var file := test_track_path(OS.get_executable_path(), str(music.get("test_track_file", "")))
	if file != "" and FileAccess.file_exists(file):
		return AudioStreamMP3.load_from_file(file)
	return null


## Chemin de la musique de test d'une build pour amis (audio.json > music > test_track_file, retour du test du
## 2026-11-22) : le fichier `file_name` dans le dossier de l'exécutable `exe_path`. "" si le nom est vide ou contient
## un dossier (seul un fichier posé à côté du jeu compte). Pure.
## Exemple : test_track_path("C:/Jeux/BestSlayer/BestSlayer.exe", "musique-test.mp3")
##   → "C:/Jeux/BestSlayer/musique-test.mp3"
static func test_track_path(exe_path: String, file_name: String) -> String:
	var file := file_name.strip_edges()
	if file == "" or file.get_file() != file or exe_path == "":
		return ""
	return exe_path.get_base_dir().path_join(file)


## Fixe un thème et des couches pour l'image en cours (hub, tests). Le suivi de la partie reprend la main à l'image
## suivante, sauf si `manual` est vrai (tests, cinématiques) : alors jusqu'à `follow_match()`.
func set_target(theme: String, layers: Array, manual := false) -> void:
	_manual = manual
	_current_theme = _playable_theme(theme)
	_target_layers = layers.duplicate()


func follow_match() -> void:
	_manual = false


func current_theme() -> String:
	return _current_theme


## Volume linéaire courant d'une couche (0 si le thème n'est pas chargé).
func volume_of(theme: String, layer: int) -> float:
	if not _themes.has(theme):
		return 0.0
	return float((_themes[theme]["vol"] as Array)[layer])


## Mode de lecture d'un thème : "layers", "single" ou "none".
func mode_of(theme: String) -> String:
	return str(_themes[theme]["mode"]) if _themes.has(theme) else ""


func _process(delta: float) -> void:
	if not enabled:
		return
	if _override != null and str(Model.setting("match_theme")).is_empty():
		return
	if not _manual:
		_follow_match(delta)
	if _current_theme != "local_loading" and _themes.has("local_loading"):
		for player: AudioStreamPlayer in _themes["local_loading"]["players"]:
			if player.playing:
				player.stop()
	_apply_pause_filter(get_tree().paused)
	_update_bar_sync(delta)
	var fade_theme := float(Model.setting("theme_fade_s"))
	for theme: String in _themes.keys():
		var t: Dictionary = _themes[theme]
		var vols: Array = t["vol"]
		var any_audible := false
		for i in Model.LAYER_COUNT:
			var target := float(_applied_layers[i]) if theme == _applied_theme else 0.0
			vols[i] = Model.step_volume(float(vols[i]), target, delta, -1.0 if theme == _applied_theme else fade_theme)
			any_audible = any_audible or vols[i] > 0.001
		_apply_volumes(t, Model.theme_gain_db(theme))
		if not any_audible and theme != _applied_theme and theme != _current_theme:
			for p: AudioStreamPlayer in t["players"]:
				p.stop()


## Calage des fondus sur la mesure (audit point 66) : un changement de thème ou de couches demandé attend la prochaine
## barre de mesure du thème entendu, puis devient la cible des fondus. Sans piste qui joue (sans écran, silence), sans
## tempo (`bpm` 0), avec `bar_sync` faux ou vers l'écran de chargement : tout de suite.
func _update_bar_sync(delta: float) -> void:
	if _current_theme == _applied_theme and Model.layers_equal(_target_layers, _applied_layers):
		_bar_wait = -1.0
		return
	if _bar_wait < 0.0:
		_bar_wait = wait_for_bar()
	_bar_wait -= delta
	if _bar_wait > 0.0:
		return
	var theme_changed := _current_theme != _applied_theme
	_applied_theme = _current_theme
	_applied_layers = _target_layers.duplicate()
	_bar_wait = -1.0
	if theme_changed:
		_restart_if_silent(_applied_theme)


## Secondes avant que la cible demandée ne s'applique (0 = tout de suite) : prochaine mesure du thème entendu.
func wait_for_bar() -> float:
	if not bool(Model.setting("bar_sync")) or _current_theme == "local_loading":
		return 0.0
	var pos := _clock_position(_applied_theme)
	if pos < 0.0:
		return 0.0
	var tempo := Model.tempo_of(_applied_theme)
	return Model.seconds_to_next_bar(pos, tempo.x, int(tempo.y))


## Position de lecture (s) du thème : sa première couche qui joue ; −1 si rien ne joue.
func _clock_position(theme: String) -> float:
	if not _themes.has(theme):
		return -1.0
	for p: AudioStreamPlayer in _themes[theme]["players"]:
		if p.playing:
			return p.get_playback_position()
	return -1.0


## Un thème qui entre alors qu'il est muet repart du début : son premier temps tombe sur la barre du thème sortant.
func _restart_if_silent(theme: String) -> void:
	if DisplayServer.get_name() == "headless" or not _themes.has(theme):
		return
	for v: Variant in _themes[theme]["vol"]:
		if float(v) > 0.001:
			return
	for p: AudioStreamPlayer in _themes[theme]["players"]:
		if p.stream != null:
			p.play(0.0)


## Pause solo (Edge Cases) : la musique continue, étouffée par le passe-bas du bus Musique (default_bus_layout.tres)
## plutôt que coupée. Renvoie l'état appliqué.
func _apply_pause_filter(paused: bool) -> bool:
	var bus := AudioServer.get_bus_index(BUS)
	if bus < 0:
		return false
	for i in AudioServer.get_bus_effect_count(bus):
		if AudioServer.get_bus_effect(bus, i) is AudioEffectLowPassFilter:
			if AudioServer.is_bus_effect_enabled(bus, i) != paused:
				AudioServer.set_bus_effect_enabled(bus, i, paused)
			return paused
	return false


## `gain_db` : correction propre au thème (`audio.json > music > theme_gain_db`), ajoutée sous le réglage Musique
## des Options, qui reste la référence (il règle le bus).
func _apply_volumes(t: Dictionary, gain_db := 0.0) -> void:
	var vols: Array = t["vol"]
	var players: Array = t["players"]
	# Compensation du bus + ducking pendant un télégraphe de boss (R2, CA-03)
	var trim := (Audio.bus_trim_db(BUS) + Audio.duck_db()) if Audio != null else 0.0
	trim += gain_db
	if str(t["mode"]) == "single":
		var v := Model.single_volume(vols)
		(players[0] as AudioStreamPlayer).volume_db = SILENT_DB if v <= 0.001 else linear_to_db(v) + trim
		return
	for i in players.size():
		var p: AudioStreamPlayer = players[i]
		p.volume_db = SILENT_DB if vols[i] <= 0.001 else linear_to_db(float(vols[i])) + trim


func _follow_match(delta: float) -> void:
	var scene := get_tree().current_scene
	var server := scene.get_node_or_null("MatchServer") if scene else null
	var match_theme := str(Model.setting("match_theme"))
	if _override != null:
		if server == null:
			if not _override.playing:
				_override.play()
			_current_theme = ""
			_target_layers = [0.0, 0.0, 0.0]
			return
		if _override.playing:
			_override.stop()
	if get_tree().root.get_node_or_null("LoadingScreen") != null and _select_local_theme("loading"):
		_update_low_health(delta, false)
		return
	if server == null:
		_update_low_health(delta, false)
		var menu_theme := str(scene.audio_menu_theme()) if scene != null and scene.has_method("audio_menu_theme") else ""
		if menu_theme != "" and _select_local_theme(menu_theme):
			return
		# Salon PvP (Veillée d'armes, 2026-12-18) : thème publié propre (`music/pvp_lobby.ogg`) quand aucune piste
		# locale ne le remplace.
		if menu_theme == "pvp_lobby":
			_ensure_theme(menu_theme)
			if mode_of(menu_theme) != "none":
				_current_theme = menu_theme
				_target_layers = [1.0, 0.0, 0.0]
				return
		var menu := Model.targets("MENU", 0.0)
		_current_theme = _playable_theme(menu["theme"])
		_target_layers = menu["layers"]
		return
	var phase_names: Array = server.get_script().get_script_constant_map()["Phase"].keys()
	var phase: String = phase_names[int(server.get("phase"))]
	if phase == "OVER":
		# Fin de partie (2026-12-12, retour de Juan David « ni musique de victoire, ni de défaite ») : la piste de
		# victoire ou de défaite (`audio.json > music > end_themes`) joue une fois, sans boucle ; sinon le silence.
		_update_low_health(delta, false)
		var end_reason := str(server.get("defeat_reason")) if server.get("defeat_reason") != null else ""
		var end_theme := _end_theme(Model.end_theme_for(int(server.get("outcome")), end_reason))
		_current_theme = end_theme
		_target_layers = [1.0, 0.0, 0.0] if end_theme != "" else [0.0, 0.0, 0.0]
		return
	var pvp := get_tree().get_first_node_in_group("pvp_director")
	if pvp != null and pvp.has_method("pressure"):
		_follow_pvp(delta, pvp, match_theme)
		return
	if not match_theme.is_empty():
		if _select_local_theme(match_theme):
			_update_low_health(delta, false)
			return
		# Thème de partie absent (le .exe ne lit pas le dossier local) : musique publiée adaptative ci-dessous,
		# jamais le silence (feuille de route M1, 2026-12-02).
	var boss_id := ""
	var boss := get_tree().get_first_node_in_group("boss")
	if boss != null:
		boss_id = str(boss.get("boss_id"))
	var hero := Feedback.local_hero()   # intensité calculée sur le héros de ce poste (plan multijoueur E03b)
	var dead: bool = hero != null and bool(hero.get("_dead"))
	var hp_ratio := 1.0
	if hero != null and float(hero.get("max_health")) > 0.0:
		hp_ratio = float(hero.get("health")) / float(hero.get("max_health"))
	var wm := scene.get_node_or_null("WaveManager")
	var max_alive := int(wm.call("max_alive")) if wm != null and wm.has_method("max_alive") else 30
	var wave := int(wm.get("current_wave")) if wm != null else 0
	raw_intensity = Model.intensity(get_tree().get_nodes_in_group("enemy").size(), max_alive, hp_ratio, wave)
	intensity = Model.smooth(intensity, raw_intensity, delta)
	# Thème de combat propre à la carte, à tour de rôle entre les vagues (`audio.json > music > arena_themes`).
	var map_id := str(wm.call("map_id")) if wm != null and wm.has_method("map_id") else str(scene.get_meta(&"map_id", ""))
	var t := Model.targets(phase, intensity, boss_id, dead, map_id, wave)
	if phase == "BOSS" and boss != null and boss.has_method("phase_thresholds"):
		# Boss épiques (2026-12-03) : la base seule pendant l'entrée, puis les couches montent de phase en phase.
		# Lu sur l'horloge locale et la vie du boss (répliquée), pour que l'invité entende la même chose que l'hôte.
		var now := Time.get_ticks_msec() / 1000.0
		if _boss_seen_id != boss.get_instance_id():
			_boss_seen_id = boss.get_instance_id()
			_boss_seen_at = now
		var data: Dictionary = boss.get("boss")
		var thresholds: Array = boss.call("phase_thresholds")
		var mx := maxf(float(boss.get("max_health")), 1.0)
		var ph := Model.boss_phase_of(float(boss.get("health")) / mx, thresholds)
		t["layers"] = Model.boss_layers(now - _boss_seen_at < float(data.get("intro_time", 2.0)), ph.x, ph.y, dead)
	_update_low_health(delta, not dead and hp_ratio <= float(Model.setting("low_health_ratio"))
		and phase in ["WAVE", "BOSS"])
	if phase == "BOSS" and not boss_id.is_empty():
		var is_final: bool = wm != null and bool(wm.get("_boss_is_final"))
		for local_theme: String in Model.boss_local_themes(boss_id, is_final):
			if _select_local_theme(local_theme):
				return
	_current_theme = _playable_theme(t["theme"])
	_target_layers = t["layers"]


## Débordement (PvP, lot 8) : la musique suit la PRESSION des moitiés (`MusicModel.pvp_intensity`), les Brèches et la
## mort subite, pas le numéro de vague ; pendant le boss commun, le thème du boss, toutes couches. Le thème de partie
## local (piste unique) est gardé s'il existe : son volume suit alors la pression (`MusicModel.pvp_layers`).
## Présentation seule : lit le directeur du mode, n'écrit rien dans la partie.
func _follow_pvp(delta: float, pvp: Node, match_theme: String) -> void:
	var hero := Feedback.local_hero()
	var dead: bool = hero != null and bool(hero.get("_dead"))
	var hp_ratio := 1.0
	if hero != null and float(hero.get("max_health")) > 0.0:
		hp_ratio = float(hero.get("health")) / float(hero.get("max_health"))
	var mine := str(pvp.call("local_team_now"))
	var theirs := "bleu" if mine == "rouge" else "rouge"
	raw_intensity = Model.pvp_intensity(float(pvp.call("pressure", mine)), float(pvp.call("pressure", theirs)),
		bool(pvp.call("breach_open")), hp_ratio, bool(pvp.get("sudden")))
	intensity = Model.smooth(intensity, raw_intensity, delta)
	_update_low_health(delta, not dead and hp_ratio <= float(Model.setting("low_health_ratio")))
	var cb: Node = pvp.get("centre_boss")
	var boss: Node = cb.get("boss") if cb != null and bool(cb.call("alive")) else null
	var layers := Model.pvp_layers(intensity, boss != null, dead)
	if boss != null:
		var boss_id := str(boss.get("boss_id"))
		for local_theme: String in Model.boss_local_themes(boss_id, false):
			if _select_local_theme(local_theme):
				_target_layers = [Model.single_volume(layers), 0.0, 0.0]
				return
		_current_theme = _playable_theme(Model.theme_for("BOSS", boss_id))
		_target_layers = layers
		return
	if not match_theme.is_empty() and _select_local_theme(match_theme):
		_target_layers = [Model.single_volume(layers), 0.0, 0.0]
		return
	_current_theme = _playable_theme(Model.theme_for("WAVE", ""))
	_target_layers = layers


func _select_local_theme(theme: String) -> bool:
	var key := "local_" + theme
	if not _themes.has(key):
		var stream := Audio.local_wav("music/" + theme + ".wav")
		var players: Array = []
		if stream != null:
			players.append(_local_player(stream if theme == "loading" else _looped(stream)))
		_themes[key] = {"mode": "none" if players.is_empty() else "single", "players": players,
			"vol": [0.0, 0.0, 0.0]}
	if mode_of(key) == "none":
		return false
	if _current_theme != key:
		_start_if_stopped(key)
		if theme == "loading":
			_themes[key]["vol"][0] = 1.0
			for other: String in _themes:
				if other != key:
					for player: AudioStreamPlayer in _themes[other]["players"]:
						player.stop()
	_current_theme = key
	_target_layers = [1.0, 0.0, 0.0]
	return true


func _local_player(stream: AudioStream) -> AudioStreamPlayer:
	var player := AudioStreamPlayer.new()
	player.bus = BUS
	player.stream = stream
	player.volume_db = SILENT_DB
	add_child(player)
	return player


func _update_low_health(delta: float, active: bool) -> void:
	if active and not _low_health_checked and DisplayServer.get_name() != "headless":
		_low_health_checked = true
		var stream := Audio.local_wav("music/low_health.wav")
		if stream != null:
			_low_health = _local_player(_looped(stream))
	if _low_health == null:
		return
	var target := float(Model.setting("low_health_db")) + Audio.bus_trim_db(BUS) if active else SILENT_DB
	if active and not _low_health.playing:
		_low_health.play()
	_low_health.volume_db = move_toward(_low_health.volume_db, target, delta * 65.0)
	if not active and _low_health.volume_db <= SILENT_DB:
		_low_health.stop()


## Thème de fin (victoire ou défaite) chargé une fois, en piste unique qui NE boucle PAS : il démarre quand il devient
## le thème entendu (`_restart_if_silent`, calé sur la mesure) et se tait à la fin. "" si le fichier manque.
func _end_theme(theme: String) -> String:
	if theme == "":
		return ""
	if not _themes.has(theme):
		var res := Model.resolve_files(theme, func(p: String) -> bool: return ResourceLoader.exists(p))
		var list: Array = []
		if str(res["mode"]) == "single":
			var p := AudioStreamPlayer.new()
			p.bus = BUS if AudioServer.get_bus_index(BUS) >= 0 else "Master"
			p.volume_db = SILENT_DB
			p.stream = load(str(res["files"][0]))
			add_child(p)
			list.append(p)
		_themes[theme] = {"mode": "single" if not list.is_empty() else "none", "players": list,
			"vol": [0.0, 0.0, 0.0]}
	return theme if mode_of(theme) != "none" else ""


## Thème réellement jouable : lui-même s'il a des fichiers, sinon l'arène, sinon "" (silence propre).
func _playable_theme(theme: String) -> String:
	_ensure_theme(theme)
	if mode_of(theme) != "none":
		return theme
	if theme != Model.ARENA_THEME:
		_ensure_theme(Model.ARENA_THEME)
		if mode_of(Model.ARENA_THEME) != "none":
			return Model.ARENA_THEME
	# Dernier recours : la piste publiée du hub plutôt que le silence (l'arène n'a plus de couche de base publiée
	# depuis le 2026-11-29 ; le .exe ne lit pas la musique locale). Feuille de route M1, 2026-12-02.
	if theme != Model.HUB_THEME:
		_ensure_theme(Model.HUB_THEME)
		if mode_of(Model.HUB_THEME) != "none":
			return Model.HUB_THEME
	return ""


func _ensure_theme(theme: String) -> void:
	if theme == "":
		return
	if _themes.has(theme):
		_start_if_stopped(theme)
		return
	var res := Model.resolve_files(theme, func(p: String) -> bool: return ResourceLoader.exists(p))
	var list: Array = []
	for path: String in res["files"]:
		var p := AudioStreamPlayer.new()
		p.bus = BUS if AudioServer.get_bus_index(BUS) >= 0 else "Master"
		p.volume_db = SILENT_DB
		p.stream = _looped(load(path))
		add_child(p)
		list.append(p)
	_themes[theme] = {"mode": res["mode"], "players": list, "vol": [0.0, 0.0, 0.0]}
	_start_if_stopped(theme)


## Copie du flux réglée pour boucler (WAV : boucle avant sur toute la durée ; OGG / MP3 : `loop`).
static func _looped(stream: AudioStream) -> AudioStream:
	if stream is AudioStreamWAV:
		var wav := (stream as AudioStreamWAV).duplicate() as AudioStreamWAV
		wav.loop_mode = AudioStreamWAV.LOOP_FORWARD
		wav.loop_begin = 0
		wav.loop_end = int(wav.get_length() * wav.mix_rate)
		return wav
	if stream != null and "loop" in stream:
		var copy := stream.duplicate()
		copy.set("loop", true)
		return copy
	return stream


## Les couches d'un thème démarrent ensemble (même instant) pour rester synchronisées.
func _start_if_stopped(theme: String) -> void:
	if DisplayServer.get_name() == "headless":
		return
	for p: AudioStreamPlayer in _themes[theme]["players"]:
		if p.stream != null and not p.playing:
			p.play()
