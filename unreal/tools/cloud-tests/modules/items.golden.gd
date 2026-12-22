# Produit les références de BSItemsGodotGolden.h : godot --headless --path <projet> -s items.golden.gd (Godot 4.7.2).
extends SceneTree
const GameData := preload("res://src/core/game_data.gd")
const Uniq := preload("res://src/gameplay/items/unique_generator.gd")
const Budget := preload("res://src/gameplay/items/item_budget.gd")
const Ench := preload("res://src/gameplay/items/enchantments.gd")
const Rng := preload("res://src/core/game_rng.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const Wallet := preload("res://src/gameplay/economy/wallet.gd")
const Forge := preload("res://src/gameplay/match/run_forge.gd")
var DB: GDScript
func _init() -> void:
	TranslationServer.set_locale("fr")
	GameData.load_all()
	print("STATE ", GameData.get_state(), " ", GameData.get_errors())
	DB = load("res://src/gameplay/progression/item_database.gd")
	var all := GameData.get_domain("loot_items")
	for r in 6: 
		var g := Rng.new(12345); 
		if r == 0: print("RNG ", g._rng.randi(), " ", g._rng.randi(), " ", g.int_range(0, 9))
	for hero in ["fantassin", "breche", "severe", "demain_9"]:
		for sd in range(1, 4): seq(all, hero, sd, 8)
	seq(all, "severe", 77, 70)
	for it in all["items"]: print("B|%s|%.6f|%.6f|%d" % [it["id"], Budget.points(it, all["budget"]), Budget.deviation(it, all["budget"]), int(Budget.within_budget(it, all["budget"]))])
	for sd in range(1, 13):
		var g := Rng.new(sd)
		print("E|%d|%s|%s" % [sd, ",".join(Ench.draw(g)), ",".join(Ench.draw(g, {}, "inconnue"))])
	for r in 7: print("C|%d|%d|%d" % [r, Forge.cost_at(r)["gold"], Forge.cost_at(r)["ferrite"]])
	for hero in ["fantassin", "breche", "severe", "demain_9"]:
		var f := Forge.new(Wallet.new(GameData.get_domain("currencies")))
		f.gold = 9999; f.ferrite = 99; f.bones = 99
		var block := StatCatalog.create_block()
		for t in Forge.hero_forge(hero)["tracks"]: f.purchase("track:" + str(t["id"]), hero)
		var t0 := "track:" + str(Forge.hero_forge(hero)["tracks"][0]["id"])
		f.purchase("tranchant", hero); f.purchase(t0, hero); f.purchase("resonance", hero)
		f.enchants = {"lame_aiguisee": {"id": "braise", "rarity": "commun"}, "x": {"id": "seve_vive", "rarity": "rare"}}
		f.apply(block, hero)
		f.apply(block, hero)
		var line := "F|%s|%d|%d|%d|%d" % [hero, f.rank, f.gold, f.ferrite, f.bones]
		for s in ["sword_reach_mult","skill_damage_mult","recall_cut_mult","armor","rempart_range_mult","rempart_guard_mult","crescent_count_add","shard_count_add","braise_detonation_mult","runner_dash_refund","echo_damage_mult","kick_cooldown_cut","attack_speed_mult","skill_cooldown_mult","crit_damage","max_health"]:
			line += "|%s=%.5f" % [s, block.get_stat(StringName(s))]
		print(line)
	quit()
func seq(all, hero, sd, count) -> void:
	var g := Rng.new(sd)
	var names := {}
	var blocked := []
	for effect in all["special_heroes"]:
		if not DB._allows_effect(all["special_heroes"], effect, hero): blocked.append(effect)
	for n in range(1, count + 1):
		var u: Dictionary = Uniq.generate(g, all["unique_generator"], all["budget"], GameData.get_domain("stats")["item_stat_map"], GameData.get_domain("stats")["stats"], 1, n, names, blocked, hero)
		var st := ""
		for k in u["stats"]: st += "%s=%.2f;" % [k, u["stats"][k]]
		print("U|%s|%d|%s|%s|%s|%s|%d|%s" % [hero, sd, u["id"], u["name"], u["special"], st, u["budget"], DB.describe(u["stats"], u["special"]).replace("\n", "/")])
