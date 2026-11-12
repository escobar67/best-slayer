extends Node
## Sons (GDD Sons & musique) — service local, purement présentation.
## Joue des événements nommés (assets/data/audio.json) : une variante tirée parmi `files` (jamais deux fois la même
## d'affilée), avec variations de hauteur et de volume,
## limite de voix (48) et d'instances par son (4) ; priorité 1 (télégraphes) jamais coupée.
## Le hasard des variations vient de Rng.cosmetic() : aucun flux de gameplay n'avance.

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const SFX_DIR := "res://assets/audio/sfx/"

var cfg := {}
var _streams := {}  # événement -> Array[AudioStream] (variantes)
var _last_variant := {}
var _variant_count := 0
var _active: Array = []  # [{player, event, priority}]
var _cosmetic: RandomNumberGenerator


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	cfg = GameData.get_domain("audio")
	_cosmetic = Rng.cosmetic()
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


## Joue un événement. `at` = position 3D (ignorée pour les sons d'interface ou si null).
## Écouteur Sons (GDD Combat R11) : son de mort de tout ennemi tué.
func _on_killed(victim: Object, _killer: Object) -> void:
	if is_instance_valid(victim) and victim is Node3D and not (victim as Node).is_in_group("player"):
		play("enemy_die", (victim as Node3D).global_position)


func play(event_id: String, at: Variant = null) -> void:
	if DisplayServer.get_name() == "headless" or not _streams.has(event_id):
		return
	var ev: Dictionary = cfg["events"][event_id]
	var priority := int(ev.get("priority", 3))
	_cleanup()
	# Limite par son
	var same := _active.filter(func(a: Dictionary) -> bool: return a["event"] == event_id)
	if same.size() >= int(cfg.get("max_per_sound", 4)):
		if priority <= 1:
			_stop(same[0])
		else:
			return
	# Limite globale : on coupe la voix la moins prioritaire (jamais une priorité 1)
	if _active.size() >= int(cfg.get("max_voices", 48)):
		var victim: Dictionary = {}
		for a: Dictionary in _active:
			if int(a["priority"]) > 1 and (victim.is_empty() or int(a["priority"]) > int(victim["priority"])):
				victim = a
		if victim.is_empty() or int(victim["priority"]) < priority:
			return
		_stop(victim)
	var stream := _pick_variant(event_id)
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
	var pv := float(cfg.get("pitch_variation", 0.05))
	var vv := float(cfg.get("volume_variation_db", 2.0))
	player.set("pitch_scale", 1.0 + _cosmetic.randf_range(-pv, pv))
	player.set("volume_db", float(ev.get("volume_db", 0.0)) + bus_trim_db(str(ev.get("bus", ""))) + _cosmetic.randf_range(-vv, vv) * 0.5)
	player.set("bus", str(ev.get("bus", "Master")) if AudioServer.get_bus_index(str(ev.get("bus", ""))) != -1 else "Master")
	add_child(player)
	if not ui:
		(player as Node3D).global_position = at
	player.call("play")
	player.connect("finished", player.queue_free)
	_active.append({"player": player, "event": event_id, "priority": priority})


## Variante au hasard (cosmétique), jamais la même que la précédente quand il y en a plusieurs.
func _pick_variant(event_id: String) -> AudioStream:
	var list: Array = _streams[event_id]
	var i := 0
	if list.size() > 1:
		_variant_count += 1   # hachage plutôt qu'un nouveau tirage : la liste des tirages autorisés reste figée (lint)
		i = int(fposmod(sin(float(_variant_count) * 12.9898) * 43758.5453, 1.0) * float(list.size() - 1))
		if i >= int(_last_variant.get(event_id, -1)):
			i += 1
	_last_variant[event_id] = i
	return list[i]


## Nombre de variantes chargées pour un événement (0 si absent).
func variant_count(event_id: String) -> int:
	return (_streams.get(event_id, []) as Array).size()


func _stop(entry: Dictionary) -> void:
	var p: Node = entry["player"]
	if is_instance_valid(p):
		p.queue_free()
	_active.erase(entry)


func _cleanup() -> void:
	_active = _active.filter(func(a: Dictionary) -> bool: return is_instance_valid(a["player"]))


func voice_count() -> int:
	_cleanup()
	return _active.size()
