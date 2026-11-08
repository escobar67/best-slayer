extends RefCounted
## Formules annexes du GDD Stats & modificateurs (F3 armure, F4 critique, F5 PV max).

const ARMOR_K := 100.0
const ARMOR_MAX_REDUCTION := 0.60


## F3 : réduction de dégâts par l'armure, avec rendements décroissants.
static func armor_reduction(armor: float) -> float:
	var a := maxf(armor, 0.0)
	return minf(a / (a + ARMOR_K), ARMOR_MAX_REDUCTION)


## F3 : PV effectifs.
static func effective_health(health: float, armor: float) -> float:
	return health * (1.0 + clampf(armor, 0.0, 150.0) / ARMOR_K)


## F4 : dégâts attendus avec critique.
static func expected_damage(damage: float, crit_chance: float, crit_damage: float) -> float:
	return damage * (1.0 + crit_chance * (crit_damage - 1.0))


## F5 : changement de PV max. Renvoie {"current": float, "max": float}. Ne tue jamais (minimum 1).
static func apply_max_health_change(current: float, old_max: float, new_max: float) -> Dictionary:
	var result := current
	if new_max > old_max:
		result = current + (new_max - old_max)
	else:
		result = minf(current, new_max)
	return {"current": maxf(result, 1.0), "max": new_max}
