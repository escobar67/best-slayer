extends RefCounted
## Budget de puissance des objets (GDD Objets & raretés F3, CA-05, CA-06). Logique pure.
## Réglages : `loot_items.json` → `power_budget` ; traduction clé d'objet → (stat, couche) : `stats.json` →
## `item_stat_map`. Un point vaut `stat_units[clé]` en couche add/flat (unité négative = la stat baisse quand
## c'est un bonus, ex. recharges). Couche mult : points = mult_weight × |facteur − 1| / (unité / base de la stat).
## Malus (valeur dans le mauvais sens) : comptés à `malus_weight` et soustraits.

const RARITY_ORDER: Array[String] = ["commun", "rare", "super_rare", "epique", "legendaire"]


## Points d'une valeur de stat d'objet. `stat_map` : item_stat_map ; `stats` : catalogue des stats (pour la base).
static func stat_points(key: String, value: float, budget: Dictionary, stat_map: Dictionary, stats: Dictionary) -> float:
	var target: Dictionary = stat_map.get(key, {})
	var layer := str(target.get("layer", "add"))
	var stat := str(target.get("stat", key))
	var units: Dictionary = budget.get("stat_units", {})
	# Les clés *_factor (couche mult) se mesurent avec l'unité de la clé add/flat de la même stat.
	var unit := float(units.get(key, units.get(_unit_key_for(stat, units, stat_map), 0.0)))
	if is_zero_approx(unit):
		return 0.0
	var raw: float
	var signed_gain: float
	if layer == "mult":
		var base := float((stats.get(stat, {}) as Dictionary).get("base", 1.0))
		var rel_unit := unit / base if not is_zero_approx(base) else unit
		raw = float(budget.get("mult_weight", 1.5)) * absf(value - 1.0) / absf(rel_unit)
		signed_gain = (value - 1.0) * signf(unit)
	else:
		raw = absf(value) / absf(unit)
		signed_gain = value * signf(unit)
	if signed_gain < 0.0:
		return -raw * float(budget.get("malus_weight", 0.5))
	return raw


## Points d'un objet (stats + effet spécial).
static func item_points(item: Dictionary, budget: Dictionary, stat_map: Dictionary, stats: Dictionary) -> float:
	var total := 0.0
	var item_stats: Dictionary = item.get("stats", {})
	for key: String in item_stats:
		total += stat_points(key, float(item_stats[key]), budget, stat_map, stats)
	var effect := str(item.get("special", item.get("effect", "")))
	if effect != "":
		total += float((budget.get("effect_points", {}) as Dictionary).get(effect, 0.0))
	return total


## Budget cible d'une rareté (Unique : borne haute = un légendaire).
static func target(rarity: String, budget: Dictionary) -> float:
	if rarity == "unique":
		return float((budget.get("unique_points", [6, 8]) as Array)[1])
	return float((budget.get("rarity_points", {}) as Dictionary).get(rarity, 0.0))


## Vrai si `points` respecte le budget de la rareté. Commun → légendaire : ±tolérance.
## Unique : entre unique_points[0] × (1 − tolérance) et le budget d'un légendaire, sans tolérance au-dessus.
static func within_budget(points: float, rarity: String, budget: Dictionary) -> bool:
	var tol := float(budget.get("tolerance", 0.25))
	if rarity == "unique":
		var lo := float((budget.get("unique_points", [6, 8]) as Array)[0]) * (1.0 - tol)
		return points >= lo - 0.0001 and points <= target("legendaire", budget) + 0.0001
	var t := target(rarity, budget)
	return absf(points - t) <= t * tol + 0.0001


## Observations : objets du catalogue hors budget. Renvoie [{id, rarity, points, target}].
static func out_of_budget(items: Array, budget: Dictionary, stat_map: Dictionary, stats: Dictionary) -> Array:
	var out: Array = []
	for item: Dictionary in items:
		var rarity := str(item.get("rarity", ""))
		var points := item_points(item, budget, stat_map, stats)
		if not within_budget(points, rarity, budget):
			out.append({"id": str(item.get("id", "")), "rarity": rarity, "points": points, "target": target(rarity, budget)})
	return out


static func _unit_key_for(stat: String, units: Dictionary, stat_map: Dictionary) -> String:
	for key: String in stat_map:
		var t: Dictionary = stat_map[key]
		if str(t.get("stat", "")) == stat and str(t.get("layer", "")) != "mult" and units.has(key):
			return key
	return ""
