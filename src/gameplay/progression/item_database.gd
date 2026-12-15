extends RefCounted
## Base de données des objets (data/loot_items.json) et tirage des choix de niveau.
## Pour ajouter ou équilibrer un objet : modifie le fichier JSON, pas le code.

const UniqueGenerator := preload("res://src/gameplay/items/unique_generator.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const Loc := preload("res://src/core/loc.gd")
const ITEMS_PATH := "res://assets/data/loot_items.json"
const UNIQUE_SLOT := "__unique__"



## Domaine « loot_items » de GameData (lecture seule) : le fichier n'est lu qu'une fois, au chargement des données
## (audit point 63). Même texte JSON, donc mêmes objets dans le même ordre que l'ancienne lecture directe.
static func data() -> Dictionary:
	return GameData.get_domain("loot_items")


static func rarity_info(rarity: String) -> Dictionary:
	var rarities: Dictionary = data().get("rarities", {})
	return rarities.get(rarity, {"label": rarity, "color": "#ffffff", "weight": 0})


static func special_param(special: String, key: String, default_value: float) -> float:
	var params: Dictionary = data().get("special_params", {})
	var values: Dictionary = params.get(special, {})
	return float(values.get(key, default_value))


## Tire `count` objets différents (GDD Objets & raretés F1, F2) via LootOffer : raretés pondérées et décalées
## par la Chance (`luck`), limites d'exemplaires respectées. min_rarity : rareté minimale (récompense de boss = "epique").
## Les Uniques sont générés au moment où leur rareté est tirée, tant que l'inventaire en compte moins que
## `unique_generator.max_per_match` (GDD Objets R9, GDD Multijoueur PVE CA-13 ; 0 ou absent = sans limite). Limite
## atteinte : la rareté « unique » n'a plus d'objet (poids nul, mêmes flux), et une offre incomplète est complétée par
## `fallback_item`.
static func roll_choices(count: int, inventory: Dictionary, stream_name := "loot:1", min_rarity := "", luck := 0.0,
		hero_id := "fantassin", excluded_stats: Array = [], pity_misses := 0) -> Array:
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
	var unique_limit := int((all.get("unique_generator", {}) as Dictionary).get("max_per_match", 0))
	var uniques_allowed := unique_limit <= 0 or uniques_owned(inventory) < unique_limit
	if uniques_allowed:
		items.append({"id": UNIQUE_SLOT, "rarity": "unique"})
	var affinity: Dictionary = (all.get("hero_affinity", {}) as Dictionary).get(hero_id, {})
	var ids := LootOffer.generate(rng, rarities, items, inventory, luck, "", count, affinity)
	ids = LootOffer.ensure_kit_card(rng, ids, items, inventory,
		float(GameData.get_domain("progression").get("kit_offer_chance", 0.0)))
	# Protection contre la malchance : après N offres sans rare ou mieux, une carte devient rare ou mieux
	ids = LootOffer.apply_pity(rng, ids, items, inventory, pity_misses,
		int(GameData.get_domain("progression").get("pity_after_offers", 0)))
	var result: Array = []
	var by_id := {}
	for item: Dictionary in all.get("items", []):
		by_id[str(item["id"])] = item
	var uniques := unique_stream(stream_name)
	for id in ids:
		result.append(generate_unique(uniques, hero_id) if id == UNIQUE_SLOT else by_id[id])
	var fallback := str(all.get("fallback_item", ""))
	while result.size() < count:
		if uniques_allowed:
			result.append(generate_unique(uniques, hero_id))
		elif by_id.has(fallback):
			result.append(by_id[fallback])
		else:
			break
	return result


## Nombre d'Uniques possédés dans un inventaire {id: exemplaires} : ids « unique:<emplacement>:<n> » (UniqueGenerator).
## Exemple : {"unique:2:1": 1, "unique:2:3": 1, "frenesie": 4} → 2.
static func uniques_owned(inventory: Dictionary) -> int:
	var n := 0
	for id: Variant in inventory:
		if str(id).begins_with("unique:"):
			n += int(inventory[id])
	return n


## Flux des Uniques qui va avec un flux d'offre : celui du même emplacement (plan multijoueur E05a ; ADR-0007 : un flux
## par emplacement, les Uniques du joueur 2 ne décalent jamais ceux du joueur 1). Sans emplacement : « uniques:1 ».
## Exemples : « loot:1 » → « uniques:1 » (solo, inchangé) ; « loot_reroll:3 » → « uniques:3 » ; « test » → « uniques:1 ».
static func unique_stream(stream_name: String) -> String:
	var slot := int(stream_name.get_slice(":", 1)) if stream_name.contains(":") else 1
	return "uniques:%d" % maxi(slot, 1)


## Clés de stats des augments de kit de `hero_id` qui ne peuvent plus rien apporter : la stat visée est déjà à sa
## borne (plafond pour un bonus, plancher pour une réduction). Sert à ne pas proposer une carte sans effet.
## Exemple : Sévère avec 2 croissants en plus (borne 2) → ["crescent_count_add"].
static func capped_kit_stats(catalog: Dictionary, hero_id: String, block: RefCounted) -> Array:
	var out: Array = []
	if block == null:
		return out
	for item: Dictionary in items_for_hero(catalog, hero_id):
		if not LootOffer.is_kit_item(item):
			continue
		var item_stats: Dictionary = item.get("stats", {})
		for key: String in item_stats:
			var target := StatCatalog.item_target(key)
			if target.is_empty() or out.has(key) or not block.has_stat(StringName(str(target["stat"]))):
				continue
			var bd: Dictionary = block.get_breakdown(StringName(str(target["stat"])))
			if bool(bd["at_floor"]) if float(item_stats[key]) < 0.0 else bool(bd["at_cap"]):
				out.append(key)
	return out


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


## Objet UNIQUE : effet de compétence du héros, stats complémentaires et nom généré.
## Budget B ∈ [6, 8] ; la stat principale reçoit 60 % des points restant après l'effet.
static func generate_unique(stream_name := "uniques:1", hero_id := "fantassin", blocked_effects: Array = []) -> Dictionary:
	var rng := Rng.stream(stream_name)
	var all := data()
	var state := Rng.unique_state(stream_name)
	var blocked := blocked_effects.duplicate()
	for effect: String in all.get("special_heroes", {}):
		if not _allows_effect(all["special_heroes"], effect, hero_id):
			blocked.append(effect)
	state["count"] = int(state["count"]) + 1
	var slot := int(stream_name.get_slice(":", 1))
	var catalog := GameData.get_domain("stats")
	var item := UniqueGenerator.generate(rng, all.get("unique_generator", {}), all.get("budget", {}),
		catalog["item_stat_map"], catalog["stats"], slot, int(state["count"]), state["names"], blocked, hero_id)
	item["description"] = describe(item["stats"], item["special"])
	return item


static func _t(msgid: String) -> String:
	return TranslationServer.translate(msgid)


static func describe(item_stats: Dictionary, special: String) -> String:
	var labels: Dictionary = data().get("stat_labels", {})
	var lines: Array[String] = []
	for key: String in item_stats:
		var value := float(item_stats[key])
		var label := str(labels.get(key, key))
		if key in ["skill_cooldown_mult", "skill_cooldown_mult_x"]:
			label = _t("de temps de recharge de la compétence") if key == "skill_cooldown_mult" else _t("temps de recharge de la compétence")
		if key.ends_with("_x") or key.ends_with("_factor"):
			lines.append("×%s %s" % [Loc.decimal(String.num(value, 2)), label])
		elif key.ends_with("_mult") or key == "crit_chance" or key == "crit_damage":
			lines.append("%+d%s %s" % [roundi(value * 100.0), Loc.percent_sign(), label])
		else:
			lines.append("%+d %s" % [roundi(value), label])
	if special != "":
		var special_labels: Dictionary = data().get("special_labels", {})
		lines.append(str(special_labels.get(special, special)))
	return "\n".join(lines)
