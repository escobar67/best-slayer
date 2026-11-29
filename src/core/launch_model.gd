extends RefCounted
## Logique pure du lancement de partie et des textes du hub (GDD Menus & hub) : graine, modes, résumé du héros,
## lignes de statistiques du profil.

const SeedCode := preload("res://src/core/seed_code.gd")

const MODES := {
	"complete": "Partie complète  —  20 vagues, 3 boss",
	"tranche": "Tranche rapide  —  8 vagues + 1 boss (~5 min)",
}


## Texte de graine → {"ok": bool, "seed": int, "error": String}. Vide = au hasard (seed 0).
static func parse_seed(text: String) -> Dictionary:
	var t := text.strip_edges()
	if t == "":
		return {"ok": true, "seed": 0, "error": ""}
	var parsed := SeedCode.parse(t)
	if bool(parsed["ok"]):
		return {"ok": true, "seed": int(parsed["master"]), "error": ""}
	var upper := t.to_upper()
	var normalized_code := upper.replace("-", "").replace(" ", "")
	if upper.begins_with("BS-") or upper.begins_with("BS ") or (normalized_code.begins_with("BS") and normalized_code.length() == 16):
		return {"ok": false, "seed": 0, "error": "Code incomplet ou mal recopié."}
	var h := t.hash()
	return {"ok": true, "seed": h if h != 0 else 1, "error": ""}


static func format_time(seconds: float) -> String:
	return "%d:%02d" % [int(seconds) / 60, int(seconds) % 60] if seconds > 0.0 else "—"


## Lignes du Tableau des records à partir de profile.stats.
static func records_lines(stats: Dictionary) -> Array[String]:
	if stats.is_empty() or int(stats.get("played", 0)) == 0:
		return ["Aucune partie jouée pour l'instant.", "Franchis la Porte de l'Arène !"]
	var played := int(stats.get("played", 0))
	var won := int(stats.get("won", 0))
	var rate := "%d %%" % roundi(100.0 * won / played) if played > 0 else "—"
	return [
		"Parties jouées : %d" % played,
		"Victoires : %d  (%s)   ·   Défaites : %d   ·   Abandons : %d" % [won, rate, int(stats.get("lost", 0)), int(stats.get("abandoned", 0))],
		"Ennemis abattus : %d   ·   Dégâts infligés : %d" % [int(stats.get("kills", 0)), int(stats.get("damage_dealt", 0))],
		"Temps de jeu : %s   ·   Meilleur temps : %s" % [format_time(float(stats.get("time_played", 0.0))), format_time(float(stats.get("best_time", 0.0)))],
		"Meilleur niveau : %d" % int(stats.get("best_level", 0)),
	]


## Une ligne par héros joué (Tableau des records, GDD Menus & hub R5) : parties, victoires (taux), meilleur temps,
## meilleur niveau. `names` = {id: nom affiché}. Héros triés par parties jouées puis par id.
## Exemple : `hero_records_lines({"lame": {"played": 4, "won": 1}}, {"lame": "Lame"})`
##   → ["Lame : 4 parties  ·  1 victoire (25 %)  ·  meilleur temps —  ·  niv. max 0"]
static func hero_records_lines(hero_stats: Dictionary, names: Dictionary = {}) -> Array[String]:
	var ids: Array = hero_stats.keys().filter(func(k: Variant) -> bool:
		return typeof(hero_stats[k]) == TYPE_DICTIONARY and int((hero_stats[k] as Dictionary).get("played", 0)) > 0)
	ids.sort_custom(func(a: Variant, b: Variant) -> bool:
		var pa := int(hero_stats[a].get("played", 0))
		var pb := int(hero_stats[b].get("played", 0))
		return pa > pb if pa != pb else str(a) < str(b))
	var out: Array[String] = []
	for id: Variant in ids:
		var h: Dictionary = hero_stats[id]
		var played := int(h.get("played", 0))
		var won := int(h.get("won", 0))
		out.append("%s : %d partie%s  ·  %d victoire%s (%d %%)  ·  meilleur temps %s  ·  niv. max %d" % [
			str(names.get(id, str(id).capitalize())), played, "s" if played > 1 else "", won, "s" if won > 1 else "",
			roundi(100.0 * won / played), format_time(float(h.get("best_time", 0.0))), int(h.get("best_level", 0))])
	return out


const RESULT_LABELS :={"won": "Victoire", "lost": "Défaite", "abandoned": "Abandon"}


## Une ligne par partie de l'historique : date, héros, résultat, durée, niveau, code de graine canonique.
static func history_lines(history: Array) -> Array[String]:
	var out: Array[String] = []
	for e: Variant in history:
		if typeof(e) != TYPE_DICTIONARY:
			continue
		var d: Dictionary = e
		out.append("%s  ·  %s  ·  %s  ·  %s  ·  niv. %d  ·  %s" % [
			str(d.get("date", "")).left(10), str(d.get("hero", "?")).capitalize(),
			RESULT_LABELS.get(str(d.get("result", "")), "?"), format_time(float(d.get("duration", 0.0))),
			int(d.get("level", 0)), seed_code_of(d)])
	return out


## Code de graine canonique (BS-…) d'une entrée d'historique.
static func seed_code_of(entry: Dictionary) -> String:
	return SeedCode.encode(int(entry.get("seed", 0)))


## Texte du bouton « Reprendre la partie » : « Fantassin · vague 7 · 12:34 ».
static func resume_label(info: Dictionary) -> String:
	return "Reprendre la partie  —  %s · vague %d · %s" % [str(info.get("hero", "fantassin")).capitalize(),
		int(info.get("wave", 0)), format_time(float(info.get("elapsed", 0.0)))]


## Un héros est jouable s'il est débloqué dans le profil, ou si ses données n'ont pas de `unlock_condition`
## (héros du MVP, disponibles d'emblée tant que la Méta-progression n'a pas fixé de condition).
static func hero_available(hero_data: Dictionary, unlocked_in_profile: bool) -> bool:
	return unlocked_in_profile or not hero_data.has("unlock_condition")


## Entrées du Vestiaire : [{id, name, unlocked, condition}] ; `heroes` = {id: données}, `is_unlocked` = Callable(id) -> bool.
static func locker_entries(heroes: Dictionary, is_unlocked: Callable) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	var ids: Array = heroes.keys()
	ids.sort()
	for id: Variant in ids:
		var h: Dictionary = heroes[id]
		var open: bool = bool(is_unlocked.call(str(id)))
		out.append({"id": str(id), "name": str(h.get("name", id)), "unlocked": open,
			"condition": "" if open else str(h.get("unlock_condition", "Condition de déblocage à découvrir."))})
	return out


## Un héros verrouillé ne peut pas être choisi (CA-04) ; renvoie l'id retenu ou l'ancien choix.
static func pick_hero(entries: Array, wanted: String, current: String) -> String:
	for e: Variant in entries:
		if str((e as Dictionary)["id"]) == wanted and bool((e as Dictionary)["unlocked"]):
			return wanted
	return current


## Texte du bouton Suspendre dans la pause (texte du GDD).
static func suspend_hint(can_suspend: bool) -> String:
	return "Suspendre et quitter" if can_suspend else "Suspendre — Disponible à la fin de la vague"


## Fiche du héros pour la Vestiaire.
static func hero_lines(hero: Dictionary) -> Array[String]:
	var st: Dictionary = hero.get("stats", {})
	var atk: Dictionary = hero.get("attack", {})
	var skill: Dictionary = hero.get("skill", {})
	var ult: Dictionary = hero.get("ultimate", {})
	var combo: Array = atk.get("combo_damage", [])
	var skill_name := str(skill.get("name", "Lame boomerang"))
	var ultimate_text := str(ult.get("name", "%d lames, %d dégâts chacune" % [int(ult.get("blades", 0)), int(ult.get("damage", 0))]))
	return [
		"%s  —  %s" % [str(hero.get("name", "?")), str(hero.get("role", ""))],
		"PV %d   ·   Armure %d   ·   Vitesse %.1f m/s" % [int(st.get("max_health", 0)), int(st.get("armor", 0)), float(st.get("move_speed", 0))],
		"Attaque : combo de %d coups (%s dégâts), portée %.1f m" % [combo.size(), "/".join(combo.map(func(d): return str(int(d)))), float(atk.get("range", 0))],
		"Compétence : %s, %d dégâts de base, recharge %.1f s" % [skill_name, int(skill.get("damage", 0)), float(skill.get("cooldown", 0))],
		"Ultime : %s" % ultimate_text,
	]


## DPS glissant sur une fenêtre : `events` = [[t, dégâts]] ; renvoie dégâts/seconde sur les `window` dernières secondes.
static func rolling_dps(events: Array, now: float, window: float) -> float:
	var total := 0.0
	for e in events:
		if now - float(e[0]) <= window:
			total += float(e[1])
	return total / window
