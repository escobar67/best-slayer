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
				soonest = {"price": int(e["price"]), "kind": str(e["kind"]), "wait_s": wait,
					"unlock_s": float(e.get("unlock_s", 0.0))}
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


## Anti-rebond de la ligne « notre moitié déborde » (HUD PvP v2) : vrai quand la moitié SE MET à déborder (`over` et pas
## `was_over`) et que la dernière annonce date d'au moins `rearm_s` (horloge `now`, en s). Une pression qui oscille
## autour du seuil (22 → 23 → 22 → 23) ne relance donc pas la ligne ; la crémaillère et le « +n » restent, eux.
## Exemple : overflow_line_due(true, false, 30.0, 25.0, 12.0) → false (annoncée il y a 5 s).
static func overflow_line_due(over: bool, was_over: bool, now: float, last_shown: float, rearm_s: float) -> bool:
	return over and not was_over and now - last_shown >= rearm_s


## Pastilles des joueurs sous la jauge d'une équipe : une case par largeur voulue `widths`, rangées depuis le bord
## EXTÉRIEUR de `rect` (gauche pour notre équipe, droite pour l'adverse : `from_right`), séparées de `gap`. Si elles ne
## tiennent pas, toutes rétrécissent à parts égales : elles ne sortent jamais de `rect` et ne se chevauchent pas.
static func players_layout(widths: Array, rect: Rect2, from_right: bool, gap: float) -> Array[Rect2]:
	var out: Array[Rect2] = []
	var n := widths.size()
	if n == 0:
		return out
	var total := float(n - 1) * gap
	for w: Variant in widths:
		total += float(w)
	var cap := INF
	if total > rect.size.x:
		cap = maxf((rect.size.x - float(n - 1) * gap) / float(n), 0.0)
	var x := rect.end.x if from_right else rect.position.x
	for w: Variant in widths:
		var cw := minf(float(w), cap)
		if from_right:
			out.append(Rect2(x - cw, rect.position.y, cw, rect.size.y))
			x -= cw + gap
		else:
			out.append(Rect2(x, rect.position.y, cw, rect.size.y))
			x += cw + gap
	return out


## Bord gauche d'un repère de héros de largeur `total` centré sur `center_x`, gardé dans l'écran de largeur `view_w`
## avec `pad` px de marge : son nom n'est jamais coupé au bord (capture de la mort subite du 2026-12-17).
static func marker_left(center_x: float, total: float, view_w: float, pad: float) -> float:
	return clampf(center_x - total * 0.5, pad, maxf(view_w - pad - total, pad))


## Ligne (centre vertical) d'un repère de héros de demi-hauteur `half` : jamais au-dessus du bandeau du haut (bas à
## `stack_bottom`) ni sous le bas de l'écran `view_h`, pour ne pas passer sous les pastilles des joueurs.
static func marker_y(y: float, half: float, stack_bottom: float, view_h: float, pad: float) -> float:
	return clampf(y, stack_bottom + pad + half, maxf(view_h - pad - half, stack_bottom + pad + half))


## Part encore voilée du secteur d'attente de la Rancune (1 → 0) : attente avant l'ouverture des premiers envois
## (`next` = `next_cost`, attente `wait_s` sur une ouverture à `unlock_s` depuis le début du match). 0 sans attente.
static func wait_ratio(next: Dictionary) -> float:
	var wait := float(next.get("wait_s", 0.0))
	if wait <= 0.0:
		return 0.0
	return clampf(wait / maxf(float(next.get("unlock_s", wait)), 0.01), 0.0, 1.0)
