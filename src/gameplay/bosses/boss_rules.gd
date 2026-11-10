extends RefCounted
## Règles pures des boss scriptés (GDD `design/gdd/boss-scriptes.md`) : conversion en ticks, télégraphes,
## tirage des boss de mi-parcours, coop, dégâts, onde de choc à sauter. Aucune scène, aucun hasard global :
## les tirages reçoivent leur flux (`Rng.stream("boss")`) en paramètre (ADR-0007).

const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")

## Tick fixe de la simulation (ADR-0006).
const TICKS_PER_SECOND := MatchServerScript.TICKS_PER_SECOND


## Durée en secondes (données) → nombre de ticks entiers.
static func to_ticks(seconds: float) -> int:
	return maxi(roundi(seconds * float(TICKS_PER_SECOND)), 0)


## R3 : préparation d'une attaque, en ticks, jamais sous le télégraphe minimal (0,5 s = 30 ticks).
static func telegraph_ticks(windup_s: float, min_telegraph_s: float) -> int:
	return maxi(to_ticks(windup_s), to_ticks(min_telegraph_s))


## Récupération après une attaque : plus courte à chaque phase (R5 « rythme plus rapide »).
static func recover_ticks(recover_s: float, phase: int, phase_recover_mult: float) -> int:
	return to_ticks(recover_s * pow(phase_recover_mult, maxi(phase - 1, 0)))


## R1 : boss de mi-parcours tiré dans `pool` sans répétition (flux `boss`). Pool trié pour que l'ordre
## des données n'influe pas sur le tirage. Si tous ont déjà été vus, la liste complète redevient possible.
static func pick_mid_boss(pool: Array, used: Array, rng: RefCounted) -> String:
	var options: Array = pool.duplicate()
	options.sort()
	var fresh := options.filter(func(id: Variant) -> bool: return not used.has(id))
	if fresh.is_empty():
		fresh = options
	if fresh.is_empty():
		return ""
	return str(rng.pick(fresh))


## R10 / F4 : multiplicateur de PV en coop, `1 + per_extra × (N − 1)`.
static func coop_health_mult(heroes: int, per_extra: float) -> float:
	return 1.0 + per_extra * float(maxi(heroes, 1) - 1)


## Dégâts d'une attaque : base × multiplicateur du boss × multiplicateur du créneau (F1) × rage (R8).
static func scaled_damage(base: float, boss_mult: float, slot_mult: float, rage: float) -> float:
	return base * boss_mult * slot_mult * rage


## Onde de choc en anneau : touche un héros AU SOL (hauteur < `jump_height`) dont la distance au centre
## tombe dans la bande `[radius − half_width, radius + half_width]`. Un héros qui saute passe au-dessus.
static func ring_hits(flat_dist: float, radius: float, half_width: float, hero_height: float, jump_height: float) -> bool:
	return absf(flat_dist - radius) <= half_width and hero_height < jump_height
