extends RefCounted
## Objets spéciaux PvP du Débordement (audit `pvp-equilibrage-objets-rancune-2026-12-13.md` §1 et §2.3 ; GDD
## multijoueur-pvp.md D4) : catalogue `pvp_items.json`, carte spéciale des offres de niveau. Logique pure : le hasard
## vient d'un GameRng fourni (flux de l'offre), aucune lecture de la scène.
##
## En partie PvP, la carte `offer.slot_index` (3e) d'une offre de niveau est remplacée par un objet spécial tiré par
## rareté (`offer.rarity_weights`, seulement parmi les raretés qui ont un objet disponible), en respectant `copies`
## (exemplaires max possédés). Aucun objet disponible : la carte reste celle du PvE. En PvE et pour une récompense de
## boss : rien ne change et le flux n'est pas touché.
##
## Une carte spéciale est un objet comme les autres pour `HeroItems.add` : `special` = id de l'objet, donc
## `player.special_count("pacte_sang")` renvoie le nombre d'exemplaires ; `max_stacks` = `copies` (LootOffer.is_maxed).
##
## Exemple : var offer := PvpItems.adjust_offer("pvp", false, rng, offer, hero.inventory, {"team_size": 2})

const GameData := preload("res://src/core/game_data.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")

const RARITIES: Array[String] = ["commun", "rare", "super_rare"]


## Domaine `pvp_items` (lecture seule).
static func catalog() -> Dictionary:
	return GameData.get_domain("pvp_items")


## Vrai si `id` est un objet spécial PvP du catalogue.
static func is_pvp_item(cat: Dictionary, id: String) -> bool:
	return (cat.get("items", {}) as Dictionary).has(id)


## Objets proposables : `enabled` vrai (objet codé), équipe assez grande (`requires_team`), triés par id.
## `ctx.team_size` : héros de l'équipe du joueur (1 par défaut). Exemple : Bouclier du dernier coup exige 2.
static func offerable_ids(cat: Dictionary, ctx: Dictionary = {}) -> Array[String]:
	var out: Array[String] = []
	var items: Dictionary = cat.get("items", {})
	for id: String in items:
		var it: Dictionary = items[id]
		if not bool(it.get("enabled", true)):
			continue
		if int(ctx.get("team_size", 1)) < int(it.get("requires_team", 1)):
			continue
		out.append(id)
	out.sort()
	return out


## Carte d'offre de l'objet `id` : nom et effet lisibles, rareté, `special` (= id) et `max_stacks` (= copies).
static func card(cat: Dictionary, id: String) -> Dictionary:
	var it: Dictionary = (cat.get("items", {}) as Dictionary).get(id, {})
	return {"id": id, "name": str(it.get("name", id)), "rarity": str(it.get("rarity", "commun")),
		"description": str(it.get("description", "")), "stats": {}, "special": id,
		"max_stacks": int(it.get("copies", 1)), "pvp": true}


## Tire une carte spéciale : rareté pondérée parmi celles qui ont un objet non maximal hors `exclude`, puis objet
## uniforme dans la rareté (ordre des ids). Renvoie {} sans consommer de tirage si rien n'est disponible.
static func draw_special(rng: RefCounted, cat: Dictionary, owned: Dictionary, exclude: Array = [], ctx: Dictionary = {}) -> Dictionary:
	var weights: Dictionary = (cat.get("offer", {}) as Dictionary).get("rarity_weights", {})
	var by_rarity := {}
	for id in offerable_ids(cat, ctx):
		var c := card(cat, id)
		if exclude.has(id) or LootOffer.is_maxed(c, owned):
			continue
		var r := str(c["rarity"])
		if not by_rarity.has(r):
			by_rarity[r] = []
		(by_rarity[r] as Array).append(c)
	var entries: Array = []
	for r in RARITIES:
		if by_rarity.has(r):
			entries.append({"id": r, "weight": int(weights.get(r, 0))})
	if entries.is_empty() or rng == null:
		return {}
	var chosen: Variant = rng.call("pick_weighted", entries)
	if chosen == null:
		return {}
	var picked: Variant = rng.call("pick", by_rarity[str((chosen as Dictionary)["id"])])
	return picked if picked is Dictionary else {}


## Offre ajustée au mode : en PvP et hors récompense de boss, la carte `slot_index` devient une carte spéciale (si
## l'offre est assez longue et qu'un objet est disponible). Sinon l'offre est renvoyée telle quelle, sans tirage.
static func adjust_offer(team_mode: String, boss: bool, rng: RefCounted, offer: Array, owned: Dictionary,
		ctx: Dictionary = {}, cat: Dictionary = {}) -> Array:
	if team_mode != "pvp" or boss:
		return offer
	if cat.is_empty():
		cat = catalog()
	var index := int((cat.get("offer", {}) as Dictionary).get("slot_index", 2))
	if index < 0 or offer.size() <= index:
		return offer
	var taken: Array = []
	for it: Variant in offer:
		if it is Dictionary:
			taken.append(str((it as Dictionary).get("id", "")))
	var special := draw_special(rng, cat, owned, taken, ctx)
	if special.is_empty():
		return offer
	var out := offer.duplicate()
	out[index] = special
	return out
