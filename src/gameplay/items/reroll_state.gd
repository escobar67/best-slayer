extends RefCounted
## Relances d'offres d'objets (GDD Objets & raretés R5, CA-03) : un compteur par joueur (`slot`) pour la partie.
## Instance détenue par MatchServer (serveur qui fait autorité, ADR-0006) ; l'écran de niveau ne fait que la lire
## et lui demander de consommer une relance. Les relances tirent dans le flux `loot_reroll:<slot>` (ADR-0007),
## séparé de `loot:<slot>` : relancer ne change jamais les offres déjà tirées ni les suivantes.

const STREAM_PREFIX := "loot_reroll"

var per_game := 3
var _used := {}  # slot (int) -> relances consommées


func _init(rerolls_per_game: int = 3) -> void:
	reset(rerolls_per_game)


## Remet tous les compteurs à zéro (début de partie, GDD R10 : rien ne persiste).
func reset(rerolls_per_game: int) -> void:
	per_game = maxi(rerolls_per_game, 0)
	_used = {}


## Relances restantes pour un joueur.
func remaining(slot: int) -> int:
	return maxi(per_game - int(_used.get(slot, 0)), 0)


func can_reroll(slot: int) -> bool:
	return remaining(slot) > 0


## Consomme une relance. Renvoie false (et ne change rien) quand il n'en reste plus.
func consume(slot: int) -> bool:
	if not can_reroll(slot):
		return false
	_used[slot] = int(_used.get(slot, 0)) + 1
	return true


## Force le nombre restant (reprise d'une partie suspendue). Borné à [0, per_game].
func set_remaining(slot: int, value: int) -> void:
	_used[slot] = per_game - clampi(value, 0, per_game)


## Nom du flux de hasard d'une relance pour ce joueur.
static func stream_key(slot: int) -> String:
	return "%s:%d" % [STREAM_PREFIX, slot]


func snapshot() -> Dictionary:
	var used := {}
	for slot: int in _used:
		used[str(slot)] = int(_used[slot])
	return {"per_game": per_game, "used": used}


func restore(data: Dictionary) -> void:
	per_game = int(data.get("per_game", per_game))
	_used = {}
	var used: Dictionary = data.get("used", {})
	for key: String in used:
		_used[int(key)] = int(used[key])
