extends RefCounted
## Télégraphes et interruption des ennemis (GDD IA ennemie, R2, R7, F2) : logique pure.

const TICKS_PER_SECOND := 60


## F2 — durée de préparation en secondes, arrondie au tick :
## prep = max(base × m_affixe × (1 + u), min_telegraph). `u` est déjà tiré (flux enemy_ai) dans [−jitter ; +jitter].
## Le plancher `min_telegraph` est garanti en ticks entiers (0,4 s = 24 ticks), quels que soient affixes et variations.
static func prep_duration(base: float, affix_mult: float, u: float, min_telegraph: float) -> float:
	var raw := base * affix_mult * (1.0 + u)
	var ticks := roundi(raw * TICKS_PER_SECOND)
	var min_ticks := ceili(min_telegraph * TICKS_PER_SECOND - 0.0001)
	return float(maxi(ticks, min_ticks)) / TICKS_PER_SECOND


## R7 (Combat F7) — vrai si le coup annule la préparation : K × (1 − kr) ≥ seuil, ennemi non Élite, préparation
## interruptible (la mèche du Pétard ne l'est pas). `knockback` est le recul brut K du coup.
static func interrupts(in_windup: bool, knockback: float, knockback_resist: float, is_elite: bool,
		interruptible: bool, threshold: float) -> bool:
	if not in_windup or is_elite or not interruptible:
		return false
	return knockback * (1.0 - knockback_resist) >= threshold
