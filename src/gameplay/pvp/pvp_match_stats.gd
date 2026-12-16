extends RefCounted
## Bilan d'une partie de Débordement pour l'écran de fin PvP (plan PvP lot 6). Par emplacement : dégâts infligés aux
## héros adverses (bornés à la vie retirée), héros adverses mis à terre, K.O. subis, PV retirés à la Foreuse adverse.
## Par équipe : Rancune dépensée et envois (un envoi se décide pour l'équipe : `request_send`), boss communs remportés.
## Compteurs purs, tenus par le directeur du mode ; les monstres tués restent ceux du serveur
## (`MatchServer.player_stats`).
## Exemple : `var s := PvpMatchStats.new(); s.add_hero_damage(1, 42); s.add_ko(1, 2); s.player(1)["kos"]`

var _hero_damage := {}
var _foreuse_damage := {}
var _kos := {}
var _deaths := {}
var _spent := {"rouge": 0, "bleu": 0}
var _sends := {"rouge": 0, "bleu": 0}
var _bosses := {"rouge": 0, "bleu": 0}


## Dégâts retenus d'un coup du héros de l'emplacement `slot` sur un héros adverse.
func add_hero_damage(slot: int, amount: int) -> void:
	if slot <= 0 or amount <= 0:
		return
	_hero_damage[slot] = int(_hero_damage.get(slot, 0)) + amount


## PV retirés à la Foreuse adverse par le héros de l'emplacement `slot`.
func add_foreuse_damage(slot: int, amount: float) -> void:
	if slot <= 0 or amount <= 0.0:
		return
	_foreuse_damage[slot] = float(_foreuse_damage.get(slot, 0.0)) + amount


## Le héros de `victim_slot` est mis à terre ; `killer_slot` > 0 : par ce héros adverse (0 : monstre, boss, piège).
func add_ko(killer_slot: int, victim_slot: int) -> void:
	if victim_slot > 0:
		_deaths[victim_slot] = int(_deaths.get(victim_slot, 0)) + 1
	if killer_slot > 0 and killer_slot != victim_slot:
		_kos[killer_slot] = int(_kos.get(killer_slot, 0)) + 1


## Envoi accepté de `team` au prix `price` (Rancune).
func add_send(team: String, price: int) -> void:
	if not _sends.has(team):
		return
	_sends[team] = int(_sends[team]) + 1
	_spent[team] = int(_spent[team]) + maxi(price, 0)


## Boss commun remporté par `team` (« » : personne).
func add_boss(team: String) -> void:
	if _bosses.has(team):
		_bosses[team] = int(_bosses[team]) + 1


## Dégâts aux héros adverses du joueur `slot`.
func hero_damage(slot: int) -> int:
	return int(_hero_damage.get(slot, 0))


## Bilan du joueur `slot` : {"hero_damage", "kos" (héros mis à terre), "deaths" (K.O. subis), "foreuse_damage"}.
func player(slot: int) -> Dictionary:
	return {"hero_damage": hero_damage(slot), "kos": int(_kos.get(slot, 0)), "deaths": int(_deaths.get(slot, 0)),
		"foreuse_damage": roundi(float(_foreuse_damage.get(slot, 0.0)))}


## Bilan de l'équipe `team` : {"spent": Rancune dépensée, "sends": envois partis, "bosses": boss communs remportés}.
func team(team_id: String) -> Dictionary:
	return {"spent": int(_spent.get(team_id, 0)), "sends": int(_sends.get(team_id, 0)),
		"bosses": int(_bosses.get(team_id, 0))}


## Vrai tant que rien n'a été compté (partie neuve).
func is_blank() -> bool:
	return _hero_damage.is_empty() and _foreuse_damage.is_empty() and _kos.is_empty() and _deaths.is_empty() \
		and int(_sends["rouge"]) + int(_sends["bleu"]) + int(_bosses["rouge"]) + int(_bosses["bleu"]) == 0
