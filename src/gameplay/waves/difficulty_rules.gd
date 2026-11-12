extends RefCounted
## Niveaux de difficulté choisis au lancement (GDD Gestion de partie R5b, `arena_waves.json` → difficulties).
## Logique pure : `apply` renvoie une copie de la configuration des vagues où les multiplicateurs du niveau sont
## déjà posés (budget, plafond d'ennemis vivants, PV et dégâts des ennemis, réapparitions). Les boss ne changent pas.
##
## Exemple :
##   var cfg := DifficultyRules.apply(GameData.get_domain("arena_waves"), "cauchemar")
##   cfg["solo_respawns"]   # 0 : une seule vie


## Identifiants des niveaux dans l'ordre des données (pour le menu).
static func ids(cfg: Dictionary) -> Array[String]:
	var out: Array[String] = []
	for id: String in (cfg.get("difficulties", {}) as Dictionary):
		if not id.begins_with("_"):
			out.append(id)
	return out


## Niveau effectif : `id` s'il existe, sinon le niveau par défaut des données.
static func resolve(cfg: Dictionary, id: String) -> String:
	var table: Dictionary = cfg.get("difficulties", {})
	if table.has(id) and not id.begins_with("_"):
		return id
	return str(cfg.get("default_difficulty", "normal"))


## Réglages du niveau `id` (après `resolve`) ; {} si la table est absente.
static func level(cfg: Dictionary, id: String) -> Dictionary:
	return (cfg.get("difficulties", {}) as Dictionary).get(resolve(cfg, id), {})


## Copie de `cfg` avec le niveau `id` appliqué. Sans table de difficultés, renvoie une copie inchangée.
static func apply(cfg: Dictionary, id: String) -> Dictionary:
	var out := cfg.duplicate(true)
	var lv := level(cfg, id)
	out["difficulty"] = resolve(cfg, id)
	if lv.is_empty():
		return out
	var budget_mult := float(lv.get("budget_mult", 1.0))
	for key in ["budget_base", "budget_growth", "budget_growth_late"]:
		if out.has(key):
			out[key] = float(out[key]) * budget_mult
	var alive_mult := float(lv.get("alive_mult", 1.0))
	for key in ["max_alive_start", "max_alive_end"]:
		if out.has(key):
			out[key] = float(out[key]) * alive_mult
	out["enemy_health_mult"] = float(lv.get("enemy_health_mult", 1.0))
	out["enemy_damage_mult"] = float(lv.get("enemy_damage_mult", 1.0))
	if lv.has("respawns"):
		out["solo_respawns"] = int(lv["respawns"])
	return out
