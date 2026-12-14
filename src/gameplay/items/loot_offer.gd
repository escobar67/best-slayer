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
		if is_maxed(item, owned):
			continue
		out.append(item)
	return out


## Vrai si le héros possède déjà le nombre maximal d'exemplaires de `item` (`max_stacks` > 0) : l'objet n'est plus
## proposable ni prenable (GDD Objets & raretés R4). Exemple : {"id": "x", "max_stacks": 1} avec {"x": 1} → vrai.
static func is_maxed(item: Dictionary, owned: Dictionary) -> bool:
	var max_stacks := int(item.get("max_stacks", 0))
	return max_stacks > 0 and int(owned.get(str(item.get("id", "")), 0)) >= max_stacks


## F2 : tire `count` objets distincts. Renvoie un Array d'ids ; complète avec `fallback_id` si besoin.
## `affinity` (GDD R13, F6) : poids par famille pour le héros ({} = tirage uniforme dans la rareté).
static func generate(rng: GameRngScript, rarities: Dictionary, items: Array, owned: Dictionary,
		luck: float, fallback_id: String = "", count: int = 3, affinity: Dictionary = {}) -> Array[String]:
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
		var picked: Variant = rng.pick(of_rarity) if affinity.is_empty() else _pick_by_affinity(rng, of_rarity, affinity)
		if picked != null:
			offer.append(str((picked as Dictionary)["id"]))
	while offer.size() < count and fallback_id != "":
		offer.append(fallback_id)
	return offer


const AFFINITY_MIN := 0.25
const AFFINITY_MAX := 3.0


## F6 : poids d'affinité d'un objet pour le héros (famille absente ou objet sans famille : 1), borné.
static func affinity_weight(item: Dictionary, affinity: Dictionary) -> float:
	var family := str(item.get("family", ""))
	if family == "" or not affinity.has(family):
		return 1.0
	return clampf(float(affinity[family]), AFFINITY_MIN, AFFINITY_MAX)


## Tirage pondéré par l'affinité parmi des objets d'une même rareté (déjà triés par id : déterministe).
static func _pick_by_affinity(rng: GameRngScript, of_rarity: Array, affinity: Dictionary) -> Variant:
	var entries: Array = []
	for item: Dictionary in of_rarity:
		entries.append({"id": str(item["id"]), "weight": roundi(affinity_weight(item, affinity) * 100.0), "item": item})
	var chosen: Variant = rng.pick_weighted(entries)
	return (chosen as Dictionary)["item"] if chosen != null else null


## Carte de kit (GDD Objets & raretés, F2 bis) : garantit qu'une offre montre plus souvent un augment propre au
## héros. Si l'offre n'en contient aucun, avec la probabilité `chance`, une carte dont la rareté possède un augment
## de kit disponible (place tirée au sort) est remplacée par cet augment. La rareté ne change pas : la puissance de l'offre non plus.
## `items` : catalogue déjà filtré pour le héros (un augment de kit porte les clés `hero` et `kit`).
## Exemple : offre [commun, rare, commun], un augment de kit rare disponible, `chance` = 1 → la carte rare est remplacée.
static func ensure_kit_card(rng: GameRngScript, offer: Array[String], items: Array, owned: Dictionary,
		chance: float) -> Array[String]:
	var by_id := {}
	for item: Dictionary in items:
		by_id[str(item.get("id", ""))] = item
	for id in offer:
		if is_kit_item(by_id.get(id, {})):
			return offer
	if chance <= 0.0 or not rng.chance(chance):
		return offer
	# Cartes remplaçables : celles dont la rareté possède un augment de kit disponible. La place est tirée au sort
	# (flux de l'offre) pour que l'augment n'apparaisse pas toujours en première position.
	var slots: Array = []
	for i in offer.size():
		if not by_id.has(offer[i]):
			continue
		var candidates := _kit_candidates(items, owned, offer, i, str((by_id[offer[i]] as Dictionary).get("rarity", "")))
		if not candidates.is_empty():
			slots.append({"index": i, "candidates": candidates})
	if slots.is_empty():
		return offer
	var slot: Dictionary = rng.pick(slots)
	var out: Array[String] = offer.duplicate()
	out[int(slot["index"])] = str((rng.pick(slot["candidates"]) as Dictionary)["id"])
	return out


static func _kit_candidates(items: Array, owned: Dictionary, offer: Array[String], index: int, rarity: String) -> Array:
	var others: Array[String] = offer.duplicate()
	others.remove_at(index)
	var candidates: Array = available_items(items, owned, others).filter(func(it: Dictionary) -> bool:
		return is_kit_item(it) and str(it.get("rarity", "")) == rarity)
	candidates.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return str(a["id"]) < str(b["id"]))
	return candidates


## Vrai pour un augment de kit : un objet réservé à un héros qui déclare la pièce du kit qu'il modifie.
static func is_kit_item(item: Dictionary) -> bool:
	return item.has("hero") and str(item.get("kit", "")) != ""


## Protection contre la malchance (questionnaire du 2026-12-13, « refonte du tirage » ; rapport d'équilibrage PvP § 2.3).
## Rareté « bonne » = rare ou mieux. Vrai si au moins une carte de l'offre l'est.
## Exemple : has_good_card(["a", "b"], {"a": {"rarity": "commun"}, "b": {"rarity": "rare"}}) → vrai.
static func has_good_card(offer: Array, by_id: Dictionary) -> bool:
	for id in offer:
		var rarity := str((by_id.get(id, {}) as Dictionary).get("rarity", ""))
		if RARITIES.find(rarity) >= 1:
			return true
	return false


## Après `threshold` offres de suite sans carte rare ou mieux (`misses`), remplace une carte (place tirée au sort dans le
## flux de l'offre) par un objet disponible rare ou mieux. Sans déclenchement, aucun hasard n'est consommé : les
## offres ordinaires restent identiques. `threshold` ≤ 0 : protection désactivée.
## Exemple : misses = 3, threshold = 3, offre [commun, commun, commun] → une carte devient rare ou mieux.
static func apply_pity(rng: GameRngScript, offer: Array[String], items: Array, owned: Dictionary, misses: int,
		threshold: int) -> Array[String]:
	if threshold <= 0 or misses < threshold or offer.is_empty():
		return offer
	var by_id := {}
	for item: Dictionary in items:
		by_id[str(item.get("id", ""))] = item
	if has_good_card(offer, by_id):
		return offer
	var slot := rng.int_range(0, offer.size() - 1)
	var others: Array[String] = offer.duplicate()
	others.remove_at(slot)
	var candidates: Array = available_items(items, owned, others).filter(func(it: Dictionary) -> bool:
		return RARITIES.find(str(it.get("rarity", ""))) >= 1 and not is_kit_item(it))
	if candidates.is_empty():
		return offer
	candidates.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return str(a["id"]) < str(b["id"]))
	var out: Array[String] = offer.duplicate()
	out[slot] = str((rng.pick(candidates) as Dictionary)["id"])
	return out
