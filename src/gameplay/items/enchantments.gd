extends RefCounted
## Renfort des pouvoirs (enchantement) — règles pures (GDD Artisanat d'objets n° 19, règle 3 révisée le 2026-12-14).
## Un pouvoir détenu (carte du level-up) reçoit UN bonus, choisi parmi les propositions de SA famille
## (`families[famille]`, dans l'ordre des données) ; sans famille connue (cartes de kit), `choices` propositions tirées
## dans `fallback` (flux `craft:<slot>`, pondérées, sans doublon). Même force pour toutes les raretés (plus de
## multiplicateur par rareté : le choix suit le build, pas la couleur). Coût : `cost` (Sève de Néon). Données : `assets/data/forge.json > enchant`. L'état (enchantements posés, propositions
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


## Facteur de puissance d'une rareté. `rarity_power` n'est plus livré (même force pour toutes les raretés) : 1,
## sauf si des données le redéfinissent.
static func power(rarity: String, cfg: Dictionary = {}) -> float:
	var table: Dictionary = (cfg if not cfg.is_empty() else config()).get("rarity_power", {})
	return float(table.get(rarity, 1.0))


## Stats d'un enchantement en clés d'objet (valeur × `power`, soit la valeur telle quelle avec les données livrées).
## Exemple : « Plus de dégâts » (+12 %) donne damage_mult 0,12 sur un pouvoir commun comme sur un légendaire.
static func scaled_stats(enchant_id: String, rarity: String, cfg: Dictionary = {}) -> Dictionary:
	var entry: Dictionary = catalog(cfg).get(enchant_id, {})
	var k := power(rarity, cfg)
	var out := {}
	var stats: Dictionary = entry.get("stats", {})
	for key: String in stats:
		out[key] = float(stats[key]) * k
	return out


## Propositions fixes de la famille `family` (ids connus du catalogue, dans l'ordre des données) ; [] si la famille
## n'a pas de liste (le tirage passe alors par `fallback`).
static func family_choices(family: String, cfg: Dictionary = {}) -> Array[String]:
	var c := cfg if not cfg.is_empty() else config()
	var listed: Dictionary = catalog(c)
	var out: Array[String] = []
	for id: Variant in (c.get("families", {}) as Dictionary).get(family, []):
		if listed.has(str(id)) and not out.has(str(id)):
			out.append(str(id))
	return out


## Propositions pour un pouvoir de famille `family` : celles de sa famille si elle en a, sinon `choices` bonus
## distincts tirés (pondérés par `weight`) dans `fallback` (tout le catalogue s'il est absent). Moins si la réserve
## est plus petite. Ordre stable : `GameRng.pick_weighted` trie par id, donc même graine ⇒ mêmes propositions (CA-04).
static func draw(rng: GameRng, cfg: Dictionary = {}, family := "") -> Array[String]:
	var c := cfg if not cfg.is_empty() else config()
	var fixed := family_choices(family, c)
	if not fixed.is_empty():
		return fixed
	var pool: Array = []
	var listed: Dictionary = catalog(c)
	var ids: Array = c.get("fallback", listed.keys())
	for id: Variant in ids:
		if listed.has(str(id)):
			pool.append({"id": str(id), "weight": int((listed[str(id)] as Dictionary).get("weight", 1))})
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
