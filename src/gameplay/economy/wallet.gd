extends RefCounted
## Portefeuille de partie d'un héros (GDD Monnaies & matériaux n° 20, règles 1, 4, 6, 8 ; CA-01, CA-02, CA-04).
## Modèle pur : `{ressource: quantité}`, plafonds et libellés lus dans `currencies.json` (passé au constructeur).
## Il ne tire aucun hasard et ne connaît ni le serveur ni l'interface : c'est `MatchServer` qui fait autorité
## sur les transactions (règle 7) et qui convertit le surplus en XP.
##
## Utilisation :
##   var wallet := Wallet.new(GameData.get_domain("currencies"))   # dotation de départ appliquée
##   var surplus := wallet.earn({"gold": 13, "ferrite": 1})         # {} si rien ne dépasse le plafond
##   var answer := wallet.spend({"gold": 64, "ferrite": 2})         # {"ok": false, "reason": "Il manque 24 or et 1 ferrite"}

var _config := {}
var _amounts := {}
var _earned := {}


func _init(config: Dictionary = {}) -> void:
	_config = config
	reset()


## Identifiants des ressources, dans l'ordre d'affichage (`order` des données).
func ids() -> Array:
	var out: Array = []
	var resources: Dictionary = _config.get("resources", {})
	for id: Variant in _config.get("order", []):
		if resources.has(str(id)):
			out.append(str(id))
	for id: String in resources:
		if not out.has(id):
			out.append(id)
	return out


func has_resource(id: String) -> bool:
	return (_config.get("resources", {}) as Dictionary).has(id)


## Quantité détenue (0 pour une ressource inconnue).
func amount(id: String) -> int:
	return int(_amounts.get(id, 0))


## Plafond de la ressource (règle 4 : Or 9 999, matériaux 99).
func cap(id: String) -> int:
	return int(_info(id).get("cap", 0))


## Nom court utilisé dans les motifs de refus (« or », « ferrite »…).
func short_name(id: String) -> String:
	return str(_info(id).get("short", id))


## Cumul gagné pendant la partie, dotation de départ exclue (statistique « Or gagné », règle 6).
func earned(id: String) -> int:
	return int(_earned.get(id, 0))


## Crédite des gains. Renvoie le surplus `{ressource: quantité}` qui dépasse le plafond (CA-04) : l'appelant
## le convertit en XP. Les quantités négatives ou nulles et les ressources inconnues sont ignorées.
func earn(gains: Dictionary) -> Dictionary:
	var surplus := {}
	for key: Variant in gains:
		var id := str(key)
		var n := int(gains[key])
		if n <= 0 or not has_resource(id):
			continue
		var room := maxi(cap(id) - amount(id), 0)
		var kept := mini(n, room)
		_amounts[id] = amount(id) + kept
		_earned[id] = earned(id) + kept
		if n > kept:
			surplus[id] = n - kept
	return surplus


## XP rendue pour un surplus (règle 4 : « ne jamais perdre de la valeur visible ») : somme de
## quantité × `overflow_xp` de la ressource, arrondie au supérieur.
func overflow_xp(surplus: Dictionary) -> int:
	var total := 0.0
	for key: Variant in surplus:
		total += float(surplus[key]) * float(_info(str(key)).get("overflow_xp", 0.0))
	return ceili(total - 0.0001) if total > 0.0 else 0


func can_afford(costs: Dictionary) -> bool:
	return refusal(costs) == ""


## Motif lisible d'un refus (CA-02, règle 8), ou "" si la dépense est possible.
func refusal(costs: Dictionary) -> String:
	var missing: PackedStringArray = []
	for key: Variant in costs:
		var id := str(key)
		var n := int(costs[key])
		if not has_resource(id):
			return TranslationServer.translate("Ressource inconnue : %s") % id
		if n < 0:
			return TranslationServer.translate("Coût invalide")
		if amount(id) < n:
			missing.append("%d %s" % [n - amount(id), short_name(id)])
	return TranslationServer.translate("Il manque %s") % TranslationServer.translate(" et ").join(missing) if not missing.is_empty() else ""


## Dépense tout ou rien. Renvoie {"ok": bool, "reason": String} ; un refus ne modifie rien.
func spend(costs: Dictionary) -> Dictionary:
	var reason := refusal(costs)
	if reason != "":
		return {"ok": false, "reason": reason}
	for key: Variant in costs:
		_amounts[str(key)] = amount(str(key)) - int(costs[key])
	return {"ok": true, "reason": ""}


## Fixe une quantité (restauration, outils de test), bornée par le plafond.
func set_amount(id: String, value: int) -> void:
	if has_resource(id):
		_amounts[id] = clampi(value, 0, cap(id))


## Début de partie : dotation de départ (`start`), cumul remis à zéro.
func reset() -> void:
	_amounts = {}
	_earned = {}
	var start: Dictionary = _config.get("start", {})
	for id: String in ids():
		_amounts[id] = clampi(int(start.get(id, 0)), 0, cap(id))


## Fin de partie (règle 6, CA-01) : toutes les ressources expirent. Le cumul gagné reste lisible.
func clear() -> void:
	for id: String in ids():
		_amounts[id] = 0


## Quantités détenues, par ressource (copie).
func amounts() -> Dictionary:
	return _amounts.duplicate()


func snapshot() -> Dictionary:
	return {"amounts": _amounts.duplicate(), "earned": _earned.duplicate()}


## Restaure un portefeuille suspendu ; valeurs bornées, ressources inconnues ignorées.
func restore(data: Dictionary) -> void:
	var saved: Dictionary = data.get("amounts", {})
	var saved_earned: Dictionary = data.get("earned", {})
	_earned = {}
	for id: String in ids():
		_amounts[id] = clampi(int(saved.get(id, 0)), 0, cap(id))
		if saved_earned.has(id):
			_earned[id] = maxi(int(saved_earned[id]), 0)


func _info(id: String) -> Dictionary:
	return (_config.get("resources", {}) as Dictionary).get(id, {})
