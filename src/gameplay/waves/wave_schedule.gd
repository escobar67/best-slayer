extends RefCounted
## Rythme des vagues (GDD Vagues & apparitions : F4 type de vague, F5 plafond d'ennemis vivants, R15 plafond global).
## Logique pure : configuration (`arena_waves.json`) et flux `waves` injectés ; l'état du tirage F4 est un
## Dictionary explicite `{normal_streak, last_special}`, sauvegardé avec la partie suspendue.

const GameRng := preload("res://src/core/game_rng.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")


## État initial du tirage F4.
static func new_special_state() -> Dictionary:
	return {"normal_streak": 0, "last_special": false}


## Vagues spéciales dont la condition est remplie à la vague `w` (clés triées).
static func eligible_specials(w: int, cfg: Dictionary) -> Array:
	var out: Array = []
	var specials: Dictionary = cfg.get("specials", {})
	for key: String in specials:
		var sp: Dictionary = specials[key]
		if sp.has("requires") and not WaveComposer.is_unlocked(str(sp["requires"]), w, cfg):
			continue
		if w < int(sp.get("min_wave", 0)):
			continue
		out.append(key)
	out.sort()
	return out


## F4 — renvoie la clé de la vague spéciale, ou "" pour une vague normale. Met `state` à jour.
## Avant `special_from_wave` : normale, la série ne compte pas. Juste après un boss (`after_boss`) : normale,
## sans compter dans la série (la garantie ne peut pas tomber sur une vague interdite). Jamais deux spéciales
## d'affilée ; spéciale garantie après `special_pity` normales comptées ; sinon `special_chance` (flux `waves`).
static func pick_special(w: int, state: Dictionary, after_boss: bool, cfg: Dictionary, waves: GameRng) -> String:
	if w < int(cfg.get("special_from_wave", 4)):
		return ""
	if after_boss:
		state["last_special"] = false
		return ""
	if bool(state.get("last_special", false)):
		state["last_special"] = false
		state["normal_streak"] = 1
		return ""
	var forced := int(state.get("normal_streak", 0)) >= int(cfg.get("special_pity", 5))
	if not forced and not waves.chance(float(cfg.get("special_chance", 0.25))):
		state["normal_streak"] = int(state.get("normal_streak", 0)) + 1
		return ""
	var options := eligible_specials(w, cfg)
	if options.is_empty():
		state["normal_streak"] = int(state.get("normal_streak", 0)) + 1
		return ""
	state["last_special"] = true
	state["normal_streak"] = 0
	return str(waves.pick(options))


## F5 + F7 + R15 — plafond d'ennemis vivants à `t_min` minutes, pour `heroes` héros, avec le multiplicateur
## de la vague spéciale en cours (`alive_mult`, Horde ×1,5). Toujours ≤ `max_alive_cap` (60).
static func max_alive(t_min: float, heroes: int, alive_mult: float, cfg: Dictionary) -> int:
	var ramp := clampf(t_min / float(cfg.get("max_alive_ramp_minutes", 20.0)), 0.0, 1.0)
	var start := float(cfg.get("max_alive_start", 6))
	var value := (start + (float(cfg.get("max_alive_end", 30)) - start) * ramp) * WaveComposer.coop_scale(heroes, cfg)
	return mini(roundi(value * alive_mult), int(cfg.get("max_alive_cap", 60)))


## Places libres pour de nouvelles annonces : plafond − vivants − cercles déjà annoncés (jamais négatif).
static func spawn_room(cap: int, alive: int, announced: int) -> int:
	return maxi(cap - alive - announced, 0)


## Échelle d'XP d'une gemme : palier de temps divisé par M(N) (GDD XP & niveaux, F7 de ce GDD).
static func xp_scale(tier: float, heroes: int, cfg: Dictionary) -> float:
	return tier / WaveComposer.coop_scale(heroes, cfg)
