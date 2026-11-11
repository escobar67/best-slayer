extends RefCounted

const IDS := ["fantassin", "breche", "severe", "demain_9"]
const COLORS := {
	"fantassin": Color(0.25, 0.95, 0.85),
	"breche": Color(0.70, 0.39, 1.0),
	"severe": Color(1.0, 0.36, 0.15),
	"demain_9": Color(0.72, 0.46, 1.0),
}
const GameData := preload("res://src/core/game_data.gd")
const MODELS := {
	"breche": preload("res://assets/models/characters/chr_breche.tscn"),
	"severe": preload("res://assets/models/characters/chr_severe_prototype.glb"),
	"demain_9": preload("res://assets/models/characters/chr_demain_9.tscn"),
}
const HIT_SOUNDS := {"breche": "breche_coup", "severe": "severe_coup", "demain_9": "demain_coup"}


static func valid_id(id: String) -> String:
	return id if id in IDS else "fantassin"


static func data(id: String) -> Dictionary:
	return GameData.get_domain("hero_%s" % valid_id(id))


