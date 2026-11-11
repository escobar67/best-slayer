extends Node
## Sons (GDD Sons & musique) — service local, purement présentation.
## Joue des événements nommés (assets/data/audio.json) avec variations de hauteur et de volume,
## limite de voix (48) et d'instances par son (4) ; priorité 1 (télégraphes) jamais coupée.
## Le hasard des variations vient de Rng.cosmetic() : aucun flux de gameplay n'avance.

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const SFX_DIR := "res://assets/audio/sfx/"

var cfg := {}
var _streams := {}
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
		var path := SFX_DIR + str((events[id] as Dictionary).get("file", ""))
		if ResourceLoader.exists(path):
			_streams[id] = load(path)


func _ensure_buses() -> void:
	var buses: Dictionary = cfg.get("buses", {})
	for bus_name: String in buses:
		if AudioServer.get_bus_index(bus_name) == -1:
			AudioServer.add_bus()
			var idx := AudioServer.bus_count - 1
			AudioServer.set_bus_name(idx, bus_name)
			AudioServer.set_bus_send(idx, "Master")
		AudioServer.set_bus_volume_db(AudioServer.get_bus_index(bus_name), float(buses[bus_name]))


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
	var player: Node
	var ui := bool(ev.get("ui", false)) or at == null
	if ui:
		var p2 := AudioStreamPlayer.new()
		p2.stream = _streams[event_id]
		player = p2
	else:
		var p3 := AudioStreamPlayer3D.new()
		p3.stream = _streams[event_id]
		p3.unit_size = 8.0
		p3.max_distance = 45.0
		player = p3
	var pv := float(cfg.get("pitch_variation", 0.05))
	var vv := float(cfg.get("volume_variation_db", 2.0))
	player.set("pitch_scale", 1.0 + _cosmetic.randf_range(-pv, pv))
	player.set("volume_db", float(ev.get("volume_db", 0.0)) + _cosmetic.randf_range(-vv, vv) * 0.5)
	player.set("bus", str(ev.get("bus", "Master")) if AudioServer.get_bus_index(str(ev.get("bus", ""))) != -1 else "Master")
	add_child(player)
	if not ui:
		(player as Node3D).global_position = at
	player.call("play")
	player.connect("finished", player.queue_free)
	_active.append({"player": player, "event": event_id, "priority": priority})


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
