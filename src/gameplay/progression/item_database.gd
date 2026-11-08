extends RefCounted
## Base de données des objets (data/loot_items.json) et tirage des choix de niveau.
## Pour ajouter ou équilibrer un objet : modifie le fichier JSON, pas le code.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const ITEMS_PATH := "res://assets/data/loot_items.json"
const UNIQUE_SLOT := "__unique__"

static var _unique_counter := 0


static func data() -> Dictionary:
	return GameData.load_json(ITEMS_PATH)


static func rarity_info(rarity: String) -> Dictionary:
	var rarities: Dictionary = data().get("rarities", {})
	return rarities.get(rarity, {"label": rarity, "color": "#ffffff", "weight": 0})


static func special_param(special: String, key: String, default_value: float) -> float:
	var params: Dictionary = data().get("special_params", {})
	var values: Dictionary = params.get(special, {})
	return float(values.get(key, default_value))


## Tire `count` objets différents (GDD Objets & raretés F1, F2) via LootOffer : raretés pondérées et décalées
## par la Chance (`luck`), limites d'exemplaires respectées. min_rarity : rareté minimale (récompense de boss = "epique").
## Les Uniques sont générés au moment où leur rareté est tirée.
static func roll_choices(count: int, inventory: Dictionary, stream_name := "loot:1", min_rarity := "", luck := 0.0) -> Array:
	var rng = Rng.stream(stream_name)
	var all: Dictionary = data()
	var rarities: Dictionary = (all.get("rarities", {}) as Dictionary).duplicate(true)
	var keys: Array = LootOffer.RARITIES
	var start := maxi(keys.find(min_rarity), 0) if min_rarity != "" else 0
	for i in start:
		(rarities[keys[i]] as Dictionary)["weight"] = 0
	var items: Array = (all.get("items", []) as Array).duplicate()
	items.append({"id": UNIQUE_SLOT, "rarity": "unique"})
	var ids := LootOffer.generate(rng, rarities, items, inventory, luck, "", count)
	var result: Array = []
	var by_id := {}
	for item: Dictionary in all.get("items", []):
		by_id[str(item["id"])] = item
	for id in ids:
		result.append(generate_unique() if id == UNIQUE_SLOT else by_id[id])
	while result.size() < count:
		result.append(generate_unique())
	return result


static func _roll_rarity(rng, min_rarity := "") -> String:
	var rarities: Dictionary = data().get("rarities", {})
	var keys: Array = rarities.keys()
	var start := maxi(keys.find(min_rarity), 0) if min_rarity != "" else 0
	var total := 0.0
	for i in range(start, keys.size()):
		total += float((rarities[keys[i]] as Dictionary).get("weight", 0))
	var roll: float = rng.float01() * total
	for i in range(start, keys.size()):
		roll -= float((rarities[keys[i]] as Dictionary).get("weight", 0))
		if roll <= 0.0:
			return str(keys[i])
	return str(keys[start])


## Objet UNIQUE : assemblé au hasard (2-3 stats boostées + 1 effet spécial + nom généré).
static func generate_unique() -> Dictionary:
	var rng = Rng.stream("uniques:1")
	var gen: Dictionary = data().get("unique_generator", {})
	var stat_pool: Dictionary = gen.get("stat_pool", {})
	var keys: Array = stat_pool.keys()
	rng.shuffle(keys)
	var item_stats := {}
	for i in mini(rng.int_range(2, 3), keys.size()):
		var key := str(keys[i])
		var bounds: Array = stat_pool[key]
		var value := rng.range_f(float(bounds[0]), float(bounds[1]))
		item_stats[key] = snappedf(value, 0.01) if absf(value) < 5.0 else roundf(value)
	var special_pool: Array = gen.get("special_pool", [])
	var special := str(rng.pick(special_pool)) if not special_pool.is_empty() else ""
	var prefixes: Array = gen.get("prefixes", ["La Relique"])
	var owners: Array = gen.get("owners", ["personne"])
	_unique_counter += 1
	return {
		"id": "unique_%d" % _unique_counter,
		"name": "%s de %s" % [str(rng.pick(prefixes)), str(rng.pick(owners))],
		"rarity": "unique",
		"stats": item_stats,
		"special": special,
		"max_stacks": 1,
		"description": describe(item_stats, special),
	}


static func describe(item_stats: Dictionary, special: String) -> String:
	var labels: Dictionary = data().get("stat_labels", {})
	var lines: Array[String] = []
	for key: String in item_stats:
		var value := float(item_stats[key])
		var label := str(labels.get(key, key))
		if key.ends_with("_mult") or key == "crit_chance":
			lines.append("%+d %% %s" % [roundi(value * 100.0), label])
		else:
			lines.append("%+d %s" % [roundi(value), label])
	if special != "":
		var special_labels: Dictionary = data().get("special_labels", {})
		lines.append(str(special_labels.get(special, special)))
	return "\n".join(lines)
