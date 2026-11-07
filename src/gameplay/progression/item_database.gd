extends RefCounted
## Base de données des objets (data/loot_items.json) et tirage des choix de niveau.
## Pour ajouter ou équilibrer un objet : modifie le fichier JSON, pas le code.

const GameData := preload("res://src/core/game_data.gd")
const ITEMS_PATH := "res://assets/data/loot_items.json"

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


## Tire `count` objets différents, en respectant les raretés et les limites d'exemplaires.
static func roll_choices(count: int, inventory: Dictionary) -> Array:
	var items: Array = data().get("items", [])
	var result: Array = []
	var used := {}
	var guard := 0
	while result.size() < count and guard < 300:
		guard += 1
		var rarity := _roll_rarity()
		if rarity == "unique":
			result.append(generate_unique())
			continue
		var pool: Array = []
		for item: Dictionary in items:
			var id := str(item.get("id", ""))
			if str(item.get("rarity", "")) != rarity or used.has(id):
				continue
			if int(inventory.get(id, 0)) >= int(item.get("max_stacks", 99)):
				continue
			pool.append(item)
		if pool.is_empty():
			continue
		var picked: Dictionary = pool.pick_random()
		used[str(picked["id"])] = true
		result.append(picked)
	return result


static func _roll_rarity() -> String:
	var rarities: Dictionary = data().get("rarities", {})
	var total := 0.0
	for key: String in rarities:
		total += float((rarities[key] as Dictionary).get("weight", 0))
	var roll := randf() * total
	for key: String in rarities:
		roll -= float((rarities[key] as Dictionary).get("weight", 0))
		if roll <= 0.0:
			return key
	return "commun"


## Objet UNIQUE : assemblé au hasard (2-3 stats boostées + 1 effet spécial + nom généré).
static func generate_unique() -> Dictionary:
	var gen: Dictionary = data().get("unique_generator", {})
	var stat_pool: Dictionary = gen.get("stat_pool", {})
	var keys: Array = stat_pool.keys()
	keys.shuffle()
	var item_stats := {}
	for i in mini(randi_range(2, 3), keys.size()):
		var key := str(keys[i])
		var bounds: Array = stat_pool[key]
		var value := randf_range(float(bounds[0]), float(bounds[1]))
		item_stats[key] = snappedf(value, 0.01) if absf(value) < 5.0 else roundf(value)
	var special_pool: Array = gen.get("special_pool", [])
	var special := str(special_pool.pick_random()) if not special_pool.is_empty() else ""
	var prefixes: Array = gen.get("prefixes", ["La Relique"])
	var owners: Array = gen.get("owners", ["personne"])
	_unique_counter += 1
	return {
		"id": "unique_%d" % _unique_counter,
		"name": "%s de %s" % [str(prefixes.pick_random()), str(owners.pick_random())],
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
		if key.ends_with("_mult") or key == "crit_chance" or key == "armor":
			lines.append("%+d %% %s" % [roundi(value * 100.0), label])
		else:
			lines.append("%+d %s" % [roundi(value), label])
	if special != "":
		var special_labels: Dictionary = data().get("special_labels", {})
		lines.append(str(special_labels.get(special, special)))
	return "\n".join(lines)
