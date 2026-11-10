extends RefCounted
## Base de données des objets (data/loot_items.json) et tirage des choix de niveau.
## Pour ajouter ou équilibrer un objet : modifie le fichier JSON, pas le code.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const UniqueGenerator := preload("res://src/gameplay/items/unique_generator.gd")
const ITEMS_PATH := "res://assets/data/loot_items.json"
const UNIQUE_SLOT := "__unique__"

static var _unique_counter := 0
## Noms d'Uniques déjà tirés (sans remise, GDD F4) et graine de la partie à laquelle ils appartiennent.
static var _unique_names := {}
static var _unique_match_seed := 0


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
	var fallback := str(all.get("fallback_item", ""))
	var ids := LootOffer.generate(rng, rarities, items, inventory, luck, fallback, count)
	var result: Array = []
	var by_id := {}
	for item: Dictionary in all.get("items", []):
		by_id[str(item["id"])] = item
	for id in ids:
		result.append(generate_unique(inventory) if id == UNIQUE_SLOT else by_id[id])
	while result.size() < count:
		result.append(by_id[fallback] if by_id.has(fallback) else generate_unique(inventory))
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


## Objet UNIQUE (GDD F4) : budget 6 – 8 points, jamais au-dessus d'un légendaire. `inventory` : objets possédés,
## pour exclure les effets dont le joueur a atteint `max_stacks`. Flux `uniques:1` (joueur local).
static func generate_unique(inventory: Dictionary = {}) -> Dictionary:
	var rng = Rng.stream("uniques:1")
	if Rng.master_seed() != _unique_match_seed:
		_unique_match_seed = Rng.master_seed()
		_unique_names = {}
		_unique_counter = 0
	var all := data()
	var stats_data := GameData.get_domain("stats")
	_unique_counter += 1
	var item := UniqueGenerator.generate(rng, all.get("unique_generator", {}), all.get("power_budget", {}),
			stats_data.get("item_stat_map", {}), stats_data.get("stats", {}), 1, _unique_counter, _unique_names,
			_blocked_effects(inventory, all.get("items", [])))
	item["description"] = describe(item["stats"], str(item["special"]))
	return item


## Effets dont le joueur possède déjà `max_stacks` exemplaires (un Unique ne peut pas les dépasser).
static func _blocked_effects(inventory: Dictionary, items: Array) -> Array:
	var out: Array = []
	for item: Dictionary in items:
		var effect := str(item.get("special", ""))
		var cap := int(item.get("max_stacks", 0))
		if effect != "" and cap > 0 and int(inventory.get(str(item["id"]), 0)) >= cap:
			out.append(effect)
	return out


static func describe(item_stats: Dictionary, special: String) -> String:
	var labels: Dictionary = data().get("stat_labels", {})
	var lines: Array[String] = []
	for key: String in item_stats:
		var value := float(item_stats[key])
		var label := str(labels.get(key, key))
		if key.ends_with("_factor"):
			var base_key := key.replace("_factor", "_mult") if key != "max_health_factor" else "max_health_add"
			lines.append("×%.2f %s" % [value, str(labels.get(base_key, base_key))])
		elif key.ends_with("_mult") or key == "crit_chance" or key == "crit_damage":
			lines.append("%+d %% %s" % [roundi(value * 100.0), label])
		else:
			lines.append("%+d %s" % [roundi(value), label])
	if special != "":
		var special_labels: Dictionary = data().get("special_labels", {})
		lines.append(str(special_labels.get(special, special)))
	return "\n".join(lines)
