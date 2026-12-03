extends RefCounted
## Enchantement d'objets — règles pures (GDD Artisanat d'objets n° 19, règle 3 et formule F3).
## Un objet détenu reçoit UN effet secondaire, choisi parmi `choices` propositions tirées dans le flux `craft:<slot>`
## (pondérées, sans doublon). Puissance : stats de l'enchantement × `rarity_power[rareté de l'objet]`. Coût : `cost`
## (Sève de Néon + or). Données : `assets/data/forge.json > enchant`. L'état (enchantements posés, propositions
## gardées par objet) vit dans `RunForge` ; ce fichier ne garde que les calculs, sans effet de bord.

const GameData := preload("res://src/core/game_data.gd")
const GameRng := preload("res://src/core/game_rng.gd")

## Préfixe de la source des modificateurs d'un enchantement : `enchant:<id de l'objet>` (ADR-0008).
const SOURCE_PREFIX := "enchant:"

## Clés de refus (traduites dans assets/i18n/fr.po ; l'hôte les envoie telles quelles).
const REFUSAL_NOT_OWNED := "forge.refusal.enchant_not_owned"
const REFUSAL_ENCHANTED := "forge.refusal.enchanted"
const REFUSAL_NOT_OFFERED := "forge.refusal.enchant_not_offered"


## Section `enchant` de forge.json ({} si absente).
static func config(data: Dictionary = {}) -> Dictionary:
	var forge := data if not data.is_empty() else GameData.get_domain("forge")
	return forge.get("enchant", {})


## Enchantements connus : {id: {label, desc, stats, weight}}.
static func catalog(cfg: Dictionary = {}) -> Dictionary:
	return (cfg if not cfg.is_empty() else config()).get("list", {})


## Prix d'un enchantement : {"sap": n, "gold": n} (ressources du portefeuille).
static func cost(cfg: Dictionary = {}) -> Dictionary:
	var c: Dictionary = (cfg if not cfg.is_empty() else config()).get("cost", {})
	var out := {}
	for id: String in c:
		if int(c[id]) > 0:
			out[id] = int(c[id])
	return out


## Facteur de puissance d'une rareté (F3). Rareté inconnue : 1.
static func power(rarity: String, cfg: Dictionary = {}) -> float:
	var table: Dictionary = (cfg if not cfg.is_empty() else config()).get("rarity_power", {})
	return float(table.get(rarity, 1.0))


## Stats d'un enchantement pour un objet de rareté `rarity`, en clés d'objet : valeur × puissance (F3).
## Exemple avec les valeurs livrées : Fil d'astre (+5 % de dégâts) sur un objet rare (×2) → damage_mult 0,10.
static func scaled_stats(enchant_id: String, rarity: String, cfg: Dictionary = {}) -> Dictionary:
	var entry: Dictionary = catalog(cfg).get(enchant_id, {})
	var k := power(rarity, cfg)
	var out := {}
	var stats: Dictionary = entry.get("stats", {})
	for key: String in stats:
		out[key] = float(stats[key]) * k
	return out


## Tire `choices` enchantements distincts (pondérés par `weight`) dans `rng`. Moins si le catalogue est plus petit.
## Ordre stable : `GameRng.pick_weighted` trie par id, donc même graine ⇒ mêmes propositions (CA-04).
static func draw(rng: GameRng, cfg: Dictionary = {}) -> Array[String]:
	var c := cfg if not cfg.is_empty() else config()
	var pool: Array = []
	var listed: Dictionary = catalog(c)
	for id: String in listed:
		pool.append({"id": id, "weight": int((listed[id] as Dictionary).get("weight", 1))})
	var out: Array[String] = []
	var wanted := int(c.get("choices", 3))
	while out.size() < wanted and not pool.is_empty() and rng != null:
		var picked: Variant = rng.pick_weighted(pool)
		if picked == null:
			break
		var id := str((picked as Dictionary)["id"])
		out.append(id)
		pool = pool.filter(func(e: Dictionary) -> bool: return str(e["id"]) != id)
	return out


## Motif de refus d'un enchantement ("" = possible), hors coût et hors fenêtre de forge (vérifiés par l'appelant).
## `owned` : inventaire du héros {id: exemplaires} ; `enchants` : enchantements posés {id objet: {...}} ;
## `offered` : propositions gardées pour cet objet.
static func refusal(item_id: String, enchant_id: String, owned: Dictionary, enchants: Dictionary,
		offered: Array) -> String:
	if int(owned.get(item_id, 0)) <= 0:
		return REFUSAL_NOT_OWNED
	if enchants.has(item_id):
		return REFUSAL_ENCHANTED
	if not offered.has(enchant_id):
		return REFUSAL_NOT_OFFERED
	return ""
