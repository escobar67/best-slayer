extends RefCounted
## Courbe d'XP et gain de niveaux (GDD XP & niveaux, F2, F3). Fonctions pures ;
## les paramètres viennent de assets/data/progression.json.


## Coût pour passer du niveau `level` au suivant : base + growth × (level − 1) + late × max(0, level − knee).
static func cost(level: int, params: Dictionary) -> int:
	return int(params.get("xp_base", 4)) + int(params.get("xp_growth", 2)) * (level - 1) \
			+ int(params.get("xp_late_growth", 0)) * maxi(0, level - int(params.get("xp_knee", 5)))


## XP cumulée nécessaire pour avoir terminé le niveau `level`.
static func cumulative(level: int, params: Dictionary) -> int:
	var total := 0
	for l in range(1, level + 1):
		total += cost(l, params)
	return total


## Multiplicateur de valeur des gemmes (GDD F1) : paliers `xp_tier_minutes` → valeurs `xp_tier_values`
## (défaut du GDD : 1 / 2 / 3 à 0 / 10 / 20 min ; les données actuelles : 1 / 1,5 / 2).
static func value_tier(minutes: float, params: Dictionary) -> float:
	var tiers: Array = params.get("xp_tier_minutes", [0])
	var values: Array = params.get("xp_tier_values", [])
	var tier := 1.0
	for i in tiers.size():
		if minutes >= float(tiers[i]):
			tier = float(values[i]) if i < values.size() else float(i + 1)
	return tier


## Ajoute de l'XP : le surplus est conservé, un niveau est gagné à chaque seuil franchi.
## Renvoie {"level": int, "xp": int, "levels_gained": int}.
static func add_xp(level: int, xp: int, amount: int, params: Dictionary) -> Dictionary:
	var max_level := int(params.get("max_level", 30))
	var gained := 0
	xp += amount
	while level < max_level and xp >= cost(level, params):
		xp -= cost(level, params)
		level += 1
		gained += 1
	if level >= max_level:
		xp = 0
	return {"level": level, "xp": xp, "levels_gained": gained}


## F3 : bonus fixe d'un niveau gagné, à poser dans le StatBlock avec la source « level ».
static func level_bonus(params: Dictionary) -> Dictionary:
	return {"max_health_flat": float(params.get("level_bonus_health", 3.0)),
			"damage_add": float(params.get("level_bonus_damage_add", 0.015))}


## F4 — Partage par proximité : indices des héros qui reçoivent la valeur complète d'une gemme ramassée par `picker`.
## Distance mesurée à plat depuis le ramasseur ; les héros morts sont exclus ; le ramasseur reçoit toujours.
static func share_recipients(picker: int, positions: Array, alive: Array, distance: float) -> Array[int]:
	var out: Array[int] = [picker]
	var p: Vector3 = positions[picker]
	for i in positions.size():
		if i == picker or not bool(alive[i]):
			continue
		var q: Vector3 = positions[i]
		if Vector2(q.x - p.x, q.z - p.z).length() <= distance:
			out.append(i)
	return out
