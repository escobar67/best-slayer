extends RefCounted
## Méta-progression — logique pure (GDD design/gdd/meta-progression.md, ADR-0008, ADR-0009).
## Aucune puissance : ce modèle ne produit que des points de maîtrise (PM), un rang, des objectifs accomplis et
## des déblocages de variété (héros, titres). Il ne lit ni n'écrit aucun fichier : `cfg` est le domaine `meta`
## de GameData (assets/data/meta.json), `profile` le dictionnaire du profil.
##
## Exemple :
##   var cfg := GameData.get_domain("meta")
##   MetaModel.match_pm("won", 70, cfg)        # → {"raw": 100, "gained": 100, "capped": false}
##   MetaModel.rank_for(300, cfg)              # → 2  (100 × 2^1,5 = 283)

const DEFAULT_PM_MAX := 120
const DEFAULT_RANK_BASE := 100.0
const DEFAULT_RANK_EXPONENT := 1.5
const DEFAULT_RANK_MAX := 50


# --- F1 : points de maîtrise d'une partie --------------------------------------------------------

## F1 — `PM = min(pm_max, objectifs + bonus de victoire)`. `objectives_pm` = somme des valeurs des objectifs
## actifs atteints. Une partie abandonnée rapporte 0 PM ; une défaite ne reçoit pas le bonus de victoire.
## Renvoie {"raw": int, "gained": int, "capped": bool, "victory_bonus": int}.
## Exemple : `match_pm("won", 200, {"pm_max": 120, "victory_bonus": 30})` → gained 120, capped true.
static func match_pm(result: String, objectives_pm: int, cfg: Dictionary) -> Dictionary:
	if result == "abandoned":
		return {"raw": 0, "gained": 0, "capped": false, "victory_bonus": 0}
	var bonus := maxi(int(cfg.get("victory_bonus", 0)), 0) if result == "won" else 0
	var raw := maxi(objectives_pm, 0) + bonus
	var cap := maxi(int(cfg.get("pm_max", DEFAULT_PM_MAX)), 0)
	return {"raw": raw, "gained": mini(raw, cap), "capped": raw > cap, "victory_bonus": bonus}


# --- F2 : rang de maîtrise -----------------------------------------------------------------------

## Rang maximal (meta.json > rank.max).
static func rank_max(cfg: Dictionary) -> int:
	return maxi(int(_rank_cfg(cfg).get("max", DEFAULT_RANK_MAX)), 0)


## F2 — PM cumulés nécessaires pour atteindre `rank` : `base × rank^exponent`, arrondi. Rang 0 = 0 PM.
## Exemple : `rank_threshold(4, cfg)` → 800.
static func rank_threshold(rank: int, cfg: Dictionary) -> int:
	if rank <= 0:
		return 0
	var r := _rank_cfg(cfg)
	return roundi(float(r.get("base", DEFAULT_RANK_BASE)) * pow(float(rank), float(r.get("exponent", DEFAULT_RANK_EXPONENT))))


## Rang atteint avec `pm_total` PM cumulés : le plus grand rang dont le palier est atteint, borné à `rank.max`.
## Monotone : plus de PM ne donne jamais un rang plus bas.
static func rank_for(pm_total: int, cfg: Dictionary) -> int:
	var rank := 0
	var top := rank_max(cfg)
	while rank < top and rank_threshold(rank + 1, cfg) <= pm_total:
		rank += 1
	return rank


## Avancement vers le rang suivant : {"rank", "floor", "next", "ratio"} ; `ratio` vaut 1 au rang maximal.
static func rank_progress(pm_total: int, cfg: Dictionary) -> Dictionary:
	var rank := rank_for(pm_total, cfg)
	var floor_pm := rank_threshold(rank, cfg)
	if rank >= rank_max(cfg):
		return {"rank": rank, "floor": floor_pm, "next": floor_pm, "ratio": 1.0}
	var next_pm := rank_threshold(rank + 1, cfg)
	var span := maxi(next_pm - floor_pm, 1)
	return {"rank": rank, "floor": floor_pm, "next": next_pm, "ratio": clampf(float(pm_total - floor_pm) / span, 0.0, 1.0)}


static func _rank_cfg(cfg: Dictionary) -> Dictionary:
	var r: Variant = cfg.get("rank", {})
	return r if typeof(r) == TYPE_DICTIONARY else {}


# --- Objectifs de maîtrise -----------------------------------------------------------------------

## Valeur d'une métrique de partie, ou `null` si elle n'existe pas dans `run` (un objectif sans mesure échoue).
## `run` = {result, hero, duration, kills, level, damage_dealt, wave, max_streak, bosses_killed, best_boss_time,
## respawns_used}. `completed` et `won` sont dérivées du résultat. Les clés inconnues sont ignorées.
static func metric_value(run: Dictionary, metric: String) -> Variant:
	match metric:
		"completed":
			return 1.0 if str(run.get("result", "")) in ["won", "lost"] else 0.0
		"won":
			return 1.0 if str(run.get("result", "")) == "won" else 0.0
		"best_boss_time":
			# Sans boss vaincu, pas de temps : « en moins de X s » ne doit pas réussir avec 0.
			return float(run["best_boss_time"]) if float(run.get("best_boss_time", 0.0)) > 0.0 else null
	if not run.has(metric) or not (typeof(run[metric]) in [TYPE_INT, TYPE_FLOAT]):
		return null
	return float(run[metric])


## Vrai si la condition `{metric, op, value, hero?, result?}` est remplie par la partie `run`.
## Exemple : `condition_met({"metric": "wave", "op": ">=", "value": 5}, {"result": "lost", "wave": 7})` → true.
static func condition_met(cond: Dictionary, run: Dictionary) -> bool:
	if str(run.get("result", "")) == "abandoned":
		return false
	if cond.has("hero") and str(cond["hero"]) != str(run.get("hero", "")):
		return false
	if cond.has("result") and str(cond["result"]) != str(run.get("result", "")):
		return false
	var v: Variant = metric_value(run, str(cond.get("metric", "")))
	if v == null:
		return false
	var target := float(cond.get("value", 0))
	match str(cond.get("op", ">=")):
		">=":
			return float(v) >= target
		"<=":
			return float(v) <= target
		"==":
			return is_equal_approx(float(v), target)
	return false


## Identifiants de tous les objectifs, dans l'ordre du fichier.
static func objective_ids(cfg: Dictionary) -> Array[String]:
	var out: Array[String] = []
	for o: Variant in cfg.get("objectives", []):
		if typeof(o) == TYPE_DICTIONARY:
			out.append(str((o as Dictionary).get("id", "")))
	return out


## L'objectif `id`, ou {} s'il n'existe plus dans les données.
static func objective(id: String, cfg: Dictionary) -> Dictionary:
	for o: Variant in cfg.get("objectives", []):
		if typeof(o) == TYPE_DICTIONARY and str((o as Dictionary).get("id", "")) == id:
			return o
	return {}


## Objectifs de `active_ids` atteints par la partie `run` (aucun si elle est abandonnée).
static func achieved_objectives(active_ids: Array, run: Dictionary, cfg: Dictionary) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for id: Variant in active_ids:
		var o := objective(str(id), cfg)
		if not o.is_empty() and condition_met(o, run):
			out.append(o)
	return out


# --- Rotation (déterministe, sans hasard) --------------------------------------------------------

## Point de départ de la rotation, dérivé de l'identifiant de profil (stable d'une machine à l'autre : somme des
## codes des caractères, pas `hash()`). Deux profils ne commencent pas par les mêmes objectifs.
static func start_cursor(profile_id: String, cfg: Dictionary) -> int:
	var n := objective_ids(cfg).size()
	if n == 0:
		return 0
	var sum := 0
	for i in profile_id.length():
		sum += profile_id.unicode_at(i)
	return sum % n


## Complète la liste des objectifs actifs jusqu'à `active_objectives`, en parcourant la liste des données à
## partir de `cursor`, sans reprendre un objectif actif ni un objectif déjà accompli. Quand il ne reste plus assez
## d'objectifs non accomplis, le cycle recommence (la liste des accomplis est vidée).
## Renvoie {"active": Array, "completed": Array, "cursor": int} (copies ; les entrées ne sont pas modifiées).
static func refill(active: Array, completed: Array, cursor: int, cfg: Dictionary) -> Dictionary:
	var ids := objective_ids(cfg)
	var n := ids.size()
	var act: Array = active.filter(func(id: Variant) -> bool: return ids.has(str(id)))
	var done: Array = completed.filter(func(id: Variant) -> bool: return ids.has(str(id)))
	var want := mini(maxi(int(cfg.get("active_objectives", 3)), 0), n)
	var cur := posmod(cursor, n) if n > 0 else 0
	var scanned := 0
	var guard := 0
	while act.size() < want and guard < 3 * n + 3:
		guard += 1
		if scanned >= n:
			done.clear()   # tout est accompli (ou actif) : nouveau cycle
			scanned = 0
		var id := ids[cur]
		cur = (cur + 1) % n
		scanned += 1
		if act.has(id) or done.has(id):
			continue
		act.append(id)
		scanned = 0
	return {"active": act, "completed": done, "cursor": cur}


# --- Bloc « meta » du profil ---------------------------------------------------------------------

## Bloc méta d'un profil neuf : 0 PM, objectifs actifs tirés de la rotation, aucun titre équipé.
static func new_block(profile_id: String, cfg: Dictionary) -> Dictionary:
	var r := refill([], [], start_cursor(profile_id, cfg), cfg)
	return {"pm": 0, "active": r["active"], "completed": r["completed"], "cursor": r["cursor"],
		"since_rotation": 0, "recent": [], "title": ""}


## Bloc méta du profil, complété par les valeurs par défaut (profil ancien ou champ manquant). Ne modifie pas `profile`.
static func block(profile: Dictionary, cfg: Dictionary) -> Dictionary:
	var out := new_block(str(profile.get("profile_id", "")), cfg)
	var stored: Variant = profile.get("meta", {})
	if typeof(stored) == TYPE_DICTIONARY:
		for k: Variant in stored:
			out[k] = (stored as Dictionary)[k]
		if (stored as Dictionary).has("active"):
			var r := refill(out["active"], out["completed"], int(out["cursor"]), cfg)
			out["active"] = r["active"]
			out["completed"] = r["completed"]
			out["cursor"] = r["cursor"]
	return out


# --- Déblocages (héros, titres) ------------------------------------------------------------------

## Entrées de déblocage d'un genre donné (`hero` ou `title`).
static func unlocks_of(kind: String, cfg: Dictionary) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for u: Variant in cfg.get("unlocks", []):
		if typeof(u) == TYPE_DICTIONARY and str((u as Dictionary).get("kind", "")) == kind:
			out.append(u)
	return out


## L'entrée de déblocage `id`, ou {}.
static func unlock_entry(id: String, cfg: Dictionary) -> Dictionary:
	for u: Variant in cfg.get("unlocks", []):
		if typeof(u) == TYPE_DICTIONARY and str((u as Dictionary).get("id", "")) == id:
			return u
	return {}


## Vrai si l'entrée se débloque avec cette partie (défi unique : une condition suffit) ou avec ce rang (CA-05).
static func unlock_earned(entry: Dictionary, run: Dictionary, rank: int) -> bool:
	if bool(entry.get("default", false)):
		return true
	if entry.has("rank") and rank >= int(entry["rank"]):
		return true
	for c: Variant in entry.get("challenges", []):
		if typeof(c) == TYPE_DICTIONARY and condition_met(c, run):
			return true
	return false


## Vrai si le Vestiaire doit verrouiller ce héros : la clé `unlock_all_heroes` est à false, le héros a une entrée
## de déblocage non acquise d'office, et le profil ne l'a pas débloqué.
static func hero_locked(hero_id: String, profile_unlocks: Array, cfg: Dictionary) -> bool:
	if bool(cfg.get("unlock_all_heroes", true)):
		return false
	var entry := unlock_entry(hero_id, cfg)
	if entry.is_empty() or str(entry.get("kind", "")) != "hero" or bool(entry.get("default", false)):
		return false
	return not profile_unlocks.has(hero_id)


## Texte du défi d'un héros (affiché au Vestiaire quand il est verrouillé).
static func hero_challenge_label(hero_id: String, cfg: Dictionary) -> String:
	return str(unlock_entry(hero_id, cfg).get("label", ""))


## Données du héros pour le Vestiaire : si le héros est verrouillé, une copie portant `unlock_condition` (le texte
## du défi), que `LaunchModel.hero_available` / `locker_entries` savent déjà afficher ; sinon `hero_data` tel quel.
static func with_hero_lock(hero_data: Dictionary, hero_id: String, profile_unlocks: Array, cfg: Dictionary) -> Dictionary:
	if not hero_locked(hero_id, profile_unlocks, cfg):
		return hero_data
	var out := hero_data.duplicate()
	out["unlock_condition"] = hero_challenge_label(hero_id, cfg)
	return out


## `hero_id` s'il est jouable, sinon le premier héros acquis d'office (un héros verrouillé n'est jamais lancé).
static func allowed_hero(hero_id: String, profile_unlocks: Array, cfg: Dictionary) -> String:
	if not hero_locked(hero_id, profile_unlocks, cfg):
		return hero_id
	for u in unlocks_of("hero", cfg):
		if bool(u.get("default", false)):
			return str(u["id"])
	return hero_id


## Titre suivant dans le cycle « aucun → titres possédés (ordre des données) → aucun ».
static func next_title(current: String, owned: Array, cfg: Dictionary) -> String:
	var cycle: Array[String] = [""]
	for t in unlocks_of("title", cfg):
		if owned.has(str(t["id"])):
			cycle.append(str(t["id"]))
	return cycle[(cycle.find(current) + 1) % cycle.size()]


## Nom affiché d'un déblocage (héros ou titre) ; "" si inconnu.
static func unlock_name(id: String, cfg: Dictionary) -> String:
	return str(unlock_entry(id, cfg).get("name", ""))


# --- Fin de partie -------------------------------------------------------------------------------

## Applique une partie terminée au profil (modifié sur place : `meta`, `unlocks`, `titles`) et renvoie le bilan
## affiché par l'écran de fin :
## {"pm_gained", "pm_raw", "capped", "victory_bonus", "pm_total", "rank_before", "rank_after", "progress",
##  "accomplished": [{id, label, pm}], "unlocked": [{id, kind, name}], "active": [ids]}.
## Une partie abandonnée ne rapporte rien et ne fait pas tourner les objectifs.
static func apply_match(profile: Dictionary, run: Dictionary, cfg: Dictionary) -> Dictionary:
	var meta := block(profile, cfg)
	var result := str(run.get("result", ""))
	var rank_before := rank_for(int(meta["pm"]), cfg)
	var achieved := achieved_objectives(meta["active"], run, cfg)
	var sum := 0
	var accomplished: Array[Dictionary] = []
	for o in achieved:
		sum += int(o.get("pm", 0))
		accomplished.append({"id": str(o["id"]), "label": str(o.get("label", "")), "pm": int(o.get("pm", 0))})
	var pm := match_pm(result, sum, cfg)
	meta["pm"] = int(meta["pm"]) + int(pm["gained"])
	var rank_after := rank_for(int(meta["pm"]), cfg)
	if result != "abandoned":
		var active: Array = (meta["active"] as Array).duplicate()
		var completed: Array = (meta["completed"] as Array).duplicate()
		for o in achieved:
			active.erase(str(o["id"]))
			completed.append(str(o["id"]))
		if achieved.is_empty():
			meta["since_rotation"] = int(meta["since_rotation"]) + 1
			if int(meta["since_rotation"]) >= maxi(int(cfg.get("rotation_every_matches", 4)), 1):
				active.clear()
				meta["since_rotation"] = 0
		else:
			meta["since_rotation"] = 0
		var r := refill(active, completed, int(meta["cursor"]), cfg)
		meta["active"] = r["active"]
		meta["completed"] = r["completed"]
		meta["cursor"] = r["cursor"]
	# Déblocages : jamais retirés, jamais donnés par une partie abandonnée (sauf par le rang déjà atteint).
	var heroes: Array = (profile.get("unlocks", []) as Array).duplicate()
	var titles: Array = (profile.get("titles", []) as Array).duplicate()
	var unlocked: Array[Dictionary] = []
	for u: Variant in cfg.get("unlocks", []):
		if typeof(u) != TYPE_DICTIONARY:
			continue
		var entry: Dictionary = u
		var id := str(entry.get("id", ""))
		var owned: Array = heroes if str(entry.get("kind", "")) == "hero" else titles
		if owned.has(id) or not unlock_earned(entry, run, rank_after):
			continue
		owned.append(id)
		if not bool(entry.get("default", false)):
			unlocked.append({"id": id, "kind": str(entry.get("kind", "")), "name": str(entry.get("name", id))})
	var recent: Array = (meta["recent"] as Array).duplicate()
	for u in unlocked:
		recent.push_front(u)
	while recent.size() > maxi(int(cfg.get("recent_unlocks_size", 5)), 0):
		recent.pop_back()
	meta["recent"] = recent
	profile["unlocks"] = heroes
	profile["titles"] = titles
	profile["meta"] = meta
	return {"pm_gained": int(pm["gained"]), "pm_raw": int(pm["raw"]), "capped": bool(pm["capped"]),
		"victory_bonus": int(pm["victory_bonus"]), "pm_total": int(meta["pm"]), "rank_before": rank_before,
		"rank_after": rank_after, "progress": rank_progress(int(meta["pm"]), cfg), "accomplished": accomplished,
		"unlocked": unlocked, "active": (meta["active"] as Array).duplicate()}


# --- Migration du profil (v2 → v3) ---------------------------------------------------------------

## Ajoute le bloc `meta` à un profil d'avant la méta-progression. Un profil qui a déjà joué garde tous les
## héros (ils étaient tous jouables) ; un profil sans partie ne reçoit que les héros acquis d'office. Pure.
static func migrate_profile(p: Dictionary, cfg: Dictionary) -> Dictionary:
	var out := p.duplicate(true)
	var heroes: Array = out.get("unlocks", []) if typeof(out.get("unlocks")) == TYPE_ARRAY else []
	var st: Variant = out.get("stats", {})
	var played := int((st as Dictionary).get("played", 0)) if typeof(st) == TYPE_DICTIONARY else 0
	for u in unlocks_of("hero", cfg):
		var id := str(u["id"])
		if not heroes.has(id) and (played > 0 or bool(u.get("default", false))):
			heroes.append(id)
	out["unlocks"] = heroes
	if typeof(out.get("titles")) != TYPE_ARRAY:
		out["titles"] = []
	if typeof(out.get("meta")) != TYPE_DICTIONARY:
		out["meta"] = new_block(str(out.get("profile_id", "")), cfg)
	return out


# --- Contrat « aucune puissance » (CA-01) --------------------------------------------------------

const UNLOCK_KINDS := ["hero", "title"]
const UNLOCK_KEYS := ["id", "kind", "name", "label", "default", "challenges", "rank"]
const CONDITION_KEYS := ["metric", "op", "value", "hero", "result"]
## Clés qui trahiraient une puissance persistante, où qu'elles soient dans une entrée de déblocage.
const POWER_KEYS := ["modifiers", "modifier", "stats", "stat", "layer", "source", "bonus", "damage", "health",
	"armor", "speed", "cost", "discount", "rerolls", "reroll", "gold", "currency", "item", "items", "start_item",
	"power", "xp", "effect", "effects"]


## Erreurs de contrat des déblocages : genre inconnu, clé hors liste, clé de puissance. Vide = conforme (CA-01).
## Exemple : `contract_errors({"unlocks": [{"id": "x", "kind": "hero", "modifiers": []}]})` → 1 erreur.
static func contract_errors(cfg: Dictionary) -> Array[String]:
	var errors: Array[String] = []
	for u: Variant in cfg.get("unlocks", []):
		if typeof(u) != TYPE_DICTIONARY:
			errors.append("déblocage qui n'est pas un objet")
			continue
		var entry: Dictionary = u
		var id := str(entry.get("id", "?"))
		if not UNLOCK_KINDS.has(str(entry.get("kind", ""))):
			errors.append("%s : genre inconnu « %s »" % [id, str(entry.get("kind", ""))])
		for k: Variant in entry:
			if not UNLOCK_KEYS.has(str(k)):
				errors.append("%s : clé non autorisée « %s »" % [id, str(k)])
		for c: Variant in entry.get("challenges", []):
			if typeof(c) != TYPE_DICTIONARY:
				errors.append("%s : défi qui n'est pas un objet" % id)
				continue
			for k: Variant in c:
				if not CONDITION_KEYS.has(str(k)):
					errors.append("%s : clé de défi non autorisée « %s »" % [id, str(k)])
		for k in _keys_deep(entry):
			if POWER_KEYS.has(k):
				errors.append("%s : clé de puissance « %s »" % [id, k])
	return errors


static func _keys_deep(v: Variant) -> Array[String]:
	var out: Array[String] = []
	if typeof(v) == TYPE_DICTIONARY:
		for k: Variant in v:
			out.append(str(k))
			out.append_array(_keys_deep((v as Dictionary)[k]))
	elif typeof(v) == TYPE_ARRAY:
		for e: Variant in v:
			out.append_array(_keys_deep(e))
	return out
