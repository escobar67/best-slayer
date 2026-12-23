extends SceneTree
## Références du vrai jeu Godot pour BestSlayer.MatchEffets.GoldenUniques : offres d'une partie avec leurs vrais objets
## Uniques (nom, effet, stats), transformations et Éveils gagnés, stats finales. À relancer si loot_items.json, stats.json
## ou progression.json change, depuis un projet vide relié au dépôt (recette dans progression.golden.gd) :
##   Godot_v4.7.2 --headless --path $P -s unreal/tools/cloud-tests/modules/match_effets.golden.gd
## Écrit unreal/BestSlayer/Source/BestSlayer/Private/Tests/BSMatchEffetsGolden.h.

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const Transformations := preload("res://src/gameplay/items/transformations.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const Rng := preload("res://src/core/rng.gd")
const OUT := "res://unreal/BestSlayer/Source/BestSlayer/Private/Tests/BSMatchEffetsGolden.h"
const HEROES: Array[String] = ["fantassin", "severe", "demain_9", "breche"]
const SEEDS: Array[int] = [1, 7, 42, 987654321]


func _initialize() -> void:
	TranslationServer.set_locale("fr")
	var out: Array[String] = ["// Généré par unreal/tools/cloud-tests/modules/match_effets.golden.gd (vrai Godot 4.7.2) : ne pas modifier.",
		"#pragma once", "#include \"CoreMinimal.h\"", "namespace BSMatchEffetsGolden", "{",
		"struct FRun { const TCHAR* Hero; int64 Seed; const TCHAR* Offers; const TCHAR* Gained; const TCHAR* Stats; };",
		"/** 30 offres par partie. Unique : « id/nom/effet/stat=centièmes+… ». Gained : « rang de l'offre:transformation ». */",
		"inline const FRun Runs[] = {"]
	for hero in HEROES:
		for s in SEEDS:
			out.append(_run(hero, s))
	out.append("};")
	out.append("}")
	var f := FileAccess.open(OUT, FileAccess.WRITE)
	f.store_string("\n".join(out) + "\n")
	f.close()
	print("écrit ", OUT)
	quit()


func _card(it: Dictionary) -> String:
	if str(it["rarity"]) != "unique":
		return str(it["id"])
	var stats: Array[String] = []
	for k: String in it["stats"]:
		stats.append("%s=%d" % [k, roundi(float(it["stats"][k]) * 100.0)])
	return "%s/%s/%s/%s" % [it["id"], it["name"], str(it.get("special", "")), "+".join(stats)]


## Le joueur prend l'Unique quand il y en a un, sinon la carte n % 3 (si elle n'est pas au maximum).
func _run(hero: String, s: int) -> String:
	Rng.begin_match(s)
	var inventory := {}
	var picked: Array = []
	var gained: Array = []
	var said: Array[String] = []
	var block: RefCounted = StatCatalog.create_block()
	var misses := 0
	var offers: Array[String] = []
	for n in 30:
		var boss := n % 6 == 5
		var items: Array = ItemDB.roll_choices(3, inventory, "loot:1", "epique" if boss else "", block.get_stat(&"luck"), hero,
			ItemDB.capped_kit_stats(ItemDB.data(), hero, block), misses)
		if not boss:
			var by_id := {}
			for it: Dictionary in items:
				by_id[str(it["id"])] = it
			misses = 0 if LootOffer.has_good_card(by_id.keys(), by_id) else misses + 1
		offers.append(",".join(items.map(_card)))
		var pick: Dictionary = items[n % 3]
		for it: Dictionary in items:
			if str(it["rarity"]) == "unique":
				pick = it
				break
		if LootOffer.is_maxed(pick, inventory):
			continue
		inventory[pick["id"]] = int(inventory.get(pick["id"], 0)) + 1
		StatCatalog.apply_item(block, pick)
		picked.append(pick)
		for t: Dictionary in Transformations.newly_reached(picked, hero, ItemDB.data(), gained):
			gained.append(str(t["id"]))
			said.append("%d:%s" % [n, t["id"]])
			StatCatalog.apply_item(block, t, {}, Transformations.source(t))
	var stats: Array[String] = []
	for key in ["max_health", "damage_mult", "move_speed_mult", "crit_chance", "luck", "armor", "attack_speed_mult"]:
		stats.append("%s=%d" % [key, roundi(float(block.get_stat(StringName(key))) * 1000.0)])
	return "\t{TEXT(\"%s\"), %d,\n\t\tTEXT(\"%s\"),\n\t\tTEXT(\"%s\"),\n\t\tTEXT(\"%s\")}," % [hero, s, ";".join(offers), ",".join(said), ",".join(stats)]
