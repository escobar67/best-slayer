extends RefCounted
## Registre des offres d'objets côté serveur (GDD Écran d'amélioration R6, R10 ; Objets & raretés R4, R11 ; ADR-0006).
## Logique pure détenue par MatchServer : chaque offre tirée reçoit un identifiant ; un choix n'est accepté qu'une fois,
## pour la bonne offre, le bon joueur et un index de carte valide. Un double envoi est refusé (« already_resolved »).

## offer_id -> {"slot": int, "items": Array, "resolved": bool, "boss": bool, "level": int}
var _offers := {}
var _next_id := 1
## Offres ouvertes par emplacement (toutes, et récompenses seules) : lues à chaque image par l'interface, tenues à jour
## à l'enregistrement, au choix et à l'annulation (pas de parcours du registre).
var _open_by_slot := {}
var _boss_by_slot := {}


## Invité réseau (plan multijoueur E16a) : range l'offre `offer_id` tirée PAR L'HÔTE (même identifiant des deux côtés).
## Déjà connue et encore ouverte : ses cartes sont remplacées (relance ou carte refaite par l'hôte).
func adopt(offer_id: int, slot: int, items: Array, boss: bool = false, level: int = 0) -> void:
	if offer_id <= 0:
		return
	if _offers.has(offer_id):
		replace(slot, offer_id, items)
		return
	_offers[offer_id] = {"slot": slot, "items": items.duplicate(), "resolved": false, "boss": boss, "level": level}
	_count(slot, boss, 1)
	_next_id = maxi(_next_id, offer_id + 1)


## Enregistre une offre tirée pour `slot` ; renvoie son identifiant (> 0). `level` : niveau atteint qui l'a donnée
## (0 pour une récompense de boss, de Faille ou d'Autel), pour le titre « NIVEAU 7 » d'une offre mise en réserve.
func register(slot: int, items: Array, boss: bool = false, level: int = 0) -> int:
	var id := _next_id
	_next_id += 1
	_offers[id] = {"slot": slot, "items": items.duplicate(), "resolved": false, "boss": boss, "level": level}
	_count(slot, boss, 1)
	return id


func _count(slot: int, boss: bool, step: int) -> void:
	_open_by_slot[slot] = int(_open_by_slot.get(slot, 0)) + step
	if boss:
		_boss_by_slot[slot] = int(_boss_by_slot.get(slot, 0)) + step


## Niveau qui a donné l'offre (0 si inconnue ou récompense).
func level_of(offer_id: int) -> int:
	return int((_offers.get(offer_id, {}) as Dictionary).get("level", 0))


## Réserve d'un joueur (GDD Multijoueur PVE, Améliorations, règle 3) : ses offres ouvertes, récompenses (boss, Faille,
## Autel) d'abord, puis montées de niveau, chacune dans l'ordre de tirage.
## Exemple : offres 1 (niveau 2), 2 (boss), 3 (niveau 3) → [2, 1, 3].
func queue(slot: int) -> Array[int]:
	var bosses: Array[int] = []
	var levels: Array[int] = []
	for id: int in open_offers(slot):
		if bool(_offers[id]["boss"]):
			bosses.append(id)
		else:
			levels.append(id)
	bosses.append_array(levels)
	return bosses


## Nombre d'offres ouvertes d'un joueur (compteur tenu à jour : lu à chaque image par l'interface sans parcours).
func open_count(slot: int, boss_only: bool = false) -> int:
	return int((_boss_by_slot if boss_only else _open_by_slot).get(slot, 0))


func has_offer(offer_id: int) -> bool:
	return _offers.has(offer_id)


## Objets de l'offre (copie), [] si inconnue.
func items(offer_id: int) -> Array:
	return ((_offers.get(offer_id, {}) as Dictionary).get("items", []) as Array).duplicate()


func is_boss(offer_id: int) -> bool:
	return bool((_offers.get(offer_id, {}) as Dictionary).get("boss", false))


## Raison du refus d'une action sur l'offre ("" = acceptable).
func refusal(slot: int, offer_id: int) -> String:
	if not _offers.has(offer_id):
		return "unknown_offer"
	var o: Dictionary = _offers[offer_id]
	if int(o["slot"]) != slot:
		return "wrong_slot"
	if bool(o["resolved"]):
		return "already_resolved"
	return ""


## Valide un choix. Renvoie {"ok": bool, "reason": String, "item": Dictionary}. Un choix accepté résout l'offre.
func choose(slot: int, offer_id: int, index: int) -> Dictionary:
	var reason := refusal(slot, offer_id)
	if reason == "":
		var list: Array = _offers[offer_id]["items"]
		if index < 0 or index >= list.size():
			reason = "bad_index"
	if reason != "":
		return {"ok": false, "reason": reason, "item": {}}
	_offers[offer_id]["resolved"] = true
	_count(slot, bool(_offers[offer_id]["boss"]), -1)
	return {"ok": true, "reason": "", "item": (_offers[offer_id]["items"] as Array)[index]}


## Remplace les objets d'une offre encore ouverte (relance). Renvoie false si l'offre n'est pas modifiable.
func replace(slot: int, offer_id: int, new_items: Array) -> bool:
	if refusal(slot, offer_id) != "":
		return false
	_offers[offer_id]["items"] = new_items.duplicate()
	return true


## Offres ouvertes (non résolues) d'un joueur, dans l'ordre de tirage.
func open_offers(slot: int) -> Array[int]:
	var out: Array[int] = []
	for id: int in _offers:
		var o: Dictionary = _offers[id]
		if int(o["slot"]) == slot and not bool(o["resolved"]):
			out.append(id)
	out.sort()
	return out


## Fin de partie : toutes les offres ouvertes sont annulées sans choix (Edge Cases).
func cancel_all() -> void:
	for id: int in _offers:
		_offers[id]["resolved"] = true
	_open_by_slot.clear()
	_boss_by_slot.clear()


## Un joueur quitte la partie (abandon en coop, plan multijoueur E06b) : ses offres ouvertes sont annulées sans choix.
func cancel_slot(slot: int) -> void:
	for id: int in open_offers(slot):
		_offers[id]["resolved"] = true
	_open_by_slot.erase(slot)
	_boss_by_slot.erase(slot)
