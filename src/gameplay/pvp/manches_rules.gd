extends RefCounted
## Règles pures du mode PvP « Manches de la Faille » (GDD multijoueur-pvp.md D7, choix de Juan David du 2026-12-20) :
## duel 2v2 en manches courtes, première équipe à `rounds_to_win` manches. Aucune scène, aucun hasard : le directeur
## (`manches_director.gd`) lit l'état de la partie et applique ces fonctions. Réglages : `pvp.json > modes.manches`.
##
## - F-M1 : la Faille se referme (rayon en fonction du temps de manche) et blesse hors du cercle.
## - F-M2 : la Braise du centre se remplit pour une équipe seule à son contact ; pleine = manche gagnée.
## - F-M3 : verdict d'une manche (élimination, Braise, fin de prolongation à la part de PV, égalité).
## - F-M4 : fin du match (première à `rounds_to_win`, ou après `max_rounds` le meilleur score ; égalité : manche décisive).
## - F-M5 : offres entre deux manches (autant au gagnant qu'au perdant : revue systèmes du 2026-12-20).
## - F-M6 : prolongation après `round_max_s` (Braise rapide qui ne retombe pas) ; relèvement d'un allié par manche.
##
## Exemple : `ManchesRules.rift_radius(47.5, cfg["rift"])` → 12,5 m avec les réglages de base (18 → 7 m de 30 à 65 s).

const TEAMS: Array[String] = ["rouge", "bleu"]


## Équipe adverse de `team`.
static func other(team: String) -> String:
	return "bleu" if team == "rouge" else "rouge"


## F-M1 — rayon (m) de la Faille à `t` s de manche : `start_radius_m` jusqu'à `close_start_s`, puis linéaire jusqu'à
## `min_radius_m` à `close_end_s`. Ex. (18 → 7 m de 30 à 65 s) : t = 30 → 18 ; t = 47,5 → 12,5 ; t ≥ 65 → 7.
static func rift_radius(t: float, rift: Dictionary) -> float:
	var r0 := float(rift.get("start_radius_m", 18.0))
	var r1 := float(rift.get("min_radius_m", 7.0))
	var a := float(rift.get("close_start_s", 30.0))
	var b := maxf(float(rift.get("close_end_s", 65.0)), a + 0.001)
	if t <= a:
		return r0
	return lerpf(r0, r1, clampf((t - a) / (b - a), 0.0, 1.0))


## Vrai pendant les `warn_s` s qui précèdent la fermeture (annonce au HUD et au son).
static func rift_warning(t: float, rift: Dictionary) -> bool:
	var a := float(rift.get("close_start_s", 30.0))
	return t >= a - float(rift.get("warn_s", 5.0)) and t < a


## Vrai si la Faille se referme en ce moment (entre `close_start_s` et `close_end_s`).
static func rift_closing(t: float, rift: Dictionary) -> bool:
	return t > float(rift.get("close_start_s", 30.0)) and t < float(rift.get("close_end_s", 65.0))


## F-M1 — part des PV max retirée par seconde hors de la Faille à `t` s : `damage_share_per_s`, plus
## `damage_ramp_per_s` par seconde passée depuis le début de la fermeture (on ne peut pas camper dehors).
## Ex. (0,07 + 0,004/s, fermeture à 30 s) : t = 30 → 0,07 ; t = 80 → 0,27.
static func rift_damage_share(t: float, rift: Dictionary) -> float:
	var since := maxf(t - float(rift.get("close_start_s", 30.0)), 0.0)
	return float(rift.get("damage_share_per_s", 0.07)) + float(rift.get("damage_ramp_per_s", 0.0)) * since


## Vrai si le point `pos` (plan x, z ; centre de l'arène à l'origine) est hors du cercle de rayon `radius`.
static func outside_rift(pos: Vector3, radius: float) -> bool:
	return Vector2(pos.x, pos.z).length() > radius


## Vrai si la Braise du centre brûle (et se capture) à `t` s de manche.
static func braise_lit(t: float, braise: Dictionary) -> bool:
	return t >= float(braise.get("ignite_s", 40.0))


## F-M2 — avance la Braise d'un pas de `dt` s. `state` = {"team": équipe qui la remplit (« » : personne), "value": 0 à 1}.
## `present` = {"rouge": héros vivants à moins de `radius_m`, "bleu": …}.
## - une équipe seule : elle remplit (`dt / capture_s`, × `second_hero_mult` à deux héros ou plus) ; si l'autre équipe
##   avait commencé, elle vide d'abord sa part, jamais moins vite que la retombée seule (`decay_per_s`) ;
## - les deux équipes : rien ne bouge (contestée) ;
## - personne : la Braise retombe de `decay_per_s` par seconde.
## Renvoie le nouvel état, plus "contested" (bool). Ex. (7 s) : {team: "", value: 0}, rouge seul, dt 1 → {rouge, 0,143}.
static func braise_step(state: Dictionary, present: Dictionary, dt: float, braise: Dictionary) -> Dictionary:
	var team := str(state.get("team", ""))
	var value := clampf(float(state.get("value", 0.0)), 0.0, 1.0)
	var red := int(present.get("rouge", 0)) > 0
	var blue := int(present.get("bleu", 0)) > 0
	var count := maxi(int(present.get("rouge", 0)), int(present.get("bleu", 0)))
	var rate := dt / maxf(float(braise.get("capture_s", 7.0)), 0.01)
	if count >= 2:
		rate *= float(braise.get("second_hero_mult", 1.0))
	var decay := float(braise.get("decay_per_s", 0.15)) * dt
	if red and blue:
		return {"team": team, "value": value, "contested": true}
	if not red and not blue:
		value = maxf(value - decay, 0.0)
		return {"team": team if value > 0.0 else "", "value": value, "contested": false}
	var holder := "rouge" if red else "bleu"
	if team == "" or team == holder or value <= 0.0:
		return {"team": holder, "value": minf(value + rate, 1.0), "contested": false}
	value = maxf(value - maxf(rate, decay), 0.0)   # l'autre équipe avait commencé : on vide d'abord sa part
	return {"team": team if value > 0.0 else "", "value": value, "contested": false}


## Part de PV d'une équipe : somme des PV / somme des PV max de ses héros (un mort compte 0 PV). `heroes` : liste de
## {"health": float, "max": float, "dead": bool}. 0 si l'équipe est vide.
static func hp_share(heroes: Array) -> float:
	var hp := 0.0
	var top := 0.0
	for h: Dictionary in heroes:
		top += maxf(float(h.get("max", 0.0)), 0.0)
		if not bool(h.get("dead", false)):
			hp += clampf(float(h.get("health", 0.0)), 0.0, float(h.get("max", 0.0)))
	return hp / top if top > 0.0 else 0.0


## F-M3 — verdict de la manche à cet instant. `alive` = {"rouge": n, "bleu": n} héros vivants ; `braise` = état de
## `braise_step` ; `timed_out` : `round_max_s` atteint ; `shares` = {"rouge": part de PV, "bleu": …}.
## Ordre : élimination (les deux d'un coup = égalité), Braise pleine, temps écoulé (écart < `tie_share` = égalité).
## Renvoie {"decided": bool, "winner": équipe ou « », "reason": « elimination » | « wipe » | « braise » | « timeout » | « »}.
static func round_verdict(alive: Dictionary, braise: Dictionary, timed_out: bool, shares: Dictionary, cfg: Dictionary) -> Dictionary:
	var red := int(alive.get("rouge", 0))
	var blue := int(alive.get("bleu", 0))
	if red <= 0 and blue <= 0:
		return {"decided": true, "winner": "", "reason": "wipe"}
	if red <= 0 or blue <= 0:
		return {"decided": true, "winner": "rouge" if blue <= 0 else "bleu", "reason": "elimination"}
	if float(braise.get("value", 0.0)) >= 1.0 and str(braise.get("team", "")) in TEAMS:
		return {"decided": true, "winner": str(braise["team"]), "reason": "braise"}
	if timed_out:
		var a := float(shares.get("rouge", 0.0))
		var b := float(shares.get("bleu", 0.0))
		if absf(a - b) < float(cfg.get("tie_share", 0.02)):
			return {"decided": true, "winner": "", "reason": "timeout"}
		return {"decided": true, "winner": "rouge" if a > b else "bleu", "reason": "timeout"}
	return {"decided": false, "winner": "", "reason": ""}


## F-M4 — fin du match après une manche. `score` = {"rouge": n, "bleu": n}, `played` = manches jouées (nulles
## comprises). Première à `rounds_to_win` ; sinon, après `max_rounds` manches, le meilleur score ; à égalité, le match
## continue (manche décisive) : jamais de match nul. Renvoie {"over": bool, "winner": équipe ou « »}.
static func match_verdict(score: Dictionary, played: int, cfg: Dictionary) -> Dictionary:
	var need := int(cfg.get("rounds_to_win", 4))
	for team: String in TEAMS:
		if int(score.get(team, 0)) >= need:
			return {"over": true, "winner": team}
	var a := int(score.get("rouge", 0))
	var b := int(score.get("bleu", 0))
	if played >= int(cfg.get("max_rounds", 7)) and a != b:
		return {"over": true, "winner": "rouge" if a > b else "bleu"}
	return {"over": false, "winner": ""}


## Vrai si la manche suivante est une balle de match pour `team` (une manche de la victoire).
static func match_point(score: Dictionary, team: String, cfg: Dictionary) -> bool:
	return int(score.get(team, 0)) == int(cfg.get("rounds_to_win", 4)) - 1


## F-M6 — vrai en prolongation : `round_max_s` passé.
static func in_overtime(t: float, cfg: Dictionary) -> bool:
	return t >= float(cfg.get("round_max_s", 75.0))


## F-M6 — vrai quand la prolongation est finie (`round_max_s` + `overtime.max_s`) : verdict à la part de PV.
static func round_expired(t: float, cfg: Dictionary) -> bool:
	var ot: Dictionary = cfg.get("overtime", {})
	return t >= float(cfg.get("round_max_s", 75.0)) + float(ot.get("max_s", 25.0))


## F-M6 — réglages de Braise en vigueur à `t` s : en prolongation, `overtime.capture_s` et `overtime.decay_per_s`
## remplacent ceux de `braise` (prise rapide, pas de retombée).
static func braise_now(t: float, cfg: Dictionary) -> Dictionary:
	var b: Dictionary = (cfg.get("braise", {}) as Dictionary).duplicate()
	if in_overtime(t, cfg):
		var ot: Dictionary = cfg.get("overtime", {})
		b["capture_s"] = float(ot.get("capture_s", 3.0))
		b["decay_per_s"] = float(ot.get("decay_per_s", 0.0))
	return b


## F-M1 + F-M6 — part des PV max par seconde hors de la Faille, prolongation comprise (`overtime.rift_extra_share_per_s`).
static func rift_share_now(t: float, cfg: Dictionary) -> float:
	var extra := float((cfg.get("overtime", {}) as Dictionary).get("rift_extra_share_per_s", 0.0)) if in_overtime(t, cfg) else 0.0
	return rift_damage_share(t, cfg.get("rift", {})) + extra


## F-M6 — vrai si une équipe peut encore relever un allié : moins de `revive.per_round` relèvements dans la manche et
## avant `revive.lock_after_s` s de combat. Ex. (1 ; 60 s) : (0, 20 s) → vrai ; (1, 20 s) → faux ; (0, 61 s) → faux.
static func revive_allowed(used: int, t: float, revive: Dictionary) -> bool:
	return used < int(revive.get("per_round", 1)) and t < float(revive.get("lock_after_s", 60.0))


## F-M5 — offres données à `team` avant la manche suivante. `last_winner` : gagnant de la manche jouée (« » : égalité) ;
## `first` vrai avant la manche 1. Ex. (2 / 1 / 1 / 1) : première manche 2, puis 1 à chacun.
static func offers_for(team: String, last_winner: String, first: bool, cfg: Dictionary) -> int:
	var o: Dictionary = cfg.get("offers", {})
	if first:
		return int(o.get("first", 2))
	if last_winner == "":
		return int(o.get("draw", 1))
	return int(o.get("winner", 1)) if team == last_winner else int(o.get("loser", 1))


## Points de départ de `count` héros de `team` : rouge à x = −`spawn_x`, bleu à +`spawn_x`, écartés de `spawn_gap` m
## en z autour de l'axe (ordre des emplacements). Ex. (15 ; 3,5) : rouge, 2 héros → (−15, 0,1, −1,75), (−15, 0,1, 1,75).
static func spawn_points(team: String, count: int, cfg: Dictionary) -> Array[Vector3]:
	var x := float(cfg.get("spawn_x", 15.0)) * (-1.0 if team == "rouge" else 1.0)
	var gap := float(cfg.get("spawn_gap", 3.5))
	var out: Array[Vector3] = []
	for i in maxi(count, 0):
		out.append(Vector3(x, 0.1, (float(i) - float(count - 1) / 2.0) * gap))
	return out


## Lacet de la caméra au départ : tournée vers le centre (rouge regarde +x, bleu −x ; l'avant du pivot est −Z).
static func facing_yaw(team: String) -> float:
	return -PI / 2.0 if team == "rouge" else PI / 2.0


## Points de sortie des monstres de la Faille (le Gardien) : `count` points au bord du cercle (rayon `radius` − `inset`),
## sur l'axe nord-sud (loin des deux équipes), tournés d'un demi-pas à chaque sortie (`index`). Déterministe.
static func monster_spots(radius: float, count: int, index: int, inset: float) -> Array[Vector3]:
	var out: Array[Vector3] = []
	var r := maxf(radius - inset, 1.0)
	var n := maxi(count, 1)
	for i in count:
		var a := PI / 2.0 + TAU * float(i) / float(n) + (PI / float(n)) * 0.5 * float(index % 2)
		out.append(Vector3(cos(a) * r, 0.1, sin(a) * r))
	return out


## Résultat du match pour `team` : « won », « lost » ou « draw » (`winner` vide).
static func result_for(winner: String, team: String) -> String:
	if winner == "":
		return "draw"
	return "won" if winner == team else "lost"


## F-M8 — État « à terre » (choix de Juan David, 2026-12-21) : un héros tombé saigne `downed.bleed_s` s avant de
## sortir de la manche ; un adversaire qui reste `downed.execute_s` s près de lui (à `downed.execute_radius_m` m),
## sans allié de la victime dans ce rayon, l'achève. `entry` : {"t": heure de chute, "exec": achèvement en cours (s)}.
## `foes` / `mates` : héros vivants près du corps. Renvoie {"exec": s, "outcome": « » | « bled » | « executed »}.
## Ex. (8 s, 1,5 s) : 1 adversaire seul pendant 1,5 s → « executed » ; personne pendant 8 s → « bled ».
static func downed_step(entry: Dictionary, now: float, foes: int, mates: int, delta: float, downed: Dictionary) -> Dictionary:
	var exec := float(entry.get("exec", 0.0))
	if foes > 0 and mates == 0:
		exec += delta
	else:
		exec = 0.0
	if exec >= float(downed.get("execute_s", 1.5)):
		return {"exec": exec, "outcome": "executed"}
	if now - float(entry.get("t", now)) >= float(downed.get("bleed_s", 8.0)):
		return {"exec": exec, "outcome": "bled"}
	return {"exec": exec, "outcome": ""}


## Vrai si la manche à jouer décide du match pour les deux équipes : chacune à une manche de la victoire, ou dernière
## manche comptée (`max_rounds`) à égalité. Le Gardien ne sort que dans cette manche (`gardien.decisive_only`).
## Ex. (premier à 5, 9 au plus) : 4-4 → vrai ; 4-3 → faux ; 3-3 après 8 manches → vrai.
static func decisive_round(score: Dictionary, played: int, cfg: Dictionary) -> bool:
	var need := int(cfg.get("rounds_to_win", 4))
	var a := int(score.get("rouge", 0))
	var b := int(score.get("bleu", 0))
	if a == need - 1 and b == need - 1:
		return true
	return a == b and played >= int(cfg.get("max_rounds", 7)) - 1
