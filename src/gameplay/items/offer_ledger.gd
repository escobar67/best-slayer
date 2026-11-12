extends RefCounted
## Registre des offres d'objets côté serveur (GDD Écran d'amélioration R6, R10 ; Objets & raretés R4, R11 ; ADR-0006).
## Logique pure détenue par MatchServer : chaque offre tirée reçoit un identifiant ; un choix n'est accepté qu'une fois,
## pour la bonne offre, le bon joueur et un index de carte valide. Un double envoi est refusé (« already_resolved »).

## offer_id -> {"slot": int, "items": Array, "resolved": bool, "boss": bool}
var _offers := {}
var _next_id := 1


## Enregistre une offre tirée pour `slot` ; renvoie son identifiant (> 0).
func register(slot: int, items: Array, boss: bool = false) -> int:
	var id := _next_id
	_next_id += 1
	_offers[id] = {"slot": slot, "items": items.duplicate(), "resolved": false, "boss": boss}
	return id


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
