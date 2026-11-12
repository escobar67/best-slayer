extends Node
## Sons (autoload « Audio », GDD Sons & musique, ADR-0013) — service local, purement présentation.
## Joue des événements nommés (assets/data/audio.json) : une variante tirée parmi `files` (jamais deux fois la même
## d'affilée), avec variations de hauteur et de volume. Les décisions de voix (limite de 48, 4 instances par son,
## priorités, vol de voix ; P1 jamais coupé) sont prises par le modèle pur `audio_voice_model.gd`.
## Le hasard des variations vient de Rng.cosmetic() : aucun flux de gameplay n'avance.
##
## Exemple : `Audio.play("explosion", global_position)` ; `Audio.play("card_pick")` (son d'interface, non spatialisé).

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const VoiceModel := preload("res://src/core/audio_voice_model.gd")
const SFX_DIR := "res://assets/audio/sfx/"

var cfg := {}
## Décisions de voix (limites, priorités) — modèle pur
var voices: RefCounted
var _streams := {}  # événement -> Array[AudioStream] (variantes)
var _last_variant := {}
var _players := {}  # id de voix -> lecteur
var _cosmetic: RandomNumberGenerator


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	cfg = GameData.get_domain("audio")
	_cosmetic = Rng.cosmetic()
	voices = VoiceModel.new(int(cfg.get("max_voices", 48)), int(cfg.get("max_per_sound", 4)))
	_ensure_buses()
	Combat.events().killed.connect(_on_killed)
	var events: Dictionary = cfg.get("events", {})
	for id: String in events:
		var ev: Dictionary = events[id]
		var names: Array = ev.get("files", [ev.get("file", "")])
		var list: Array = []
		for file_name: Variant in names:
			var path := SFX_DIR + str(file_name)
			if ResourceLoader.exists(path):
				list.append(load(path))
		if not list.is_empty():
			_streams[id] = list


## Les bus viennent de `res://default_bus_layout.tres` (Général ← Musique, Effets, Voix, Interface ; limiteur sur
## Général). Repli : un bus déclaré dans `audio.json` mais absent du fichier est créé ici, envoyé vers Master.
## Le volume des bus appartient aux réglages du joueur (Settings.apply_audio) : il n'est jamais écrit ici.
func _ensure_buses() -> void:
	var buses: Dictionary = cfg.get("buses", {})
	for bus_name: String in buses:
		if AudioServer.get_bus_index(bus_name) == -1:
			AudioServer.add_bus()
			var idx := AudioServer.bus_count - 1
			AudioServer.set_bus_name(idx, bus_name)
			AudioServer.set_bus_send(idx, "Master")


## Compensation de mixage d'un bus en dB (`audio.json` → `buses`), ajoutée au volume de chaque son qui y joue.
## Exemple : `Audio.bus_trim_db("Musique")` → −6.0. Avant, elle était écrite sur le bus puis écrasée par les réglages.
func bus_trim_db(bus_name: String) -> float:
	return float((cfg.get("buses", {}) as Dictionary).get(bus_name, 0.0))


## Écouteur Sons (GDD Combat R11) : son de mort de tout ennemi tué.
func _on_killed(victim: Object, _killer: Object) -> void:
	if is_instance_valid(victim) and victim is Node3D and not (victim as Node).is_in_group("player"):
		play("enemy_die", (victim as Node3D).global_position)


## Joue un événement. `at` = position 3D (ignorée pour les sons d'interface ou si null).
func play(event_id: String, at: Variant = null) -> void:
	if DisplayServer.get_name() == "headless" or not _streams.has(event_id):
		return
	var ev: Dictionary = cfg["events"][event_id]
	var decision: Dictionary = voices.request(event_id, int(ev.get("priority", 3)), Time.get_ticks_msec())
	if not decision["ok"]:
		return
	for id: int in decision["stop"]:
		_stop(id)
	var player := _make_player(ev, _pick_variant(event_id), at)
	var id := int(decision["id"])
	_players[id] = player
	player.connect("finished", _on_finished.bind(id))
	player.call("play")


func _make_player(ev: Dictionary, stream: AudioStream, at: Variant) -> Node:
	var player: Node
	var ui := bool(ev.get("ui", false)) or at == null
	if ui:
		var p2 := AudioStreamPlayer.new()
		p2.stream = stream
		player = p2
	else:
		var p3 := AudioStreamPlayer3D.new()
		p3.stream = stream
		p3.unit_size = 8.0
		p3.max_distance = 45.0
		player = p3
	var v: Dictionary = VoiceModel.variation(_u(), _u(), float(cfg.get("pitch_variation", 0.05)),
		float(cfg.get("volume_variation_db", 2.0)))
	var bus := str(ev.get("bus", ""))
	player.set("pitch_scale", float(v["pitch"]))
	player.set("volume_db", float(ev.get("volume_db", 0.0)) + bus_trim_db(bus) + float(v["volume_db"]))
	player.set("bus", bus if AudioServer.get_bus_index(bus) != -1 else "Master")
	add_child(player)
	if not ui:
		(player as Node3D).global_position = at
	return player


## Tirage cosmétique dans [−1, 1] (seul point de hasard du service).
func _u() -> float:
	return _cosmetic.randf_range(-1.0, 1.0)


## Variante au hasard (cosmétique), jamais la même que la précédente quand il y en a plusieurs.
func _pick_variant(event_id: String) -> AudioStream:
	var list: Array = _streams[event_id]
	var i := VoiceModel.pick_variant(list.size(), int(_last_variant.get(event_id, -1)), (_u() + 1.0) * 0.5)
	_last_variant[event_id] = i
	return list[i]


## Nombre de variantes chargées pour un événement (0 si absent).
func variant_count(event_id: String) -> int:
	return (_streams.get(event_id, []) as Array).size()


func _on_finished(id: int) -> void:
	_stop(id)


func _stop(id: int) -> void:
	var p: Node = _players.get(id)
	_players.erase(id)
	voices.release(id)
	if is_instance_valid(p):
		p.queue_free()


## Voix actives (sons en cours).
func voice_count() -> int:
	return voices.count()
