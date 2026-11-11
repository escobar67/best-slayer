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
	if t.to_upper().begins_with("BS"):
		var parsed := SeedCode.parse(t)
		if not bool(parsed["ok"]):
			return {"ok": false, "seed": 0, "error": "Code incomplet ou mal recopié."}
		return {"ok": true, "seed": int(parsed["master"]), "error": ""}
	var h := t.hash()
	return {"ok": true, "seed": h if h != 0 else 1, "error": ""}


static func format_time(seconds: float) -> String:
	return "%d:%02d" % [int(seconds) / 60, int(seconds) % 60] if seconds > 0.0 else "—"


## Lignes du Tableau des records à partir de profile.stats.
static func records_lines(stats: Dictionary) -> Array[String]:
	if stats.is_empty():
		return ["Aucune partie jouée pour l'instant.", "Franchis la Porte de l'Arène !"]
	var played := int(stats.get("played", 0))
	var won := int(stats.get("won", 0))
	var rate := "%d %%" % roundi(100.0 * won / played) if played > 0 else "—"
	return [
		"Parties jouées : %d" % played,
		"Victoires : %d  (%s)" % [won, rate],
		"Ennemis abattus : %d" % int(stats.get("kills", 0)),
		"Meilleur temps : %s" % format_time(float(stats.get("best_time", 0.0))),
		"Meilleur niveau : %d" % int(stats.get("best_level", 0)),
	]


## Fiche du héros pour la Garde-robe.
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
