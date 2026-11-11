extends RefCounted
## Base de données des objets (data/loot_items.json) et tirage des choix de niveau.
## Pour ajouter ou équilibrer un objet : modifie le fichier JSON, pas le code.

const ItemBudget := preload("res://src/gameplay/items/item_budget.gd")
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
static func roll_choices(count: int, inventory: Dictionary, stream_name := "loot:1", min_rarity := "", luck := 0.0,
		hero_id := "fantassin", excluded_stats: Array = []) -> Array:
	var rng = Rng.stream(stream_name)
	var all: Dictionary = data()
	var rarities: Dictionary = (all.get("rarities", {}) as Dictionary).duplicate(true)
	var keys: Array = LootOffer.RARITIES
	var start := maxi(keys.find(min_rarity), 0) if min_rarity != "" else 0
	for i in start:
		(rarities[keys[i]] as Dictionary)["weight"] = 0
	var items := items_for_hero(all, hero_id)
	if not excluded_stats.is_empty():
		items = items.filter(func(item: Dictionary) -> bool:
			return not excluded_stats.any(func(key): return item.get("stats", {}).has(key)))
	items.append({"id": UNIQUE_SLOT, "rarity": "unique"})
	var ids := LootOffer.generate(rng, rarities, items, inventory, luck, "", count)
	var result: Array = []
	var by_id := {}
	for item: Dictionary in all.get("items", []):
		by_id[str(item["id"])] = item
	for id in ids:
		result.append(generate_unique("uniques:1", hero_id) if id == UNIQUE_SLOT else by_id[id])
	while result.size() < count:
		result.append(generate_unique("uniques:1", hero_id))
	return result


static func items_for_hero(catalog: Dictionary, hero_id: String) -> Array:
	var restrictions: Dictionary = catalog.get("special_heroes", {})
	return (catalog.get("items", []) as Array).filter(func(item: Dictionary) -> bool:
		return str(item.get("hero", hero_id)) == hero_id and _allows_effect(restrictions, str(item.get("special", "")), hero_id))


static func _allows_effect(restrictions: Dictionary, effect: String, hero_id: String) -> bool:
	return str(restrictions.get(effect, hero_id)) == hero_id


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
## GDD Objets F4 : budget B ∈ [6, 8], effet de ≤ 3 points, stat principale en couche mult (60 % du reste),
## stat secondaire en add/flat. Un Unique ne dépasse jamais le budget d'un légendaire.
static func generate_unique(stream_name := "uniques:1", hero_id := "fantassin") -> Dictionary:
	var rng = Rng.stream(stream_name)
	var all := data()
	var gen: Dictionary = all.get("unique_generator", {})
	var budget: Dictionary = all.get("budget", {})
	var units: Dictionary = budget.get("unit", {})
	var effect_points: Dictionary = budget.get("effect_points", {})
	var br: Array = gen.get("budget_range", [6, 8])
	var b := rng.int_range(int(br[0]), int(br[1]))
	var effects: Array = []
	for e: String in gen.get("special_pool", []):
		if _allows_effect(all.get("special_heroes", {}), e, hero_id) and float(effect_points.get(e, 99.0)) <= float(gen.get("max_effect_points", 3)):
			effects.append(e)
	var special := str(rng.pick(effects)) if not effects.is_empty() else ""
	var e_cost := float(effect_points.get(special, 0.0))
	var rest := maxf(0.0, float(b) - e_cost)
	var main_pts := ceilf(float(gen.get("main_mult_share", 0.6)) * rest)
	var second_pts := rest - main_pts
	var item_stats := {}
	var main_key := str(rng.pick(gen.get("main_pool", ["damage_mult_x"])))
	# arrondi au centième vers le moins puissant : le budget n'est jamais dépassé
	var factor := ItemBudget.mult_for_points(main_key, main_pts, units)
	item_stats[main_key] = floorf(factor * 100.0 + 0.0001) / 100.0 if factor >= 1.0 else ceilf(factor * 100.0 - 0.0001) / 100.0
	if second_pts > 0.0:
		var main_base := main_key.trim_suffix("_x")
		var pool: Array = (gen.get("secondary_pool", []) as Array).filter(func(k): return str(k) != main_base and not (main_base == "max_health" and str(k) == "max_health_add"))
		if not pool.is_empty():
			var key := str(rng.pick(pool))
			var v := ItemBudget.value_for_points(key, second_pts, units)
			item_stats[key] = snappedf(v, 0.01) if absf(v) < 5.0 else roundf(v)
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
		if key in ["skill_cooldown_mult", "skill_cooldown_mult_x"]:
			label = "de temps de recharge de la compétence" if key == "skill_cooldown_mult" else "temps de recharge de la compétence"
		if key.ends_with("_x"):
			lines.append("×%s %s" % [String.num(value, 2).replace(".", ","), label])
		elif key.ends_with("_mult") or key == "crit_chance" or key == "crit_damage":
			lines.append("%+d %% %s" % [roundi(value * 100.0), label])
		else:
			lines.append("%+d %s" % [roundi(value), label])
	if special != "":
		var special_labels: Dictionary = data().get("special_labels", {})
		lines.append(str(special_labels.get(special, special)))
	return "\n".join(lines)
