extends SceneTree
## Audit de l'empilement des dégâts (2026-12-19) : construit des builds de fin de partie avec le vrai StatBlock et les
## objets de `loot_items.json`, puis affiche, pour un coup d'attaque et un coup de compétence, la chaîne brute
## (dégâts × critique × compétence) et la chaîne après F1 bis (`stats.json > damage_chain`). Observation seulement.
## Linux : <godot> --headless --path . -s res://tools/balance/empilement_degats.gd

const GameData := preload("res://src/core/game_data.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const CombatMath := preload("res://src/gameplay/combat/combat_math.gd")
const ItemBudget := preload("res://src/gameplay/items/item_budget.gd")

## Builds de fin de partie (niveau 30). `items` : {id: nombre} ; `unique` : clé principale d'un Unique au budget maximal ;
## `extra_add` : bonus additifs de dégâts hors objets (série d'éliminations, anomalie « Rage ») ; `read` : coup après
## esquive lue (`hero_controller.json`).
const BUILDS := [
	{"name": "Moyen", "items": {"lame_aiguisee": 3, "puissance_rare": 2, "oeil_chasseur": 1, "canalisation_rare": 1}},
	{"name": "Tout dégâts", "items": {"coeur_reacteur_maudit": 1, "puissance_legendaire": 1, "puissance_epique": 4,
			"oeil_chasseur": 2}, "unique": "damage_mult_x", "extra_add": 0.1},
	{"name": "Tout dégâts, Rage, esquive lue", "items": {"coeur_reacteur_maudit": 1, "puissance_legendaire": 1,
			"puissance_epique": 4, "oeil_chasseur": 3}, "unique": "damage_mult_x", "extra_add": 0.5, "read": true},
	{"name": "Compétence", "items": {"coeur_reacteur_maudit": 1, "canalisation_legendaire": 1, "canalisation_epique": 3,
			"oeil_chasseur": 2}, "unique": "skill_damage_mult_x", "extra_add": 0.1},
]


func _initialize() -> void:
	GameData.load_all()
	var loot: Dictionary = GameData.get_domain("loot_items")
	var by_id := {}
	for it: Dictionary in loot.get("items", []):
		by_id[str(it["id"])] = it
	var chain_cfg: Dictionary = GameData.get_domain("stats").get("damage_chain", {})
	var free := float(chain_cfg.get("free_until", 0.0))
	var k := float(chain_cfg.get("soft_cap", 0.0))
	var prog: Dictionary = GameData.get_domain("progression")
	var levels := int(prog.get("max_level", 30)) - 1
	var read_bonus := float((GameData.get_domain("hero_controller").get("read_dodge", {}) as Dictionary).get("damage_bonus", 0.5))
	var gen: Dictionary = loot.get("unique_generator", {})
	var unique_pts := ceili(float(gen.get("primary_share", 0.6)) * float((gen.get("budget", [6, 8]) as Array)[1]))
	print("EMPILEMENT | free %.1f k %.1f | chaîne max %.1f" % [free, k, free + k])
	for b: Dictionary in BUILDS:
		var block := StatCatalog.create_block()
		block.add_modifier(&"damage_mult", "add", levels * float(prog.get("level_bonus_damage_add", 0.015)), "niveaux")
		if float(b.get("extra_add", 0.0)) > 0.0:
			block.add_modifier(&"damage_mult", "add", float(b["extra_add"]), "extra")
		for id: String in b["items"]:
			for i in int(b["items"][id]):
				StatCatalog.apply_item(block, by_id[id], {}, "item:%s:%d" % [id, i])
		if b.has("unique"):
			var key := str(b["unique"])
			var factor := ItemBudget.mult_for_points(key, unique_pts, loot["budget"]["unit"])
			StatCatalog.apply_item(block, {"id": "unique", "stats": {key: factor}})
		var d: float = block.get_stat(&"damage_mult") * ((1.0 + read_bonus) if bool(b.get("read", false)) else 1.0)
		var s: float = block.get_stat(&"skill_damage_mult")
		var c: float = block.get_stat(&"crit_damage")
		for row: Array in [["attaque", d], ["attaque crit.", d * c], ["compétence crit.", d * c * s]]:
			var raw: float = row[1]
			print("EMPILEMENT %s | %s | brut ×%.2f -> ×%.2f (D %.2f, S %.2f, C %.2f, chance %.2f)" % [b["name"], row[0],
					raw, raw * CombatMath.chain_factor(raw, free, k), d, s, c, block.get_stat(&"crit_chance")])
	quit(0)
