extends RefCounted
## Composition d'une vague (GDD Vagues & apparitions : F1 budget, F2 achat, F3 Élites, R3 déblocages,
## R4 règles de mélange, R5 Élites en fin de file, R12 montée des PV, F7 coop, vagues spéciales ; GDD Multijoueur PVE
## V4, V5 : PV des ennemis et second affixe d'Élite selon le nombre de héros).
## Logique pure : la configuration (`arena_waves.json`, `enemies.json`) et les flux de hasard sont injectés.
## Composition et mélange dans le flux `waves` ; nombre, type, affixe et rang des Élites dans `spawns` (R14).

const GameRng := preload("res://src/core/game_rng.gd")

const EPS := 0.0001


## F1 — budget de la vague `w` avant multiplicateurs (vague spéciale, coop), avec la montée de fin de partie
## F1b : + `budget_growth_late` × d², d = w − `late_from_wave` (0 avant). Exemple (12 ; 1,3 ; 0,05 ; dès 6) :
## vague 8 → 21,3 ; vague 20 → 46,5.
static func budget(w: int, cfg: Dictionary) -> float:
	return float(cfg.get("budget_base", 12.0)) + float(cfg.get("budget_growth", 1.3)) * float(w - 1) \
			+ float(cfg.get("budget_growth_late", 0.0)) * late_square(w, cfg)


## d² de la montée de fin de partie : d = vagues au-delà de `late_from_wave` (0 avant).
static func late_square(w: int, cfg: Dictionary) -> float:
	var d := maxi(w - int(cfg.get("late_from_wave", 999)), 0)
	return float(d * d)


## F7 — M(N) = 1 + k × (N − 1), N borné à 1 au minimum.
static func coop_scale(heroes: int, cfg: Dictionary) -> float:
	return 1.0 + float(cfg.get("coop_scale_per_player", 0.6)) * float(maxi(heroes, 1) - 1)


## R3 — le type est-il débloqué à la vague `w` ? Un type absent de la table est débloqué dès la vague 1.
static func is_unlocked(type_id: String, w: int, cfg: Dictionary) -> bool:
	return w >= int((cfg.get("type_unlock_wave", {}) as Dictionary).get(type_id, 1))


## Types connus de `enemies.json` et débloqués à la vague `w`, triés (ordre stable pour le hasard à graine).
static func unlocked_types(w: int, cfg: Dictionary, types_cfg: Dictionary) -> Array:
	var out: Array = []
	for t: String in types_cfg:
		if is_unlocked(t, w, cfg):
			out.append(t)
	out.sort()
	return out


## Coût en points d'un type (`enemies.json` → types.<id>.cost).
static func cost_of(type_id: String, types_cfg: Dictionary) -> float:
	return float((types_cfg.get(type_id, {}) as Dictionary).get("cost", 1.0))


## R12 — multiplicateur de PV d'un ennemi apparu à la vague `w` (Élites comprises, avant leur propre ×) :
## 1 + croissance × (w − 1) + `health_growth_late` × d² (F1b), puis × `enemy_health_mult` de la difficulté, puis
## × H(N) en coop (`heroes` = N du début de vague, GDD Multijoueur PVE V4, V7). Exemple (0,58 ; 0,02 dès 6 ; h = 0,2) :
## vague 10, N = 4 → 6,54 × 1,6 = 10,46 (Faucheur de 30 PV → 314).
static func health_multiplier(w: int, cfg: Dictionary, heroes: int = 1) -> float:
	var growth := 1.0 + float(cfg.get("health_growth_per_wave", 0.12)) * float(maxi(w, 1) - 1) \
			+ float(cfg.get("health_growth_late", 0.0)) * late_square(w, cfg)
	return growth * float(cfg.get("enemy_health_mult", 1.0)) * coop_health(heroes, cfg)


## GDD Multijoueur PVE F2 — H(N) = 1 + h × (N − 1), h = `coop_health_per_player` (0 si absent), N borné à 1.
## Exemple (h = 0,2) : N = 2 → 1,2 ; N = 4 → 1,6. Les boss ont leur propre échelle (bosses.json > coop).
static func coop_health(heroes: int, cfg: Dictionary) -> float:
	return 1.0 + float(cfg.get("coop_health_per_player", 0.0)) * float(maxi(heroes, 1) - 1)


## GDD Multijoueur PVE F4 — probabilité qu'un Élite reçoive un second affixe : `coop_second_affix_per_player` × (N − 2),
## bornée à [0 ; 1] (0 en solo et à 2 ; 0,25 × 2 = 0,5 à 4 héros, le maximum de la coop).
static func second_affix_chance(heroes: int, cfg: Dictionary) -> float:
	return clampf(float(cfg.get("coop_second_affix_per_player", 0.0)) * float(heroes - 2), 0.0, 1.0)


## F8 — multiplicateur des dégâts d'un ennemi (hors boss) apparu à la vague `w` :
## (1 + `damage_growth_per_wave` × (w − 1)) × `enemy_damage_mult` de la difficulté. Exemple (0,04) : vague 20 → 1,76.
static func damage_multiplier(w: int, cfg: Dictionary) -> float:
	return (1.0 + float(cfg.get("damage_growth_per_wave", 0.0)) * float(maxi(w, 1) - 1)) \
			* float(cfg.get("enemy_damage_mult", 1.0))


## F3 — espérance d'Élites (hors bonus des vagues spéciales) ; 0 avant `elite_from_wave`.
static func elite_expectation(w: int, heroes: int, cfg: Dictionary) -> float:
	if w < int(cfg.get("elite_from_wave", 3)):
		return 0.0
	var e := float(cfg.get("elite_base", 0.45)) + float(cfg.get("elite_growth", 0.03)) * float(w - 1)
	return e * coop_scale(heroes, cfg)


## F3 — ⌊e⌋ Élites, plus une avec la probabilité e − ⌊e⌋ (flux `spawns`). Ne tire rien si e est entier.
static func elite_count(e: float, spawns: GameRng) -> int:
	var n := int(floor(e))
	var frac: float = e - floor(e)
	if frac > EPS and spawns.chance(frac):
		n += 1
	return n


## F1 + F2 + F3 : file d'apparition `[{type, elite, affix}]` de la vague `w` (un Élite peut aussi porter `affix2`,
## GDD Multijoueur PVE V5).
## `special` : clé de `arena_waves.json` → specials, ou "" pour une vague normale.
static func compose(w: int, special: String, heroes: int, cfg: Dictionary, enemy_cfg: Dictionary,
		waves: GameRng, spawns: GameRng) -> Array:
	var types_cfg: Dictionary = enemy_cfg.get("types", {})
	var sp: Dictionary = (cfg.get("specials", {}) as Dictionary).get(special, {})
	var total := budget(w, cfg) * float(sp.get("budget_mult", 1.0)) * coop_scale(heroes, cfg)
	var queue: Array = []
	if sp.has("share"):
		queue = _buy_with_quota(w, total, sp, cfg, types_cfg, waves)
	else:
		var weights: Dictionary = sp.get("types", cfg.get("type_weights", {}))
		# R4 : les parts max ne s'appliquent qu'aux vagues normales et à celles qui gardent le tirage normal
		var shares: Dictionary = {} if sp.has("types") else cfg.get("type_max_share", {})
		queue = _buy(w, total, weights, shares, {}, cfg, types_cfg, waves)
	_shuffle(queue, waves)
	var n_elite := elite_count(elite_expectation(w, heroes, cfg), spawns) + int(sp.get("extra_elites", 0))
	return insert_elites(queue, n_elite, w, bool(sp.get("elites_first", false)), cfg, enemy_cfg, spawns, heroes)


## F2 — achat pondéré : on retire du tirage tout type trop cher pour le reste du budget ou qui dépasserait sa part.
## `spent` (type → points) permet d'enchaîner deux achats sous un même budget total.
static func _buy(w: int, total: float, weights: Dictionary, shares: Dictionary, spent: Dictionary,
		cfg: Dictionary, types_cfg: Dictionary, waves: GameRng, left_override := -1.0) -> Array:
	var keys: Array = weights.keys()
	keys.sort()
	var left := total if left_override < 0.0 else left_override
	var queue: Array = []
	while true:
		var options: Array = []
		var opt_w: Array = []
		for t: String in keys:
			if not types_cfg.has(t) or not is_unlocked(t, w, cfg) or float(weights[t]) <= 0.0:
				continue
			var cost := cost_of(t, types_cfg)
			if cost > left + EPS:
				continue
			if shares.has(t) and float(spent.get(t, 0.0)) + cost > float(shares[t]) * total + EPS:
				continue
			options.append(t)
			opt_w.append(float(weights[t]))
		if options.is_empty():
			break
		var picked := str(waves.pick_weighted_values(options, opt_w))
		var c := cost_of(picked, types_cfg)
		left -= c
		spent[picked] = float(spent.get(picked, 0.0)) + c
		queue.append({"type": picked, "elite": false, "affix": ""})
	return queue


## Vagues spéciales à quota (Feu d'artifice, Garde) : chaque type de `share` reçoit sa part du budget
## (sans la dépasser), puis le reste est acheté parmi les autres types de la vague spéciale.
static func _buy_with_quota(w: int, total: float, sp: Dictionary, cfg: Dictionary, types_cfg: Dictionary,
		waves: GameRng) -> Array:
	var share: Dictionary = sp["share"]
	var spent := {}
	var queue: Array = []
	var share_keys: Array = share.keys()
	share_keys.sort()
	var left := total
	for t: String in share_keys:
		if not types_cfg.has(t) or not is_unlocked(t, w, cfg):
			continue
		var cost := cost_of(t, types_cfg)
		var n := int(floor((float(share[t]) * total + EPS) / cost))
		for i in n:
			queue.append({"type": t, "elite": false, "affix": ""})
		spent[t] = cost * n
		left -= cost * n
	var rest := {}
	for t: String in (sp.get("types", {}) as Dictionary):
		if not share.has(t):
			rest[t] = (sp["types"] as Dictionary)[t]
	queue.append_array(_buy(w, total, rest, {}, spent, cfg, types_cfg, waves, left))
	return queue


## R5 — insère `n` Élites : chacune a au moins 60 % (réglable) des ennemis normaux devant elle,
## sauf `first` (Chasse à l'Élite) où elles ouvrent la file. Type parmi les débloqués, affixe et rang tirés dans `spawns`.
## Coop (GDD Multijoueur PVE V5, F4) : à partir de 3 héros, un second affixe `affix2`, différent du premier, avec la
## probabilité `second_affix_chance` ; en dessous de 3 héros, aucun tirage de plus (flux identiques au solo).
static func insert_elites(queue: Array, n: int, w: int, first: bool, cfg: Dictionary, enemy_cfg: Dictionary,
		spawns: GameRng, heroes: int = 1) -> Array:
	if n <= 0:
		return queue
	var unlocked := unlocked_types(w, cfg, enemy_cfg.get("types", {}))
	var affixes: Array = ((enemy_cfg.get("elite", {}) as Dictionary).get("affixes", {}) as Dictionary).keys()
	affixes.sort()
	var normals := queue.size()
	var lo := int(ceil(float(normals) * (1.0 - float(cfg.get("elite_tail_share", 0.4))) - EPS))
	var elites: Array = []
	var p2 := second_affix_chance(heroes, cfg)
	for i in n:
		var entry := {"type": str(spawns.pick(unlocked)), "elite": true, "affix": str(spawns.pick(affixes))}
		if p2 > 0.0 and affixes.size() > 1 and spawns.chance(p2):
			var others: Array = affixes.filter(func(a: Variant) -> bool: return str(a) != str(entry["affix"]))
			entry["affix2"] = str(spawns.pick(others))
		var rank := 0 if first else spawns.int_range(mini(lo, normals), normals)
		elites.append({"rank": rank, "order": i, "entry": entry})
	elites.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		return a["rank"] < b["rank"] or (a["rank"] == b["rank"] and a["order"] < b["order"]))
	var out: Array = []
	var k := 0
	for i in normals + 1:
		while k < elites.size() and int(elites[k]["rank"]) == i:
			out.append(elites[k]["entry"])
			k += 1
		if i < normals:
			out.append(queue[i])
	return out


## Mélange de Fisher–Yates sur le flux donné (même algorithme que GameRng, écrit ici pour que
## `src/gameplay/waves/` ne contienne aucun appel nommé de mélange — lint CA-13).
static func _shuffle(items: Array, rng: GameRng) -> void:
	for i in range(items.size() - 1, 0, -1):
		var j := rng.int_range(0, i)
		var tmp: Variant = items[i]
		items[i] = items[j]
		items[j] = tmp
