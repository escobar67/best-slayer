extends RefCounted
## Générateur d'objets Uniques (GDD Objets & raretés F4, R9, CA-06). Logique pure : le hasard vient du flux
## `uniques:<slot>` fourni, l'état de partie (noms déjà tirés) est passé par l'appelant.
## Chaque héros reçoit son effet de compétence propre. Le budget 6–8 répartit les points restants entre deux stats.

const ItemBudget := preload("res://src/gameplay/items/item_budget.gd")
const GameRngScript := preload("res://src/core/game_rng.gd")
const Loc := preload("res://src/core/loc.gd")


## Génère un Unique. `used_names` (muté) : noms déjà tirés dans la partie ; `blocked_effects` : effets dont le
## joueur a atteint `max_stacks` (exclus du tirage). `n` : numéro de l'Unique dans la partie (id `unique:<slot>:<n>`).
static func generate(rng: GameRngScript, gen: Dictionary, budget: Dictionary, stat_map: Dictionary, _stats: Dictionary,
		slot: int, n: int, used_names: Dictionary, blocked_effects: Array = [], hero_id := "") -> Dictionary:
	var units: Dictionary = budget.get("unit", {})
	var bounds: Array = gen.get("budget", [6, 8])
	var b := rng.int_range(int(bounds[0]), int(bounds[1]))
	# Le tirage en partie utilise l'effet de compétence du héros ; l'appel sans héros garde le pool historique.
	var effect_points: Dictionary = budget.get("effect_points", {})
	var effects: Array = []
	var skill_effect := str((gen.get("skill_effects", {}) as Dictionary).get(hero_id, ""))
	# `excluded_effects` : effets des objets de famille (super rares du constat 8, lot 3), jamais tirés pour un Unique
	var excluded: Array = gen.get("excluded_effects", [])
	for id: String in effect_points:
		if float(effect_points[id]) <= float(gen.get("effect_max_points", 3)) and not blocked_effects.has(id) \
				and not excluded.has(id) and (skill_effect == "" or id == skill_effect):
			effects.append(id)
	effects.sort()
	var effect := ""
	var e := 0
	if not effects.is_empty():
		effect = str(rng.pick(effects))
		e = int(effect_points[effect])
	var rest := b - e
	var p := ceili(float(gen.get("primary_share", 0.6)) * float(rest))
	var r := rest - p
	var item_stats := {}
	var primary_pool: Array = gen.get("main_pool", [])
	var primary_stat := ""
	if not primary_pool.is_empty() and p > 0:
		var key := str(rng.pick(primary_pool))
		primary_stat = str((stat_map.get(key, {}) as Dictionary).get("stat", key))
		var factor := ItemBudget.mult_for_points(key, p, units)
		item_stats[key] = floorf(factor * 100.0 + 0.0001) / 100.0 if factor >= 1.0 else ceilf(factor * 100.0 - 0.0001) / 100.0
	var secondary: Array = (gen.get("secondary_pool", []) as Array).filter(func(k: Variant) -> bool:
		return str((stat_map.get(str(k), {}) as Dictionary).get("stat", k)) != primary_stat)
	if not secondary.is_empty() and r > 0:
		var key2 := str(rng.pick(secondary))
		item_stats[key2] = _truncate(float(r) * float(units.get(key2, 0.0)))
	return {
		"id": "unique:%d:%d" % [slot, n],
		"name": draw_name(rng, gen.get("prefixes", ["La Relique"]), gen.get("owners", ["personne"]), used_names),
		"rarity": "unique",
		"stats": item_stats,
		"special": effect,
		"max_stacks": 1,
		"budget": b,
	}


## Nom « préfixe de propriétaire », tiré sans remise parmi les combinaisons (ordre des données) ; au-delà,
## suffixe « II » (GDD : noms en double).
static func draw_name(rng: GameRngScript, prefixes: Array, owners: Array, used_names: Dictionary) -> String:
	var all: Array = []
	for pre in prefixes:
		for own in owners:
			all.append(compose_name(str(pre), str(own)))
	var free: Array = all.filter(func(nm: Variant) -> bool: return not used_names.has(nm))
	var name: String
	if free.is_empty():
		name = "%s II" % str(rng.pick(all))
	else:
		name = str(rng.pick(free))
	used_names[name] = true
	return name


## Compose « <préfixe> de <propriétaire> » avec l'élision française : « de » + voyelle ou h muet → « d' »,
## « de le » → « du », « de les » → « des ». Fonction pure (audit point 59).
static func compose_name(prefix: String, owner: String) -> String:
	if Loc.current() != "fr":
		return "%s of %s" % [prefix, owner]   # anglais : « The Grudge of the Rift » (propriétaires traduits avec leur article)
	var low := owner.to_lower()
	if low.begins_with("le "):
		return "%s du %s" % [prefix, owner.substr(3)]
	if low.begins_with("les "):
		return "%s des %s" % [prefix, owner.substr(4)]
	if not low.is_empty() and "aeiouyàâäéèêëîïôöùûüœæh".contains(low[0]):
		return "%s d'%s" % [prefix, owner]
	return "%s de %s" % [prefix, owner]


## Arrondi au centième vers zéro (un Unique ne gagne jamais de points à l'arrondi).
static func _truncate(value: float) -> float:
	return signf(value) * floorf(absf(value) * 100.0 + 0.0001) / 100.0
