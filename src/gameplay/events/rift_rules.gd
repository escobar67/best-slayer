extends RefCounted
## La Faille (GDD Événements aléatoires, section « La Faille ») — règles pures, sans nœud ni interface.
## Réglages : `arena_waves.json` > `rift`. Le hasard vient du flux `rift` fourni par l'appelant (ADR-0007).
##
##   RiftRules.should_open(cfg, mode, wave, boss_next, busy, state, rng) → bool   (met `state` à jour)
##   RiftRules.wave_cfg(waves_cfg, cfg)                                   → réglages de vagues renforcés
##
## `state` : {"opened": nombre de Failles de la partie, "dry": pauses éligibles sans Faille, "last_wave": vague après
## laquelle la dernière Faille s'est ouverte (−10 sinon)}.


static func new_state() -> Dictionary:
	return {"opened": 0, "dry": 0, "last_wave": -10}


## Vrai si la pause qui suit la vague `wave` peut accueillir une Faille (sans tirage) : mode, vague minimale,
## pas de boss après la pause, pas d'autre point d'intérêt (`busy`), pas deux pauses de suite, plafond par partie.
static func eligible(cfg: Dictionary, mode: String, wave: int, boss_next: bool, busy: bool, state: Dictionary) -> bool:
	if cfg.is_empty() or boss_next or busy:
		return false
	var modes: Array = cfg.get("modes", [])
	if not modes.is_empty() and not modes.has(mode):
		return false
	if wave < int(cfg.get("from_wave", 2)):
		return false
	if int(state.get("opened", 0)) >= int(cfg.get("max_per_match", 5)):
		return false
	return wave - int(state.get("last_wave", -10)) > 1


## R-F1 : tirage de la Faille pour la pause qui suit la vague `wave`. Garantie après `pity` pauses éligibles sans
## Faille. Le tirage n'a lieu que si la pause est éligible (le flux n'avance pas sinon).
static func should_open(cfg: Dictionary, mode: String, wave: int, boss_next: bool, busy: bool, state: Dictionary,
		rng: RefCounted) -> bool:
	if not eligible(cfg, mode, wave, boss_next, busy, state):
		return false
	var pity := int(cfg.get("pity", 3))
	var forced := pity > 0 and int(state.get("dry", 0)) >= pity
	var open := forced or (rng != null and bool(rng.call("chance", clampf(float(cfg.get("chance", 0.35)), 0.0, 1.0))))
	if open:
		state["opened"] = int(state.get("opened", 0)) + 1
		state["dry"] = 0
		state["last_wave"] = wave
	else:
		state["dry"] = int(state.get("dry", 0)) + 1
	return open


## R-F3 : copie des réglages de vagues pour une vague de Faille (budget ×budget_mult, Élites +elite_bonus).
## Les PV et dégâts (×health_mult, ×damage_mult) s'appliquent à l'apparition des ennemis.
static func wave_cfg(waves_cfg: Dictionary, cfg: Dictionary) -> Dictionary:
	var out := waves_cfg.duplicate()
	var mult := maxf(float(cfg.get("budget_mult", 1.0)), 0.0)
	out["budget_base"] = float(waves_cfg.get("budget_base", 12.0)) * mult
	out["budget_growth"] = float(waves_cfg.get("budget_growth", 1.3)) * mult
	out["budget_growth_late"] = float(waves_cfg.get("budget_growth_late", 0.0)) * mult
	out["elite_base"] = float(waves_cfg.get("elite_base", 0.45)) + float(cfg.get("elite_bonus", 0.0))
	return out


## Durée de la pause : au moins `decision_time` quand une Faille attend une décision.
static func break_time(base: float, cfg: Dictionary, portal_open: bool) -> float:
	return maxf(base, float(cfg.get("decision_time", base))) if portal_open else base
