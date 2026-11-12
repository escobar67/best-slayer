extends Node
## Musique adaptative (autoload « Music ») : 3 couches synchronisées par thème, volumes pilotés par MusicModel.
## Purement présentation : lit l'état de la partie (MatchServer), n'écrit rien dans le gameplay.

const Model := preload("res://src/core/music_model.gd")
const BUS := "Musique"
const SILENT_DB := -80.0

var _players: Dictionary = {}   # theme -> Array[AudioStreamPlayer] (3)
var _vol: Dictionary = {}       # theme -> Array[float] volume linéaire courant
var _current_theme := ""
var _target_layers: Array = [0.0, 0.0, 0.0]
var enabled := true


## Musique temporaire locale : si ce fichier existe (dossier ignoré par Git), il remplace toute la musique
## adaptative, en boucle. Pour tester avec un morceau dont on n'a pas les droits, sans jamais le publier.
const LOCAL_OVERRIDE := "res://assets/audio/music/_local/override.mp3"
var _override: AudioStreamPlayer


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	set_process(true)
	if DisplayServer.get_name() == "headless":
		return
	if ResourceLoader.exists(LOCAL_OVERRIDE):
		var stream := load(LOCAL_OVERRIDE) as AudioStreamMP3
		if stream != null:
			stream.loop = true
			_override = AudioStreamPlayer.new()
			_override.stream = stream
			_override.bus = BUS if AudioServer.get_bus_index(BUS) >= 0 else "Master"
			_override.volume_db = -6.0
			add_child(_override)
			_override.play()


## Force un thème et des couches (hub, menus, tests).
func set_target(theme: String, layers: Array) -> void:
	_ensure_theme(theme)
	_current_theme = theme
	_target_layers = layers.duplicate()


func current_theme() -> String:
	return _current_theme


func volume_of(theme: String, layer: int) -> float:
	return float((_vol.get(theme, [0.0, 0.0, 0.0]) as Array)[layer])


func _process(delta: float) -> void:
	if not enabled:
		return
	if _override != null:
		return   # morceau local en boucle : la musique adaptative reste muette
	_follow_match()
	for theme: String in _players.keys():
		var vols: Array = _vol[theme]
		var any_audible := false
		for i in Model.LAYER_COUNT:
			var target := float(_target_layers[i]) if theme == _current_theme else 0.0
			vols[i] = Model.step_volume(float(vols[i]), target, delta)
			var p: AudioStreamPlayer = _players[theme][i]
			p.volume_db = SILENT_DB if vols[i] <= 0.001 else linear_to_db(float(vols[i])) + Audio.bus_trim_db(BUS)
			any_audible = any_audible or vols[i] > 0.001
		if not any_audible and theme != _current_theme:
			for p: AudioStreamPlayer in _players[theme]:
				p.stop()


func _follow_match() -> void:
	var server := get_tree().current_scene.get_node_or_null("MatchServer") if get_tree().current_scene else null
	if server == null:
		# Menus / hub : ambiance seule
		if _current_theme != Model.ARENA_THEME:
			_ensure_theme(Model.ARENA_THEME)
		_current_theme = Model.ARENA_THEME
		_target_layers = [0.8, 0.0, 0.0]
		return
	var phase_names: Array = server.get_script().get_script_constant_map()["Phase"].keys()
	var phase: String = phase_names[int(server.get("phase"))]
	var boss_id := ""
	var boss := get_tree().get_first_node_in_group("boss")
	if boss != null:
		boss_id = str(boss.get("boss_id"))
	var hero := get_tree().get_first_node_in_group("player")
	var dead: bool = hero != null and bool(hero.get("_dead"))
	var t := Model.targets(phase, get_tree().get_nodes_in_group("enemy").size(), boss_id, dead)
	if t["theme"] != _current_theme:
		_ensure_theme(t["theme"])
	_current_theme = t["theme"]
	_target_layers = t["layers"]


func _ensure_theme(theme: String) -> void:
	if _players.has(theme):
		_start_if_stopped(theme)
		return
	var list: Array = []
	for i in Model.LAYER_COUNT:
		var p := AudioStreamPlayer.new()
		p.bus = BUS if AudioServer.get_bus_index(BUS) >= 0 else "Master"
		p.volume_db = SILENT_DB
		var path := Model.layer_path(theme, i)
		if ResourceLoader.exists(path):
			var wav := load(path) as AudioStreamWAV
			if wav != null:
				wav = wav.duplicate() as AudioStreamWAV
				wav.loop_mode = AudioStreamWAV.LOOP_FORWARD
				wav.loop_begin = 0
				wav.loop_end = int(wav.get_length() * wav.mix_rate)
				p.stream = wav
		add_child(p)
		list.append(p)
	_players[theme] = list
	_vol[theme] = [0.0, 0.0, 0.0]
	_start_if_stopped(theme)


## Les 3 couches démarrent ensemble (même instant) pour rester synchronisées.
func _start_if_stopped(theme: String) -> void:
	if DisplayServer.get_name() == "headless":
		return
	for p: AudioStreamPlayer in _players[theme]:
		if p.stream != null and not p.playing:
			p.play()
