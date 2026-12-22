extends SceneTree
## Sorties de référence du vrai jeu Godot pour les tests BestSlayer.Progression.Golden* : offres entières de plusieurs
## parties, butin et mutateurs. À relancer si loot_items.json, progression.json, currencies.json ou mutators.json change,
## depuis un projet vide relié au dépôt (sans import ni autoload) :
##   P=$(mktemp -d); printf 'config_version=5\n' > $P/project.godot; for d in src assets unreal; do ln -s "$PWD/$d" $P/$d; done
##   Godot_v4.7.2 --headless --path $P -s unreal/tools/cloud-tests/modules/progression.golden.gd
## Écrit unreal/BestSlayer/Source/BestSlayer/Private/Tests/BSProgressionGolden.h.

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const DropTables := preload("res://src/gameplay/economy/drop_tables.gd")
const MutatorDraw := preload("res://src/gameplay/mutators/mutator_draw.gd")
const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const OUT := "res://unreal/BestSlayer/Source/BestSlayer/Private/Tests/BSProgressionGolden.h"
const HEROES: Array[String] = ["fantassin", "severe", "demain_9", "breche"]
const SEEDS: Array[int] = [1, 42, 987654321, -7]


func _initialize() -> void:
	var out: Array[String] = ["// Généré par unreal/tools/cloud-tests/modules/progression.golden.gd (vrai Godot 4.7.2) : ne pas modifier.",
		"#pragma once", "#include \"CoreMinimal.h\"", "namespace BSProgressionGolden", "{",
		"struct FRun { const TCHAR* Hero; int64 Seed; const TCHAR* Offers; const TCHAR* Stats; };",
		"/** 24 offres par partie : ids séparés par « , », offres par « ; » (Unique : « unique:1:n »). Règle dans BSProgressionTest.cpp. */",
		"inline const FRun Runs[] = {"]
	for hero in HEROES:
		for s in SEEDS:
			out.append(_run(hero, s))
	out.append("};")
	out.append("struct FDrop { const TCHAR* Source; int32 Wave; const TCHAR* Affix; double Luck; int32 Heroes; const TCHAR* Gains; };")
	out.append("/** Tirés à la suite dans « drops:2 », graine 42. */")
	out.append("inline const FDrop Drops[] = {")
	Rng.begin_match(42)
	var cfg: Dictionary = GameData.get_domain("currencies")
	var i := 0
	for heroes in [1, 2, 4]:
		for turn in 6:
			for src in [["normal", ""], ["elite", "blinde"], ["elite", "rapide"], ["boss", ""], ["short_wave", ""], ["chest", ""]]:
				i += 1
				var luck := 0.25 * float(i % 5)
				var div := 1.0 + 0.6 * float(heroes - 1) if src[0] in ["normal", "elite"] else 1.0
				var g: Dictionary = DropTables.roll(cfg, src[0], {"wave": i % 9, "affix": src[1], "luck": luck, "divisor": div}, Rng.stream("drops:2"))
				var parts: Array[String] = []
				for k: String in g:
					parts.append("%s=%d" % [k, g[k]])
				out.append("\t{TEXT(\"%s\"), %d, TEXT(\"%s\"), %.2f, %d, TEXT(\"%s\")}," % [src[0], i % 9, src[1], luck, heroes, ",".join(parts)])
	out.append("};")
	out.append("struct FDraw { int64 Seed; const TCHAR* Mode; const TCHAR* Ids; };")
	out.append("inline const FDraw Draws[] = {")
	for s in range(1, 41):
		for mode in ["complete", "tranche"]:
			Rng.begin_match(s)
			out.append("\t{%d, TEXT(\"%s\"), TEXT(\"%s\")}," % [s, mode, ",".join(MutatorDraw.draw(GameData.get_domain("mutators"), mode, Rng.stream("mutators")))])
	out.append("};")
	out.append("}")
	var f := FileAccess.open(OUT, FileAccess.WRITE)
	f.store_string("\n".join(out) + "\n")
	f.close()
	print("écrit ", OUT, " (", out.size(), " lignes)")
	quit()


## Une partie : 24 offres. Offre n (à partir de 0) : récompense de boss si n % 6 == 5 ; relancée si n % 7 == 3 ; le joueur
## prend la carte n % 3 (si elle n'est pas au maximum). Graine 42 : Chance de 0,3 au départ. Ses stats changent la Chance et les augments au plafond.
func _run(hero: String, s: int) -> String:
	Rng.begin_match(s)
	var inventory := {}
	var block: RefCounted = StatCatalog.create_block()
	if s == 42:
		block.add_modifier(&"luck", "flat", 0.3, "essai")
	var misses := 0
	var offers: Array[String] = []
	for n in 24:
		var boss := n % 6 == 5
		var items: Array = []
		for stream in (["loot:1", "loot_reroll:1"] if n % 7 == 3 else ["loot:1"]):
			items = ItemDB.roll_choices(3, inventory, stream, "epique" if boss else "", block.get_stat(&"luck"), hero,
				ItemDB.capped_kit_stats(ItemDB.data(), hero, block), misses)
			if not boss:
				var by_id := {}
				for it: Dictionary in items:
					by_id[str(it["id"])] = it
				misses = 0 if LootOffer.has_good_card(by_id.keys(), by_id) else misses + 1
			offers.append(",".join(items.map(func(it: Dictionary) -> String: return str(it["id"]))))
		var pick: Dictionary = items[n % 3]
		if LootOffer.is_maxed(pick, inventory):
			continue
		inventory[pick["id"]] = int(inventory.get(pick["id"], 0)) + 1
		if str(pick["rarity"]) != "unique":
			StatCatalog.apply_item(block, pick)
	var stats: Array[String] = []
	for key in ["max_health", "damage_mult", "move_speed_mult", "crit_chance", "luck", "skill_cooldown_mult", "armor"]:
		if block.has_stat(StringName(key)):
			stats.append("%s=%.4f" % [key, block.get_stat(StringName(key))])
	return "\t{TEXT(\"%s\"), %d,\n\t\tTEXT(\"%s\"),\n\t\tTEXT(\"%s\")}," % [hero, s, ";".join(offers), ",".join(stats)]
