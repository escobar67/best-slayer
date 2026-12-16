extends RefCounted
## Règles de combat héros contre héros du Débordement (GDD multijoueur-pvp.md ; équilibrage du 2026-12-13,
## `audits/pvp-equilibrage-combat-2026-12-13.md`). Fonctions pures : aucune lecture de la scène, toutes les valeurs
## viennent de `pvp.json > combat` (passé en `cfg`). Branchées plus tard sur `Combat.apply` pour les paquets héros → héros.
##
## Chaîne d'un paquet : mise à l'échelle (`scale_damage`), amorti par action (`SalvoTracker`), plafond par seconde (`BurstWindow`).
##
## Exemple : var d := PvpCombatRules.scale_damage(55.0, "demain_9", "fantassin", 10.0, cfg)   # ≈ 9,38


## Part de dégâts retirée par l'armure : a / (a + K), plafonnée.
static func armor_reduction(armor: float, cfg: Dictionary) -> float:
	var a := maxf(armor, 0.0)
	return minf(a / (a + float(cfg.get("armor_k", 150.0))), float(cfg.get("armor_cap", 0.5)))


## Dégâts d'un paquet entre héros avant l'amorti : brut × échelle × coefficient de l'attaquant × coefficient de la victime
## × (1 − armure). Flottants, sans minimum de 1 (`fractional_health`).
static func scale_damage(raw: float, attacker_hero: String, victim_hero: String, victim_armor: float, cfg: Dictionary) -> float:
	var dealt := float((cfg.get("hero_damage_dealt", {}) as Dictionary).get(attacker_hero, 1.0))
	var taken := float((cfg.get("hero_damage_taken", {}) as Dictionary).get(victim_hero, 1.0))
	return raw * float(cfg.get("damage_scale", 0.17)) * dealt * taken * (1.0 - armor_reduction(victim_armor, cfg))


## Puissance PvP : la somme `b` des bonus offensifs additionnés (0 = aucun) passe par un rendement décroissant K ;
## plancher `power_floor`. Exemples (K = 3) : b = 1 → ×1,75 ; b = 7 → ×3,1 ; jamais au-dessus de ×4.
static func power(b: float, cfg: Dictionary) -> float:
	var k := float(cfg.get("power_soft_cap_k", 3.0))
	if b <= 0.0:
		return 1.0 + maxf(b, float(cfg.get("power_floor", -0.75)))
	return 1.0 + b / (1.0 + b / k)


## Part retenue d'un cumul `raw` d'une même action pour une victime de `max_health` PV : intact jusqu'à `hit_soft_share`
## × PV, au-delà la moitié (`hit_excess_ratio`), jamais plus de `cap_share` × PV (0,30 ; 0,35 pour un ultime).
static func soften(raw: float, max_health: float, ultimate: bool, cfg: Dictionary) -> float:
	var soft := float(cfg.get("hit_soft_share", 0.2)) * max_health
	var cap := float(cfg.get("ult_cap_share" if ultimate else "hit_cap_share", 0.3)) * max_health
	var out := raw
	if raw > soft:
		out = soft + float(cfg.get("hit_excess_ratio", 0.5)) * (raw - soft)
	return minf(out, cap)


## Cumul d'une salve (un sort, une combinaison, un ultime = une action quel que soit le nombre de paquets) : chaque
## paquet reçoit la différence entre le total amorti après lui et avant lui.
class SalvoTracker extends RefCounted:
	var _raw := 0.0
	var _kept := 0.0

	## Retourne la part retenue du paquet `packet`.
	func add(packet: float, max_health: float, ultimate: bool, cfg: Dictionary) -> float:
		_raw += packet
		var total: float = load("res://src/gameplay/pvp/pvp_combat_rules.gd").soften(_raw, max_health, ultimate, cfg)
		var delta := maxf(total - _kept, 0.0)
		_kept += delta
		return delta


## Plafond de perte par seconde : au plus `hero_burst_cap_per_s` × PV max sur `hero_burst_window_ticks` ticks glissants.
class BurstWindow extends RefCounted:
	var _entries: Array = []   # [tick, perdu]

	func _lost(tick: int, window: int) -> float:
		var total := 0.0
		for e: Array in _entries:
			if tick - int(e[0]) < window:
				total += float(e[1])
		return total

	## Retourne la part du paquet `packet` qui passe au tick `tick` ; le reste est « Plafond » (gris à l'écran).
	func admit(packet: float, tick: int, max_health: float, cfg: Dictionary) -> float:
		var window := int(cfg.get("hero_burst_window_ticks", 60))
		# entrées sorties de la fenêtre glissante : purgées (sinon la liste grossit toute la partie)
		_entries = _entries.filter(func(e: Array) -> bool: return tick - int(e[0]) < window)
		var room := maxf(float(cfg.get("hero_burst_cap_per_s", 0.4)) * max_health - _lost(tick, window), 0.0)
		var kept := minf(packet, room)
		if kept > 0.0:
			_entries.append([tick, kept])
		return kept
