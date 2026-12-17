extends RefCounted
## Relances d'offres d'objets (GDD Objets & raretés R5, CA-03) : un compteur par joueur (`slot`) pour la partie.
## Instance détenue par MatchServer (serveur qui fait autorité, ADR-0006) ; l'écran de niveau ne fait que la lire
## et lui demander de consommer une relance. Les relances tirent dans le flux `loot_reroll:<slot>` (ADR-0007),
## séparé de `loot:<slot>` : relancer ne change jamais les offres déjà tirées ni les suivantes.

const STREAM_PREFIX := "loot_reroll"

var per_game := 3
var _used := {}  # slot (int) -> relances consommées
## Relances gratuites en réserve par joueur (objet PvP Marchand de la Brèche), dépensées avant les relances de la partie
## et seulement sur une offre de niveau.
var _bonus := {}  # slot (int) -> relances gratuites


func _init(rerolls_per_game: int = 3) -> void:
	reset(rerolls_per_game)


## Remet tous les compteurs à zéro (début de partie, GDD R10 : rien ne persiste).
func reset(rerolls_per_game: int) -> void:
	per_game = maxi(rerolls_per_game, 0)
	_used = {}
	_bonus = {}


## Relances restantes pour un joueur (`with_bonus` : relances gratuites du Marchand de la Brèche comprises).
func remaining(slot: int, with_bonus := true) -> int:
	return maxi(per_game - int(_used.get(slot, 0)), 0) + (bonus(slot) if with_bonus else 0)


## Relances gratuites en réserve du joueur `slot`.
func bonus(slot: int) -> int:
	return int(_bonus.get(slot, 0))


## Ajoute `count` relances gratuites au joueur `slot`, sans dépasser `max_stored` en réserve. Renvoie la réserve.
## Exemple : réserve 1, +1, max 2 → 2 ; réserve 2, +1, max 2 → 2.
func grant_bonus(slot: int, count: int, max_stored: int) -> int:
	_bonus[slot] = clampi(bonus(slot) + maxi(count, 0), 0, maxi(max_stored, 0))
	return bonus(slot)


## `level_offer` faux (récompense de boss) : les relances gratuites ne comptent pas.
func can_reroll(slot: int, level_offer := true) -> bool:
	return remaining(slot, level_offer) > 0


## Consomme une relance (une gratuite d'abord si `level_offer`). Renvoie false (et ne change rien) s'il n'en reste plus.
func consume(slot: int, level_offer := true) -> bool:
	if not can_reroll(slot, level_offer):
		return false
	if level_offer and bonus(slot) > 0:
		_bonus[slot] = bonus(slot) - 1
		return true
	_used[slot] = int(_used.get(slot, 0)) + 1
	return true


## Force le nombre restant (reprise d'une partie suspendue). Borné à [0, per_game] ; réserve gratuite vidée.
func set_remaining(slot: int, value: int) -> void:
	_used[slot] = per_game - clampi(value, 0, per_game)
	_bonus.erase(slot)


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
