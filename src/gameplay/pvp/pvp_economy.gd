extends RefCounted
## Économie du Débordement : Rancune gagnée, prix et taille des envois, ouverture et plafonds, indice d'écart et rattrapage
## (GDD multijoueur-pvp.md ; audit d'équilibrage `pvp-equilibrage-objets-rancune-2026-12-13.md`, section 3). Fonctions pures :
## `cfg` = `pvp.json > modes.debordement`, `waves` = `arena_waves.json` (pour s(w)).
##
## Exemple : PvpEconomy.send_price("pack", 9, cfg, waves)   # 13 à la vague 9


const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")


## s(w) = budget(w) / budget(1) : montée de la pression à la vague `w`.
static func scale(w: int, waves: Dictionary) -> float:
	return WaveComposer.budget(maxi(w, 1), waves) / WaveComposer.budget(1, waves)


## Rancune d'un kill : xp × (Élite ? ×8 : 1) × fraîcheur ; `age_s` = temps entre l'apparition et la mort. Un monstre envoyé
## ne rapporte rien (anti ping-pong) : l'appelant ne passe pas par ici.
static func kill_rancune(xp: float, elite: bool, age_s: float, cfg: Dictionary) -> float:
	var window := float(cfg.get("rancune_fresh_elite_s" if elite else "rancune_fresh_s", 6.0))
	var fresh := 1.0 + float(cfg.get("rancune_fresh_bonus", 0.6)) * maxf(0.0, 1.0 - age_s / window)
	return xp * (float(cfg.get("rancune_elite_mult", 8.0)) if elite else 1.0) * fresh


## Bonus de vague propre : `rancune_clean_bonus` × somme des kills si la vague est vidée dans `rancune_clean_s`.
static func clean_wave_bonus(kill_sum: float, cleared_after_s: float, cfg: Dictionary) -> float:
	if cleared_after_s > float(cfg.get("rancune_clean_s", 25.0)):
		return 0.0
	return float(cfg.get("rancune_clean_bonus", 0.3)) * kill_sum


## Prix d'un envoi à la vague `w` : base × s(w), arrondi.
static func send_price(kind: String, w: int, cfg: Dictionary, waves: Dictionary) -> int:
	return int(round(float((cfg.get("troll_costs", {}) as Dictionary).get(kind, 0)) * scale(w, waves)))


## Nombre d'unités envoyées : n0 × √s(w), arrondi (la pression totale suit s(w), le nombre d'entités seulement √s).
static func send_units(kind: String, w: int, cfg: Dictionary, waves: Dictionary) -> int:
	var n0 := float((cfg.get("send_units", {}) as Dictionary).get(kind, 1))
	return int(round(n0 * sqrt(scale(w, waves))))


## Vrai si l'envoi `kind` est ouvert à `time_s` (petits envois 1:30, Champion 3:00, mini-boss 6:00).
static func send_unlocked(kind: String, time_s: float, cfg: Dictionary) -> bool:
	var unlock: Dictionary = cfg.get("send_unlock_s", {})
	var key := "miniboss" if kind == "miniboss" else ("champion" if kind == "champion" else "small")
	return time_s >= float(unlock.get(key, 0.0))


## Plafonds d'envoi : au plus `troll_max_per_60s` envois sur 60 s glissantes (`recent_times` en secondes) et
## `max_sent_alive` ennemis envoyés vivants (`alive_after` = vivants si l'envoi passe).
static func send_allowed(recent_times: Array, now_s: float, alive_after: int, cfg: Dictionary) -> bool:
	var recent := 0
	for t in recent_times:
		if now_s - float(t) < 60.0:
			recent += 1
	return recent < int(cfg.get("troll_max_per_60s", 5)) and alive_after <= int(cfg.get("max_sent_alive", 12))


## CA-P17 : un envoi de `units` monstres ne part que si la moitié visée a encore `room` places sous son plafond de
## vivants (`wave_manager.gd > versus_room`). `room` < 0 = non vérifié ; un envoi sans monstre (malédiction, cadeau)
## passe toujours.
static func send_fits(units: int, room: int) -> bool:
	return units <= 0 or room < 0 or units <= room


## Indice d'écart de l'équipe A : (PV Foreuse A % − B %) + poids × (niveau moyen A − B).
static func lead_index(core_a: float, core_b: float, level_a: float, level_b: float, cfg: Dictionary) -> float:
	return (core_a - core_b) + float(cfg.get("lead_level_weight", 4.0)) * (level_a - level_b)


## Palier de rattrapage (0, 1 ou 2) avec hystérésis : on entre à 10 / 25 et on sort sous 6 / 20.
static func lead_tier(delta: float, previous_tier: int, cfg: Dictionary) -> int:
	var entry: Array = cfg.get("lead_entry", [10.0, 25.0])
	var leave: Array = cfg.get("lead_exit", [6.0, 20.0])
	var tier := previous_tier
	while tier < 2 and delta >= float(entry[tier]):
		tier += 1
	while tier > 0 and delta < float(leave[tier - 1]):
		tier -= 1
	return tier


## Prime versée à l'équipe visée qui tue un envoi renforcé : κ(palier) × prix payé, bornée à `catchup_bounty_cap` × revenu
## propre des 60 dernières secondes déjà versé en prime (`bounty_paid_60s`) pour `own_income_60s`.
static func bounty(tier: int, price_paid: float, bounty_paid_60s: float, own_income_60s: float, cfg: Dictionary) -> float:
	var kappa := float((cfg.get("catchup_bounty", [0.0, 0.5, 0.9]) as Array)[clampi(tier, 0, 2)])
	var room := maxf(float(cfg.get("catchup_bounty_cap", 0.3)) * own_income_60s - bounty_paid_60s, 0.0)
	return minf(kappa * price_paid, room)
