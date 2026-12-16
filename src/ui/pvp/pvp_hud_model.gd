extends RefCounted
## Calculs purs du HUD PvP (Débordement, lot 5) : textes d'horloge, coût du prochain envoi, part des dégâts au boss
## commun, déplacement du curseur du menu d'envois et choix de l'affixe. Aucune valeur de jeu n'est modifiée ici.
##
##   PvpHudModel.clock_text(725.0)                     # "12:05"
##   PvpHudModel.next_cost(entries)                    # {"price": 7, "kind": "pack", "wait_s": 0.0}
##   PvpHudModel.boss_share(300.0, 100.0)              # 0.75

## Motifs de refus affichés sur une arche (clé courte) ; tout autre motif : « indisponible ».
const REASONS := ["locked", "funds", "cap", "full", "cooldown", "active", "pending", "unconfirmed", "unknown"]


## « m:ss » d'une durée en secondes (jamais négative).
static func clock_text(seconds: float) -> String:
	var s := maxi(int(seconds), 0)
	return "%d:%02d" % [s / 60, s % 60]


## Prochain envoi possible : le moins cher des envois déjà ouverts ({price, kind, wait_s: 0}) ; si aucun n'est ouvert,
## celui qui ouvrira le premier ({price, kind, wait_s > 0}). {} si le menu est vide. `now` = horloge du mode.
static func next_cost(entries: Array, now: float) -> Dictionary:
	var best := {}
	var soonest := {}
	for e: Dictionary in entries:
		if str(e.get("reason", "")) == "locked":
			var wait := maxf(float(e.get("unlock_s", 0.0)) - now, 0.0)
			if soonest.is_empty() or wait < float(soonest["wait_s"]) \
					or (is_equal_approx(wait, float(soonest["wait_s"])) and int(e["price"]) < int(soonest["price"])):
				soonest = {"price": int(e["price"]), "kind": str(e["kind"]), "wait_s": wait}
		elif best.is_empty() or int(e["price"]) < int(best["price"]):
			best = {"price": int(e["price"]), "kind": str(e["kind"]), "wait_s": 0.0}
	return best if not best.is_empty() else soonest


## Part de MES dégâts au boss commun (0 à 1) ; 0,5 tant que personne ne l'a touché.
static func boss_share(mine: float, theirs: float) -> float:
	var total := maxf(mine, 0.0) + maxf(theirs, 0.0)
	return 0.5 if total <= 0.0 else clampf(maxf(mine, 0.0) / total, 0.0, 1.0)


## Curseur déplacé de `step` dans une liste de `count` entrées, en boucle (−1 depuis 0 → dernière).
static func cycle(index: int, step: int, count: int) -> int:
	return 0 if count <= 0 else posmod(index + step, count)


## Clé de traduction du motif de refus `reason` (« » si l'envoi est permis).
static func reason_key(reason: String) -> String:
	if reason == "":
		return ""
	return "pvp.refuse." + (reason if REASONS.has(reason) else "unknown")


## Clé de traduction courte (étiquette d'arche) du motif `reason`.
static func reason_tag_key(reason: String) -> String:
	if reason == "":
		return ""
	return "pvp.tag." + (reason if REASONS.has(reason) else "unknown")


## Secondes à afficher à côté d'un motif : attente d'ouverture (locked) ou recharge d'équipe (cooldown), sinon 0.
static func reason_wait(entry: Dictionary, now: float) -> float:
	match str(entry.get("reason", "")):
		"locked":
			return maxf(float(entry.get("unlock_s", 0.0)) - now, 0.0)
		"cooldown":
			return maxf(float(entry.get("cooldown_left", 0.0)), 0.0)
	return 0.0
