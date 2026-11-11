extends RefCounted
## Offres d'objets (GDD Objets & raretés, F1 et F2). Logique pure : le hasard vient d'un GameRng fourni.

const RARITIES: Array[String] = ["commun", "rare", "super_rare", "epique", "legendaire", "unique"]
const GameRngScript := preload("res://src/core/game_rng.gd")
const MAX_TRIES := 12
const LUCK_MAX := 1.0


## F1 : poids ajusté par la Chance. Les poids de base du JSON (55, 28…) sont mis à l'échelle ×10 (550, 280…).
static func rarity_weights(rarities: Dictionary, luck: float) -> Dictionary:
	var l := clampf(luck, 0.0, LUCK_MAX)
	var out := {}
	for i in RARITIES.size():
		var key := RARITIES[i]
		var base := int(round(float(rarities.get(key, {}).get("weight", 0.0)) * 10.0))
		out[key] = int(floor(float(base) * (1.0 + l * float(i)) + 0.5))
	return out


## Objets encore proposables : pas déjà dans l'offre et exemplaires possédés < max_stacks (si borné).
static func available_items(items: Array, owned: Dictionary, in_offer: Array) -> Array:
	var out: Array = []
	var offered_families := {}
	if not in_offer.is_empty():
		for item: Dictionary in items:
			if item.has("family") and item["id"] in in_offer:
				offered_families[item["family"]] = true
	for item: Dictionary in items:
		var id := str(item.get("id", ""))
		if id in in_offer or offered_families.has(item.get("family", "")):
			continue
		var max_stacks := int(item.get("max_stacks", 0))
		if max_stacks > 0 and int(owned.get(id, 0)) >= max_stacks:
			continue
		out.append(item)
	return out


## F2 : tire `count` objets distincts. Renvoie un Array d'ids ; complète avec `fallback_id` si besoin.
static func generate(rng: GameRngScript, rarities: Dictionary, items: Array, owned: Dictionary,
		luck: float, fallback_id: String = "", count: int = 3) -> Array[String]:
	var offer: Array[String] = []
	var tries := 0
	while offer.size() < count and tries < MAX_TRIES:
		tries += 1
		var pool := available_items(items, owned, offer)
		var weights := rarity_weights(rarities, luck)
		var entries: Array = []
		for key in RARITIES:
			var has_item := false
			for item: Dictionary in pool:
				if str(item.get("rarity", "")) == key:
					has_item = true
					break
			entries.append({"id": key, "weight": weights[key] if has_item else 0})
		var chosen: Variant = rng.pick_weighted(entries)
		if chosen == null:
			break
		var of_rarity: Array = pool.filter(func(it: Dictionary) -> bool: return str(it.get("rarity", "")) == str((chosen as Dictionary)["id"]))
		of_rarity.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return str(a["id"]) < str(b["id"]))
		var picked: Variant = rng.pick(of_rarity)
		if picked != null:
			offer.append(str((picked as Dictionary)["id"]))
	while offer.size() < count and fallback_id != "":
		offer.append(fallback_id)
	return offer
