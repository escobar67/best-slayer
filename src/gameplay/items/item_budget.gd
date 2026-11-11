extends RefCounted
## Budget de puissance des objets (GDD Objets & raretés F3, F4) — calcul pur sur les données de loot_items.json.
## Couche add/flat : points = valeur / unité. Couche mult (clé « …_x ») : points = 1,5 × |facteur − 1| / |unité|.
## Malus comptés à 50 %. Effets : coût fixe (effect_points).


static func _base_stat(key: String) -> String:
	return key.trim_suffix("_x")


static func stat_points(key: String, value: float, units: Dictionary) -> float:
	var base := _base_stat(key)
	if base == "max_health" and not units.has(base):
		base = "max_health_add"
	if not units.has(base):
		return 0.0
	var unit := float(units.get(key, units[base]))
	var p: float
	if key.ends_with("_x"):
		var gain := (value - 1.0) * signf(unit)   # recharge ×0,8 = gain
		p = 1.5 * gain / absf(unit)
	else:
		p = value / unit
	return p if p >= 0.0 else p * 0.5


static func points(item: Dictionary, budget: Dictionary) -> float:
	var units: Dictionary = budget.get("unit", {})
	var total := 0.0
	for key: String in item.get("stats", {}):
		total += stat_points(key, float(item["stats"][key]), units)
	var effect := str(item.get("special", ""))
	if effect != "":
		total += float((budget.get("effect_points", {}) as Dictionary).get(effect, 0.0))
	return total


static func target(rarity: String, budget: Dictionary) -> float:
	return float((budget.get("rarity_points", {}) as Dictionary).get(rarity, 0.0))


## Écart relatif au budget de la rareté (0 = pile) ; pour un Unique, seul le dépassement compte.
static func deviation(item: Dictionary, budget: Dictionary) -> float:
	var t := target(str(item.get("rarity", "")), budget)
	if t <= 0.0:
		return 0.0
	var p := points(item, budget)
	if str(item.get("rarity", "")) == "unique":
		return maxf(0.0, p - t) / t
	return absf(p - t) / t


static func within_budget(item: Dictionary, budget: Dictionary) -> bool:
	if (budget.get("exempt", []) as Array).has(str(item.get("id", ""))):
		return true
	return deviation(item, budget) <= float(budget.get("tolerance", 0.25)) + 0.0001


## Facteur mult qui vaut `pts` points pour la clé « …_x » (inverse de stat_points).
static func mult_for_points(key: String, pts: float, units: Dictionary) -> float:
	var base := _base_stat(key)
	if base == "max_health":
		base = "max_health_add"
	var unit := float(units.get(key, units.get(base, 0.15)))
	return 1.0 + signf(unit) * pts * absf(unit) / 1.5


## Valeur add/flat qui vaut `pts` points.
static func value_for_points(key: String, pts: float, units: Dictionary) -> float:
	return pts * float(units.get(key, 0.15))
