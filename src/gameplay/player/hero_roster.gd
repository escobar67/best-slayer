extends RefCounted

const IDS := ["fantassin", "breche", "severe", "demain_9"]
const COLORS := {
	"fantassin": Color(0.25, 0.95, 0.85),
	"breche": Color(0.70, 0.39, 1.0),
	"severe": Color(1.0, 0.36, 0.15),
	"demain_9": Color(0.86, 0.9, 0.97),   # blanc argenté (choix de Juan David, 2026-11-22 : ne plus confondre avec le violet de Brèche)
}
const GameData := preload("res://src/core/game_data.gd")
## Modèles des héros du roster : **version retenue**, les modèles Tripo (décision de Juan David ; PR 256-258 et 261,
## design/art/pipeline-tripo.md). Brèche a un squelette Mixamo, clips cuits par tools/art/cuire_heros_tripo.gd. Rendu
## harmonisé et liseré d'accent : bloc `look` de chaque héros (design/art/art-bible.md § 5, src/vfx/hero_accent.gd).
## Le Fantassin passe par `tripo_swap.gd`. Repli de dépannage seulement : remettre la scène de `LEGACY_MODELS`.
const MODELS := {
	"breche": preload("res://assets/models/characters/chr_breche_tripo.tscn"),
	"severe": preload("res://assets/models/characters/chr_severe_tripo.tscn"),
	"demain_9": preload("res://assets/models/characters/chr_demain_9_tripo.tscn"),
}
## Anciens modèles (squelettes de 15 à 17 os), sources de la cuisson des clips Tripo.
const LEGACY_MODELS := {
	"breche": "res://assets/models/characters/chr_breche.tscn",
	"severe": "res://assets/models/characters/chr_severe.tscn",
	"demain_9": "res://assets/models/characters/chr_demain_9.tscn",
}
const HIT_SOUNDS := {"breche": "breche_coup", "severe": "severe_coup", "demain_9": "demain_coup"}


static func valid_id(id: String) -> String:
	return id if id in IDS else "fantassin"


static func data(id: String) -> Dictionary:
	return GameData.get_domain("hero_%s" % valid_id(id))


## Échelle du modèle visible du héros (`<héros>.json > stature > scale`, 1 par défaut) : tailles variées et voulues
## (demande de Juan David, 2026-12-19). Présentation seule : capsule, portées et caméra ne changent pas.
static func model_scale(id: String) -> float:
	return clampf(float((data(id).get("stature", {}) as Dictionary).get("scale", 1.0)), 0.5, 1.5)


