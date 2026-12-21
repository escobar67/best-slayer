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
	var forced := int(ctx.get("rank", -1))
	if forced >= 0:
		# rareté imposée (Manches) : la plus proche disponible, au-dessus d'abord
		for i: int in range(forced, RARITIES.size()) + range(forced - 1, -1, -1):
			if by_rarity.has(RARITIES[i]):
				entries.append({"id": RARITIES[i], "weight": 1})
				break
	else:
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


# --- Offre structurée PvP (audit `pvp-equilibrage-objets-rancune-2026-12-13.md` §2.1 à 2.4 ; GDD multijoueur-pvp D4) ---
# Une offre de niveau PvP = 1 carte d'attaque + 1 carte de défense (cartes de base `base_cards`, ids `_pvp`) + 1 carte
# spéciale. Rareté tirée par carte avec `offer.rarity_weights` (commun / rare / super rare seulement), pas de Chance.
# Plafonds cumulés par stat (`base_caps`) : une carte au plafond n'est plus proposée, et la prise est rognée au reste.

const SLOT_ATTACK := "attaque"
const SLOT_DEFENSE := "defense"


## Cartes de base PvP du catalogue (copies), dans l'ordre des ids.
static func base_cards(cat: Dictionary) -> Array:
	var out: Array = []
	for c: Variant in cat.get("base_cards", []):
		if c is Dictionary:
			out.append((c as Dictionary).duplicate(true))
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return str(a["id"]) < str(b["id"]))
	return out


## Plafonds cumulés {stat: borne} (clés `_…` ignorées). Une borne négative vise une réduction (recharge).
static func base_caps(cat: Dictionary) -> Dictionary:
	var out := {}
	var caps: Dictionary = cat.get("base_caps", {})
	for k: String in caps:
		if not k.begins_with("_"):
			out[k] = float(caps[k])
	return out


## Somme par stat des cartes de base PvP déjà prises (`picked` : objets pris du héros, `picked_items`).
## Exemple : deux « puissance_commun_pvp » → {"damage_mult": 0.2}.
static func base_totals(picked: Array) -> Dictionary:
	var out := {}
	for it: Variant in picked:
		if not (it is Dictionary) or not bool((it as Dictionary).get("pvp_base", false)):
			continue
		var stats: Dictionary = (it as Dictionary).get("stats", {})
		for k: String in stats:
			out[k] = float(out.get(k, 0.0)) + float(stats[k])
	return out


## Reste avant le plafond de `stat` (valeur absolue ; INF sans plafond, 0 si atteint).
static func cap_room(stat: String, totals: Dictionary, caps: Dictionary) -> float:
	if not caps.has(stat):
		return INF
	return maxf(absf(float(caps[stat])) - absf(float(totals.get(stat, 0.0))), 0.0)


## Vrai si une stat de la carte est déjà au plafond (la carte ne ferait plus rien : elle n'est pas proposée).
static func is_capped(card: Dictionary, totals: Dictionary, caps: Dictionary) -> bool:
	for k: String in (card.get("stats", {}) as Dictionary):
		if cap_room(k, totals, caps) <= 0.0001:
			return true
	return false


## Carte prise rognée au plafond : chaque stat est ramenée au reste disponible (même signe). Hors carte de base PvP,
## ou sans dépassement : l'objet est renvoyé tel quel. Exemple : Puissance +30 % avec 75 % déjà pris (plafond 90 %)
## → +15 %.
static func clamp_to_caps(item: Dictionary, picked: Array, cat: Dictionary = {}) -> Dictionary:
	if not bool(item.get("pvp_base", false)):
		return item
	if cat.is_empty():
		cat = catalog()
	var caps := base_caps(cat)
	var totals := base_totals(picked)
	var out := item
	var stats: Dictionary = item.get("stats", {})
	for k: String in stats:
		var v := float(stats[k])
		var room := cap_room(k, totals, caps)
		if absf(v) > room:
			if out == item:
				out = item.duplicate(true)
			(out["stats"] as Dictionary)[k] = signf(v) * room
	return out


## Cartes de base proposables de la place `slot` (attaque / défense, "" = toutes) : pas au plafond, pas déjà dans
## l'offre (`taken` : ids), rareté au moins `min_rank` dans `RARITIES`.
static func _base_pool(cat: Dictionary, slot: String, totals: Dictionary, taken: Array, min_rank: int) -> Array:
	var caps := base_caps(cat)
	return base_cards(cat).filter(func(c: Dictionary) -> bool:
		return (slot == "" or str(c.get("pvp_slot", "")) == slot) and not taken.has(str(c["id"])) \
			and RARITIES.find(str(c.get("rarity", ""))) >= min_rank and not is_capped(c, totals, caps))


## Tire une carte de `pool` : rareté pondérée (`offer.rarity_weights`) parmi les raretés présentes, puis carte
## uniforme dans la rareté. `force_rank` ≥ 0 : rareté imposée si elle existe (sinon la plus proche au-dessus, puis
## au-dessous). {} si le pool est vide.
static func _draw_from(rng: RefCounted, cat: Dictionary, pool: Array, force_rank := -1) -> Dictionary:
	if pool.is_empty() or rng == null:
		return {}
	var by_rarity := {}
	for c: Dictionary in pool:
		var r := str(c.get("rarity", ""))
		if not by_rarity.has(r):
			by_rarity[r] = []
		(by_rarity[r] as Array).append(c)
	var rarity := ""
	if force_rank >= 0:
		var order: Array = range(force_rank, RARITIES.size()) + range(force_rank - 1, -1, -1)
		for i: int in order:
			if by_rarity.has(RARITIES[i]):
				rarity = RARITIES[i]
				break
	else:
		var weights: Dictionary = (cat.get("offer", {}) as Dictionary).get("rarity_weights", {})
		var entries: Array = []
		for r in RARITIES:
			if by_rarity.has(r):
				entries.append({"id": r, "weight": int(weights.get(r, 0))})
		var chosen: Variant = rng.call("pick_weighted", entries)
		if chosen == null:
			return {}
		rarity = str((chosen as Dictionary)["id"])
	if rarity == "":
		return {}
	var picked: Variant = rng.call("pick", by_rarity[rarity])
	return picked if picked is Dictionary else {}


## Rareté (rang) tirée avec `offer.rarity_weights` parmi les 3 raretés PvP.
static func _roll_rank(rng: RefCounted, cat: Dictionary) -> int:
	var weights: Dictionary = (cat.get("offer", {}) as Dictionary).get("rarity_weights", {})
	var entries: Array = []
	for r in RARITIES:
		entries.append({"id": r, "weight": int(weights.get(r, 0))})
	var chosen: Variant = rng.call("pick_weighted", entries)
	return RARITIES.find(str((chosen as Dictionary)["id"])) if chosen != null else 0


## Offre de niveau PvP complète (audit §2.3). Ordre des tirages fixe (déterminisme) : attaque, défense, augment de kit,
## spéciale. `ctx` :
## - `team_size` (int) : pour `requires_team` des objets spéciaux ;
## - `pity_misses`, `pity_after` (int) : protection contre la malchance (`progression.json > pity_after_offers`) : la
##   carte d'attaque est au moins rare quand `pity_misses` ≥ `pity_after` > 0 ;
## - `special_misses` (int) : offres de suite sans carte spéciale disponible ; à partir de `offer.special_fallback_after`
##   la place spéciale devient une carte de base de rareté +1 (avant : rareté tirée) ;
## - `rank` (int, facultatif, ≥ 0) : rareté imposée aux cartes de base et à la spéciale (la plus proche disponible),
##   la même pour tous les joueurs d'une préparation des Manches de la Faille ; la protection ne s'applique plus ;
## - `kit_items` (Array) : augments de kit proposables du héros (déjà filtrés : pas au maximum, stat pas bornée) ;
##   `kit_chance` (float) : `progression.json > kit_offer_chance`.
## Renvoie {"items": Array, "special": bool} (`special` faux : aucune carte spéciale n'était disponible).
static func roll_level_offer(rng: RefCounted, owned: Dictionary, picked: Array, ctx: Dictionary = {},
		cat: Dictionary = {}) -> Dictionary:
	if cat.is_empty():
		cat = catalog()
	var offer_cfg: Dictionary = cat.get("offer", {})
	var totals := base_totals(picked)
	var items: Array = []
	var taken: Array = []
	# 1. Attaque (au moins rare sous protection), 2. défense
	var pity_after := int(ctx.get("pity_after", 0))
	var pity := pity_after > 0 and int(ctx.get("pity_misses", 0)) >= pity_after
	var forced := int(ctx.get("rank", -1))
	for slot in [SLOT_ATTACK, SLOT_DEFENSE]:
		var min_rank := 1 if pity and slot == SLOT_ATTACK and forced < 0 else 0
		var pool := _base_pool(cat, slot, totals, taken, min_rank)
		if pool.is_empty() and min_rank > 0:
			pool = _base_pool(cat, "", totals, taken, min_rank)   # aucune attaque rare : une autre carte rare ou mieux
		if pool.is_empty():
			pool = _base_pool(cat, "", totals, taken, 0)
		var c := _draw_from(rng, cat, pool, forced)
		if not c.is_empty():
			items.append(c)
			taken.append(str(c["id"]))
	# 3. Augment de kit : remplace la carte d'attaque ou de défense de même rareté (jamais la spéciale), ≤ kit_max_rarity
	items = _apply_kit(rng, items, ctx, offer_cfg)
	# 4. Carte spéciale, ou carte de base (rareté +1 après `special_fallback_after` offres sans spéciale)
	for it: Dictionary in items:
		taken.append(str(it.get("id", "")))
	var special := draw_special(rng, cat, owned, taken, ctx)
	var has_special := not special.is_empty()
	if not has_special:
		var bump := int(ctx.get("special_misses", 0)) + 1 >= int(offer_cfg.get("special_fallback_after", 2))
		var rank := forced if forced >= 0 else mini(_roll_rank(rng, cat) + (1 if bump else 0), RARITIES.size() - 1)
		special = _draw_from(rng, cat, _base_pool(cat, "", totals, taken, 0), rank)
	if not special.is_empty():
		items.append(special)
	return {"items": items, "special": has_special}


static func _apply_kit(rng: RefCounted, items: Array, ctx: Dictionary, offer_cfg: Dictionary) -> Array:
	var kit: Array = ctx.get("kit_items", [])
	var chance := float(ctx.get("kit_chance", 0.0))
	if kit.is_empty() or chance <= 0.0 or items.is_empty() or not bool(rng.call("chance", chance)):
		return items
	var max_rank := RARITIES.find(str(offer_cfg.get("kit_max_rarity", "super_rare")))
	var slots: Array = []
	for i in items.size():
		var rarity := str((items[i] as Dictionary).get("rarity", ""))
		if RARITIES.find(rarity) < 0 or RARITIES.find(rarity) > max_rank:
			continue
		var candidates: Array = kit.filter(func(k: Dictionary) -> bool: return str(k.get("rarity", "")) == rarity)
		candidates.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return str(a["id"]) < str(b["id"]))
		if not candidates.is_empty():
			slots.append({"index": i, "candidates": candidates})
	if slots.is_empty():
		return items
	var slot: Dictionary = rng.call("pick", slots)
	var out := items.duplicate()
	out[int(slot["index"])] = rng.call("pick", slot["candidates"])
	return out
