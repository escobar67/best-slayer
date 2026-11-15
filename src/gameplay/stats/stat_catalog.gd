extends RefCounted
## Fabrique des blocs de stats à partir de assets/data/stats.json (ADR-0008) et table de traduction
## des clés d'objets (« damage_mult », « max_health_add »…) vers (stat, couche).

const StatBlock := preload("res://src/gameplay/stats/stat_block.gd")
const GameData := preload("res://src/core/game_data.gd")

const RESIST_TYPES: Array[String] = ["physique", "feu", "foudre", "faille"]


## Crée un bloc. `base_overrides` : {stat: valeur de base} (fiche du héros, de l'ennemi…).
static func create_block(base_overrides: Dictionary = {}, catalog_data: Dictionary = {}) -> RefCounted:
	var data := catalog_data if not catalog_data.is_empty() else GameData.get_domain("stats")
	var catalog := (data.get("stats", {}) as Dictionary).duplicate(true)
	for stat: String in base_overrides:
		if catalog.has(stat):
			(catalog[stat] as Dictionary)["base"] = float(base_overrides[stat])
	return StatBlock.new(catalog)


## Traduit une clé de stat d'objet. Renvoie {"stat": String, "layer": String} ou {} si inconnue.
static func item_target(key: String, catalog_data: Dictionary = {}) -> Dictionary:
	var data := catalog_data if not catalog_data.is_empty() else GameData.get_domain("stats")
	return (data.get("item_stat_map", {}) as Dictionary).get(key, {})


## Pose les modificateurs d'un objet sous la source « item:<id> ». Renvoie le nombre de modificateurs posés.
## `source_override` : source des modificateurs à la place de `item:<id>` (ex. `transfo:bourreau`).
static func apply_item(block: RefCounted, item: Dictionary, catalog_data: Dictionary = {}, source_override := "") -> int:
	var count := 0
	var source := source_override if source_override != "" else "item:%s" % str(item.get("id", "?"))
	var stats: Dictionary = item.get("stats", {})
	for key: String in stats:
		var target := item_target(key, catalog_data)
		if target.is_empty():
			push_error("StatCatalog : stat d'objet inconnue « %s » (objet %s)" % [key, source])
			continue
		if block.add_modifier(StringName(target["stat"]), str(target["layer"]), float(stats[key]), source):
			count += 1
	return count


## Résistances d'un bloc : {type: valeur}.
static func resistances(block: RefCounted) -> Dictionary:
	var out := {}
	for t in RESIST_TYPES:
		out[t] = block.get_stat(StringName("resist_" + t))
	return out
