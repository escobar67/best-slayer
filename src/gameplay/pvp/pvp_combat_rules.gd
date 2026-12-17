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
	## PV réellement retirés par cette salve après le plafond par seconde (flottant, sert au seuil d'interruption).
	var admitted := 0.0
	## Vrai dès que cette salve a contrôlé la victime : une action = un seul contrôle (Ténacité, lot 9 v2).
	var controlled := false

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


# --- Contrôles et invulnérabilités entre héros (lot 9, GDD D3 : F-P4 à F-P7 ; audit du 2026-12-13 §5) -------------

## Ticks des contrôles encore dans la fenêtre de Ténacité (`tenacity_window_s`) au tick `tick`.
## Exemple (3 s, 60 ticks/s) : [0, 100, 170] au tick 200 → [100, 170].
static func controls_in_window(ticks: Array, tick: int, cfg: Dictionary, tps: int) -> Array:
	var window := roundi(float(cfg.get("tenacity_window_s", 3.0)) * tps)
	return ticks.filter(func(t: int) -> bool: return tick - t < window and t <= tick)


## Ténacité : facteur de durée du prochain contrôle quand la victime en a déjà subi `k` dans la fenêtre.
## `tenacity_factor`^k, puis 0 (immunité) à partir de `tenacity_immune_from`. Exemple (0,5 ; 2) : 1 ; 0,5 ; 0.
static func tenacity_factor(k: int, cfg: Dictionary) -> float:
	if k >= int(cfg.get("tenacity_immune_from", 2)):
		return 0.0
	return pow(float(cfg.get("tenacity_factor", 0.5)), float(maxi(k, 0)))


## Durée (ticks) d'un contrôle de `base` ticks après `k` contrôles récents. Exemple : 15 → 15, 8, 0 (F-P4).
static func tenacity_ticks(base: int, k: int, cfg: Dictionary) -> int:
	return roundi(float(base) * tenacity_factor(k, cfg))


## Vrai si une action qui a retiré `damage` PV (flottant, cumul de la salve) est un coup « lourd » : au moins
## `interrupt_min_share` × PV max. Un coup léger ne fait que des dégâts : ni étourdissement, ni recul, ni contrôle
## compté. Exemple (4 %) : 8 sur 200 PV → vrai ; 7,9 → faux.
static func is_heavy(damage: float, max_health: float, cfg: Dictionary) -> bool:
	return damage >= float(cfg.get("interrupt_min_share", 0.04)) * max_health


## Recul P-Recul d'un héros par un héros : min(`knockback_mult` × K ; `knockback_max`). Exemple : 14 → 8,4 ; 40 → 17.
static func knockback(k: float, cfg: Dictionary) -> float:
	return minf(maxf(k, 0.0) * float(cfg.get("knockback_mult", 0.6)), float(cfg.get("knockback_max", 17.0)))


## Vrai si un dash commencé depuis `age_ticks` ticks protège encore des héros (`dash_invuln_ticks`, F-P6).
static func dash_invulnerable(age_ticks: int, cfg: Dictionary) -> bool:
	return age_ticks < int(cfg.get("dash_invuln_ticks", 6))


## Invulnérabilité d'un ultime face aux héros : [ticks pendant la préparation, ticks après le départ du coup].
## Préparation : min(windup ; `ult_invuln_windup_max_s`) ; total borné par `ult_invuln_total_max_s`. Fenêtre d'un seul
## tenant : si la préparation dépasse son maximum, le héros est déjà redevenu vulnérable et ne l'est plus après.
## Exemple (0,3 ; 0,4) : Fantassin (windup 0,3, invulnérabilité 0,5) → [18, 6] ; Demain-9 (0,6 ; 1,4) → [18, 0].
static func ult_invuln_ticks(windup_s: float, invuln_s: float, cfg: Dictionary, tps: int) -> Array:
	var windup_max := float(cfg.get("ult_invuln_windup_max_s", 0.3))
	var before := minf(maxf(windup_s, 0.0), windup_max)
	var after := clampf(invuln_s - windup_s, 0.0, maxf(float(cfg.get("ult_invuln_total_max_s", 0.4)) - before, 0.0))
	if windup_s > windup_max:
		after = 0.0
	return [roundi(before * tps), roundi(after * tps)]


# --- Puissance, critique, jauge d'ultime (lot 9 v2 ; audit du 2026-12-13, F-E1 à F-E3 et §4.4) -------------------

## F-E1 : multiplicateur d'un coup pour un bonus offensif brut `b` (hors cadence) et un gain de cadence `b_cad` de
## l'action. La cadence entre dans le budget (`power_includes_cadence`) : le DPS suit `power(b + b_cad)`, chaque coup
## vaut donc ce total divisé par (1 + b_cad). Exemple (K = 3) : b = 1, b_cad = 1 → 2,2 / 2 = 1,1 ; b = 2, b_cad = 0 → 2,2.
static func power_factor(b: float, b_cad: float, cfg: Dictionary) -> float:
	var cad := maxf(b_cad, 0.0) if bool(cfg.get("power_includes_cadence", true)) else 0.0
	return power(b + cad, cfg) / (1.0 + cad)


## F-E3 : facteur d'exécution et d'ultime d'un coup. Esquive lue : +`read_dodge_damage_bonus`, borné par
## `execution_bonus_max` ; ultime : ×`ult_damage_mult`. Exemple : esquive lue sur un ultime → 1,25 × 1,25.
static func execution_factor(empowered: bool, ultimate: bool, cfg: Dictionary) -> float:
	var x := minf(1.0 + (float(cfg.get("read_dodge_damage_bonus", 0.25)) if empowered else 0.0), float(cfg.get("execution_bonus_max", 1.25)))
	return x * (float(cfg.get("ult_damage_mult", 1.25)) if ultimate else 1.0)


## F-E2 : chance qu'un critique déjà tiré avec la stat `crit_chance` reste critique face à un héros, pour que la
## chance effective ne dépasse pas `crit_chance_max`. Exemple (0,5) : chance 0,75 → 2/3 ; chance 0,3 → 1.
static func crit_keep_chance(crit_chance: float, cfg: Dictionary) -> float:
	var cap := float(cfg.get("crit_chance_max", 0.5))
	return 1.0 if crit_chance <= cap or crit_chance <= 0.0 else cap / crit_chance


## Jauge d'ultime entre héros (§4.4) : 1 point par tranche de `per_share` × PV max retirée (`ult_gain_per_hp_share_*`).
## Exemple (0,04) : 40 % des PV max → 10 points ; une vie entière → 25.
static func ult_points(damage: float, max_health: float, per_share: float) -> float:
	if damage <= 0.0 or max_health <= 0.0 or per_share <= 0.0:
		return 0.0
	return damage / max_health / per_share
