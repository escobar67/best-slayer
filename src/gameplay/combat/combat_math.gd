extends RefCounted
## Calculs purs du combat (GDD Combat & dégâts, F1 à F9). Aucun nœud, aucun hasard :
## le tirage du critique est fait par l'appelant (flux `combat`) et passé en paramètre.

const STUN_TICKS := 15
const HERO_INVULN_TICKS := 36
const KNOCKBACK_DECEL := 30.0
const INTERRUPT_THRESHOLD := 10.0
const MIN_ATTACK_SPEED := 0.3
const ARMOR_K := 100.0
const ARMOR_MAX := 0.6


## F1 : dégât final d'un coup. Renvoie 0 si la base est 0 (aucun événement à émettre), sinon au moins 1.
static func resolve_damage(base: float, damage_stat: float, is_crit: bool, crit_damage: float,
		resistance: float, armor: float, physical: bool) -> int:
	if base <= 0.0:
		return 0
	return maxi(1, roundi(resolve_damage_exact(base, damage_stat, is_crit, crit_damage, resistance, armor, physical)))


## F1 sans l'arrondi ni le minimum de 1 : le même calcul en flottant (Débordement : la couche PvP met à l'échelle
## puis amortit des PV flottants, `pvp.json > combat.fractional_health`).
static func resolve_damage_exact(base: float, damage_stat: float, is_crit: bool, crit_damage: float,
		resistance: float, armor: float, physical: bool) -> float:
	if base <= 0.0:
		return 0.0
	var d := base * damage_stat
	if is_crit:
		d *= crit_damage
	d *= (1.0 - resistance)
	if physical:
		d *= (1.0 - minf(armor / (armor + ARMOR_K), ARMOR_MAX))
	return d


## F1 étape 0 : une cible invulnérable, morte ou alliée ignore le coup.
## F1 bis, chaîne de dégâts (questionnaire 2026-12-13 : « pas de plafond fixe, mais un calcul qui évite ×2 + ×2 + ×2 »).
## `chain` = produit des multiplicateurs du héros sur un coup (stat de dégâts × critique × dégâts de compétence).
## Intact jusqu'à `free`, puis compressé comme la couche mult : free + e / (1 + e / k), avec e = chain − free.
## Renvoie le facteur à appliquer à la base pour passer de la chaîne brute à la chaîne compressée (≤ 1).
## Exemples (free 4, k 3) : ×2 → 1 ; ×4 (×2 dégâts, critique ×2) → 1 ; ×8 (×2 × ×2 × ×2) → 0,714 (×5,71).
static func chain_factor(chain: float, free: float, k: float) -> float:
	if chain <= free or k <= 0.0 or free <= 0.0:
		return 1.0
	var extra := chain - free
	return (free + extra / (1.0 + extra / k)) / chain


static func can_be_hit(is_invulnerable: bool, is_dead: bool, is_ally: bool) -> bool:
	return not (is_invulnerable or is_dead or is_ally)


## F3 : durée d'une phase d'attaque en ticks.
static func phase_ticks(base_ticks: int, attack_speed: float) -> int:
	return maxi(1, roundi(base_ticks / maxf(attack_speed, MIN_ATTACK_SPEED)))


## F3 : [préparation, active, récupération] du coup 1/2 (finisher = false) ou du finisher.
static func attack_phases(finisher: bool, attack_speed: float) -> Array[int]:
	var base: Array[int] = [3, 3, 8]
	if finisher:
		base = [22, 4, 14]
	var out: Array[int] = []
	for t in base:
		out.append(phase_ticks(t, attack_speed))
	return out


## F5 : distance de recul.
static func knockback_distance(knockback: float, resist: float) -> float:
	var v := knockback * (1.0 - clampf(resist, 0.0, 0.8))
	return v * v / (2.0 * KNOCKBACK_DECEL)


## F7 : une attaque ennemie en préparation est interrompue (jamais pour un Élite).
static func interrupts(knockback: float, resist: float, is_elite: bool) -> bool:
	return not is_elite and knockback * (1.0 - clampf(resist, 0.0, 0.8)) >= INTERRUPT_THRESHOLD


## F6 : tick de fin d'invulnérabilité d'un héros touché (compté depuis l'impact).
static func hero_invulnerable_until(impact_tick: int) -> int:
	return impact_tick + HERO_INVULN_TICKS


## F8 : dégâts d'un projectile renvoyé (pas de critique).
static func reflected_damage(projectile_base: float, hero_damage_stat: float) -> float:
	return projectile_base * 2.0 * hero_damage_stat


## F9 : la fin d'une micro-pause ne raccourcit jamais une pause en cours.
static func hitstop_end(current_end_tick: int, now_tick: int, duration_ticks: int) -> int:
	return maxi(current_end_tick, now_tick + duration_ticks)
