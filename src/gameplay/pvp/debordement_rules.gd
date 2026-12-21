extends RefCounted
## Règles du mode Débordement (GDD multijoueur-pvp.md D2, formules F-P9 et F-P10) en fonctions pures : zones de l'arène en
## miroir, pli des apparitions dans une moitié, calendrier des Brèches, perte du Fanal par débordement et par coups de
## héros, coque d'ouverture, vainqueur. Données : `layout` = `arena_debordement.json > layout`, `deb` =
## `pvp.json > modes.debordement`.
##
## Repère : moitié « rouge » à x < 0, moitié « bleu » à x > 0, fosse du boss commun (« centre ») dans le cercle de rayon
## `pit_radius` autour de l'origine. Le mur central suit l'axe x = 0.
##
## Exemple :
##   DebordementRules.zone_of(Vector3(-5, 0, 12), layout)        # "rouge"
##   DebordementRules.breach_state(155.0, deb)["open"]             # true (première Brèche, de 2:30 à 3:15)
##   DebordementRules.overflow_loss_per_s(24.0, false, deb)       # 2.4 PV/s (F-P9 : 6 ennemis de trop × 0,4)

const TEAMS: Array[String] = ["rouge", "bleu"]
## Calque des Brèches ouvertes : seuls les monstres du Débordement le voient (bit 6), les héros passent.
const ENEMY_ONLY_LAYER := 32


## Équipe adverse.
static func other(team: String) -> String:
	return "bleu" if team == "rouge" else "rouge"


## Signe de la moitié d'une équipe sur l'axe x : −1 pour « rouge », +1 pour « bleu ».
static func side(team: String) -> float:
	return -1.0 if team == "rouge" else 1.0


## Zone d'un point : « centre » (fosse du boss), sinon « rouge » ou « bleu » selon le côté du mur.
static func zone_of(pos: Vector3, layout: Dictionary) -> String:
	if Vector2(pos.x, pos.z).length() < float(layout.get("pit_radius", 8.0)):
		return "centre"
	return "rouge" if pos.x < 0.0 else "bleu"


## Symétrique d'un point par rapport au mur (x → −x).
static func mirror(pos: Vector3) -> Vector3:
	return Vector3(-pos.x, pos.y, pos.z)


## Ramène un point quelconque de l'arène dans la moitié de `team` : |x| borné entre le mur (+ `spawn_wall_clear`) et le
## muret extérieur (− `spawn_edge`), z borné de même, et poussé hors de la fosse (+ `spawn_pit_clear`) le long de z.
## `half` = demi-côté jouable de la cour. Sans hasard : même point d'entrée, même point de sortie.
static func fold(pos: Vector3, team: String, layout: Dictionary, half: float) -> Vector3:
	var inner := float(layout.get("spawn_wall_clear", 3.0))
	var outer := half - float(layout.get("spawn_edge", 1.5))
	var x := clampf(absf(pos.x), inner, outer) * side(team)
	var z := clampf(pos.z, -outer, outer)
	var keep := float(layout.get("pit_radius", 8.0)) + float(layout.get("spawn_pit_clear", 3.0))
	if Vector2(x, z).length() < keep:
		var dz := sqrt(maxf(keep * keep - x * x, 0.0))
		z = dz if z >= 0.0 else -dz
	return Vector3(x, pos.y, z)


## Position du Fanal de `team` (au fond de sa moitié, sur l'axe z = 0).
static func fanal_pos(team: String, layout: Dictionary) -> Vector3:
	return Vector3(float(layout.get("fanal_x", 24.0)) * side(team), 0.0, 0.0)


## Portée au sol (m) de la collision du Fanal autour de son axe : le plus grand du cylindre (`fanal_radius`) et des
## étriers (`fanal_stirrups` : centre à `radius` m, épaisseur radiale `size[0]`). Exemple (3,4 ; 3,75 + 1,1 / 2) → 4,3.
static func fanal_reach(layout: Dictionary) -> float:
	var reach := float(layout.get("fanal_radius", 3.4))
	var st: Variant = layout.get("fanal_stirrups")
	if st is Dictionary:
		var size: Array = (st as Dictionary).get("size", [0.0])
		reach = maxf(reach, float((st as Dictionary).get("radius", 0.0)) + float(size[0] if size.size() > 0 else 0.0) * 0.5)
	return reach


## Lacet (rad) du pivot de caméra d'un héros de `team` au départ : face au mur central, l'autre moitié en fond.
static func facing_wall_yaw(team: String) -> float:
	return PI * 0.5 * side(team)


## Points de départ (et de réapparition) de l'équipe `team` pour `count` héros : devant son Fanal, en ligne sur z.
static func spawn_points(team: String, count: int, layout: Dictionary) -> Array[Vector3]:
	var out: Array[Vector3] = []
	var spread := float(layout.get("spawn_spread", 2.5))
	var x := float(layout.get("spawn_x", 19.0)) * side(team)
	for i in count:
		out.append(Vector3(x, 0.1, (float(i) - float(count - 1) * 0.5) * spread))
	return out


## Calendrier des Brèches à l'horloge `t` (s) : première ouverture `first_s`, puis tous les `every_s`, ouvertes
## `duration_s` ; à partir de la mort subite (`end.sudden_death_s`), tous les `sudden_every_s`.
## Renvoie {open, index (n° de la Brèche, 0 = première ; −1 avant la première), opens_at, closes_at, next_open (s),
## warn (vrai dans les `warn_s` qui précèdent la prochaine ouverture)}.
static func breach_state(t: float, deb: Dictionary) -> Dictionary:
	var b: Dictionary = deb.get("breaches", {})
	var first := float(b.get("first_s", 150.0))
	var every := float(b.get("every_s", 180.0))
	var dur := float(b.get("duration_s", 45.0))
	var sudden_at := float((deb.get("end", {}) as Dictionary).get("sudden_death_s", 1200.0))
	var sudden_every := float(b.get("sudden_every_s", 120.0))
	var opens: Array[float] = []
	var s := first
	while s <= t + every + sudden_every:
		opens.append(s)
		s += sudden_every if s >= sudden_at else every
	var index := -1
	for i in opens.size():
		if opens[i] <= t:
			index = i
	var open := index >= 0 and t < opens[index] + dur
	var next_open := opens[index + 1] if index + 1 < opens.size() else INF
	return {"open": open, "index": index,
		"opens_at": opens[index] if index >= 0 else first, "closes_at": opens[index] + dur if index >= 0 else first + dur,
		"next_open": next_open if index >= 0 else first,
		"warn": not open and (next_open if index >= 0 else first) - t <= float(b.get("warn_s", 10.0))}


## F-P9 — seuil de débordement : `overflow_threshold` ; en mort subite il baisse de `sudden_threshold_drop_per_min` par
## minute écoulée depuis son début (`sudden_elapsed_s`), sans jamais passer sous `sudden_threshold_floor` : la pression
## monte, mais une moitié tenue propre ne saigne pas. Sans ces données (ou hors mort subite) : seuil fixe.
## Exemple (22, −3 par minute, plancher 12) : 22 hors mort subite ; 16 après 2 min ; 12 à partir de 3 min 20.
static func overflow_threshold(sudden_elapsed_s: float, deb: Dictionary) -> float:
	var f: Dictionary = deb.get("fanal", {})
	var base := float(f.get("overflow_threshold", 18))
	var drop := float(f.get("sudden_threshold_drop_per_min", 0.0)) * maxf(sudden_elapsed_s, 0.0) / 60.0
	return maxf(minf(base, float(f.get("sudden_threshold_floor", 0.0))), base - drop)


## F-P9 — plafond de perte par seconde d'un Fanal par débordement : `overflow_cap_per_min` × PV max par minute, ou
## `sudden_cap_per_min` en mort subite (plus haut, mais borné : une mort seule ne fait pas tomber un Fanal).
## INF si la donnée du cas est absente.
static func overflow_cap_per_s(sudden: bool, deb: Dictionary) -> float:
	var f: Dictionary = deb.get("fanal", {})
	var key := "sudden_cap_per_min" if sudden else "overflow_cap_per_min"
	if not f.has(key):
		return INF
	return float(f[key]) * float(f.get("health", 1200.0)) / 60.0


## F-P9 — usure de mort subite : en mort subite, CHAQUE Fanal perd `sudden_drain_per_min` × PV max par minute, quel que
## soit l'état de sa moitié. La partie finit donc forcément, et l'avance de PV acquise avant vaut du temps (à 4 PV/s,
## 300 PV d'avance = 75 s de marge). 0 hors mort subite ou sans la donnée.
static func sudden_drain_per_s(sudden: bool, deb: Dictionary) -> float:
	if not sudden:
		return 0.0
	var f: Dictionary = deb.get("fanal", {})
	return float(f.get("sudden_drain_per_min", 0.0)) * float(f.get("health", 1200.0)) / 60.0


## Pression d'une moitié : monstres vivants pondérés / seuil de débordement en vigueur (≥ 1 = elle déborde). Seuil à 0
## (fin de mort subite) : 1 dès qu'un monstre vit. Sert à la présentation (carotte du Fanal), pas aux PV.
## Exemple (seuil 22) : 11 monstres → 0,5 ; 22 → 1,0 ; 33 → 1,5.
static func pressure(weighted_alive: float, threshold: float) -> float:
	if threshold <= 0.0:
		return 1.0 if weighted_alive > 0.0 else 0.0
	return maxf(weighted_alive, 0.0) / threshold


## F-P9 — perte de PV par seconde d'un Fanal dont la moitié compte `weighted_alive` ennemis vivants (Élites et
## mini-boss envoyés pesés par `overflow_weight`) : d × max(0 ; n − seuil), ×`sudden_death_mult` en mort subite (seuil
## abaissé selon `sudden_elapsed_s`, voir `overflow_threshold`), plus l'usure de mort subite (`sudden_drain_per_s`) ;
## le tout borné par `overflow_cap_per_s`.
static func overflow_loss_per_s(weighted_alive: float, sudden: bool, deb: Dictionary, sudden_elapsed_s := 0.0) -> float:
	var f: Dictionary = deb.get("fanal", {})
	var excess := maxf(0.0, weighted_alive - overflow_threshold(sudden_elapsed_s if sudden else 0.0, deb))
	var loss := float(f.get("overflow_per_enemy_s", 0.4)) * excess
	if sudden:
		loss = loss * float(f.get("sudden_death_mult", 2.0)) + sudden_drain_per_s(true, deb)
	return minf(loss, overflow_cap_per_s(sudden, deb))


## Poids d'un ennemi dans le débordement : 1, `overflow_weight.elite` pour une Élite, `.miniboss` pour un mini-boss.
static func overflow_weight(elite: bool, miniboss: bool, deb: Dictionary) -> float:
	var w: Dictionary = deb.get("overflow_weight", {})
	if miniboss:
		return float(w.get("miniboss", 4))
	return float(w.get("elite", 2)) if elite else 1.0


## F-P10 — PV retirés à un Fanal par un coup de héros adverse : `hero_hit_loss` (1 PV), ×`defended_mult` si un
## défenseur vivant est à moins de `defended_radius` m. Le plafond de coups par seconde est tenu par `HitLimiter`.
static func hero_hit_loss(defended: bool, deb: Dictionary) -> float:
	var f: Dictionary = deb.get("fanal", {})
	return float(f.get("hero_hit_loss", 1.0)) * (float(f.get("defended_mult", 0.5)) if defended else 1.0)


## Coque d'ouverture (audit d'équilibrage §0.7) : avant `opening_fanal_until_s`, le Fanal ne descend pas sous
## `opening_fanal_floor` × PV max. Renvoie les PV après une perte de `loss`.
static func apply_loss(hp: float, loss: float, max_hp: float, t: float, deb: Dictionary) -> float:
	var after := maxf(0.0, hp - loss)
	if t < float(deb.get("opening_fanal_until_s", 360)):
		after = maxf(after, minf(hp, float(deb.get("opening_fanal_floor", 0.5)) * max_hp))
	return after


## Vainqueur au chronomètre final (D2 R6) : l'équipe dont le Fanal a le plus de PV en part du maximum ; « » = nul.
static func winner_on_timeout(ratio_rouge: float, ratio_bleu: float) -> String:
	if is_equal_approx(ratio_rouge, ratio_bleu):
		return ""
	return "rouge" if ratio_rouge > ratio_bleu else "bleu"


## Vainqueur quand des Fanaux tombent (D2 R6) : `fallen` = équipes dont le Fanal est à 0 au même tick. Une seule →
## l'autre gagne ; les deux → nul (« ») ; aucune → « » aussi (l'appelant ne décide que si `fallen` n'est pas vide).
## Exemple : winner_on_fall(["rouge"]) → "bleu" ; winner_on_fall(["rouge", "bleu"]) → "".
static func winner_on_fall(fallen: Array) -> String:
	var red := fallen.has("rouge")
	var blue := fallen.has("bleu")
	if red == blue:
		return ""
	return "bleu" if red else "rouge"


## Verdict quand des Fanaux tombent (D2 R6). `fell_at` = {équipe: horloge de sa chute}. Fenêtre de nul
## `end.draw_window_s` : la partie se décide `draw_window_s` après la première chute ; si l'autre Fanal est tombé
## entre-temps (écart ≤ fenêtre), match nul ; sinon l'équipe restée debout gagne. Renvoie {decided, winner}.
## Exemple (fenêtre 1 s) : {rouge: 900,0} à 900,5 → pas décidé ; à 901,0 → bleu gagne ;
## {rouge: 900,0 ; bleu: 900,6} → nul ; {rouge: 900,0 ; bleu: 901,5} → bleu gagne.
static func fall_verdict(fell_at: Dictionary, now: float, deb: Dictionary) -> Dictionary:
	var window := float((deb.get("end", {}) as Dictionary).get("draw_window_s", 0.0))
	var red := fell_at.has("rouge")
	var blue := fell_at.has("bleu")
	if not red and not blue:
		return {"decided": false, "winner": ""}
	if red and blue:
		var gap := float(fell_at["bleu"]) - float(fell_at["rouge"])
		if absf(gap) <= window:
			return {"decided": true, "winner": ""}
		return {"decided": true, "winner": "bleu" if gap > 0.0 else "rouge"}
	var first := "rouge" if red else "bleu"
	if now - float(fell_at[first]) < window:
		return {"decided": false, "winner": ""}
	return {"decided": true, "winner": other(first)}


## Multiplicateur du délai de réapparition PvP (F-P13) : ×`end.sudden_respawn_mult` en mort subite, ×
## `breaches.respawn_mult` tant qu'une Brèche est ouverte (on revient jouer la fenêtre de PvP), les deux se cumulent.
## Exemple (1,5 et 0,5) : hors Brèche 1 ; Brèche ouverte 0,5 ; mort subite + Brèche 0,75.
static func respawn_mult(sudden: bool, breach_open: bool, deb: Dictionary) -> float:
	var m := 1.0
	if sudden:
		m *= float((deb.get("end", {}) as Dictionary).get("sudden_respawn_mult", 1.5))
	if breach_open:
		m *= float((deb.get("breaches", {}) as Dictionary).get("respawn_mult", 1.0))
	return m


## Résultat de la partie pour l'équipe `team`, connaissant l'équipe gagnante `winner` (« » = nul) : « won », « lost » ou
## « draw ». Chaque poste l'appelle avec l'équipe de SON joueur (jamais celle de l'hôte).
static func result_for(winner: String, team: String) -> String:
	if winner == "":
		return "draw"
	return "won" if winner == team else "lost"


## Entrées d'ennemis d'un envoi `kind` de `units` unités (`deb.sends`) : [{type, elite, affix}] dans l'ordre d'apparition.
## Champion : une Élite dont l'affixe est `affix` (ou le premier de la liste s'il n'est pas permis).
static func send_entries(kind: String, units: int, deb: Dictionary, affix := "") -> Array:
	var sends: Dictionary = deb.get("sends", {})
	var spec: Dictionary = sends.get(kind, {})
	if spec.is_empty():
		return []
	var out: Array = []
	if bool(spec.get("miniboss", false)):
		# Mini-boss (lot 8) : une Élite aux affixes fixes, marquée pour le poids de débordement, les PV et la taille
		out.append({"type": str(spec.get("type", "fissureur")), "elite": true, "affix": str(spec.get("affix", "")),
			"affix2": str(spec.get("affix2", "")), "_miniboss": true, "_miniboss_hp": float(spec.get("hp_mult", 1.0)),
			"_miniboss_scale": float(spec.get("scale_mult", 1.0)), "_marker_time": send_arrive_delay(kind, deb),
			"_no_pool": true})
		return out
	if bool(spec.get("elite", false)):
		var allowed: Array = spec.get("affixes", [])
		var chosen := affix if allowed.has(affix) else (str(allowed[0]) if not allowed.is_empty() else "")
		out.append({"type": str(spec.get("type", "faucheur")), "elite": true, "affix": chosen})
		return out
	for i in maxi(units, 1):
		out.append({"type": str(spec.get("type", "faucheur")), "elite": false, "affix": ""})
	return out


## Vrai si l'envoi `kind` est un mini-boss (`deb.sends.<kind>.miniboss`).
static func send_is_miniboss(kind: String, deb: Dictionary) -> bool:
	var spec: Variant = (deb.get("sends", {}) as Dictionary).get(kind)
	return spec is Dictionary and bool((spec as Dictionary).get("miniboss", false))


## Délai (s) entre l'annonce d'un envoi et l'arrivée de ses monstres : `sends.<kind>.arrive_delay_s` s'il est donné
## (mini-boss : 2,5 s), sinon −1 = le délai habituel des apparitions (`arena_waves.json > marker_time`).
static func send_arrive_delay(kind: String, deb: Dictionary) -> float:
	var spec: Variant = (deb.get("sends", {}) as Dictionary).get(kind)
	if not (spec is Dictionary):
		return -1.0
	return float((spec as Dictionary).get("arrive_delay_s", -1.0))


## Point d'arrivée de l'envoi `kind` chez `target` : celui de `send_arrival` (bord extérieur de la moitié), rapproché
## du mur central de `sends.<kind>.arrive_inset_m` m s'il est donné. Le mini-boss sort ainsi DEVANT le Fanal (qui
## se tient à `fanal_x`, près du bord) : il n'est jamais caché derrière elle, ni pris dans sa collision.
## Exemple (demi-largeur 30, bord 4, retrait 10) : chez « bleu », envoi 0 → x = 26 ; mini-boss → x = 16.
static func send_arrival_for(kind: String, target: String, send_index: int, layout: Dictionary, half: float,
		deb: Dictionary) -> Vector3:
	var pos := send_arrival(target, send_index, layout, half, deb)
	var spec: Variant = (deb.get("sends", {}) as Dictionary).get(kind)
	var inset := float((spec as Dictionary).get("arrive_inset_m", 0.0)) if spec is Dictionary else 0.0
	if inset > 0.0:
		pos.x -= side(target) * inset
		pos = fold(pos, target, layout, half)
	return clear_of_fanal(pos, target, layout, half, deb)


## Repousse devant le Fanal de `target` (vers le mur central, z gardé) un centre d'envoi trop proche de lui : l'anneau
## de l'envoi (`sends.spread`) doit rester à `sends.fanal_clear_m` m au-delà de sa collision (`fanal_reach`). Sans cela
## le couloir 0 (z = 0, x = 26) faisait naître la meute derrière le Fanal (x = 24), dans ses étriers.
## Exemple (portée 4,3, anneau 2,5, marge 1,5 → 8,3 m) : chez « bleu », (26, 0) → (15,7, 0) ; (26, 10,4) inchangé.
static func clear_of_fanal(pos: Vector3, target: String, layout: Dictionary, half: float, deb: Dictionary) -> Vector3:
	var sends: Dictionary = deb.get("sends", {})
	var need := fanal_reach(layout) + float(sends.get("spread", 2.5)) + float(sends.get("fanal_clear_m", 1.5))
	var fanal := fanal_pos(target, layout)
	var dz := absf(pos.z - fanal.z)
	if Vector2(pos.x - fanal.x, dz).length() >= need:
		return pos
	pos.x = fanal.x - side(target) * sqrt(maxf(need * need - dz * dz, 0.0))
	return fold(pos, target, layout, half)


## Recharge (s) de l'envoi `kind` pour l'équipe qui l'a lancé : la recharge commune `troll_cooldown_s` entre deux envois
## quels qu'ils soient ; le mini-boss a en plus la sienne, `miniboss_cooldown_s`, comptée depuis SON dernier départ.
## Exemple (7 s et 120 s) : send_cooldown_s("pack") → 7 ; send_cooldown_s("miniboss") → 120.
static func send_cooldown_s(kind: String, deb: Dictionary) -> float:
	var common := float(deb.get("troll_cooldown_s", 10.0))
	if send_is_miniboss(kind, deb):
		return maxf(common, float(deb.get("miniboss_cooldown_s", common)))
	return common


## Secondes avant que `kind` puisse repartir : le plus long de la recharge commune (depuis `last_any`, dernier envoi
## de l'équipe) et de la recharge propre à `kind` (depuis `last_kind`, son dernier départ ; −INF = jamais parti).
## Exemple (7 s, mini-boss 120 s) : mini-boss parti à 400, Meute partie à 500 → à 503 : Meute 4 s, mini-boss 17 s.
static func send_ready_in(kind: String, now: float, last_any: float, last_kind: float, deb: Dictionary) -> float:
	var common := float(deb.get("troll_cooldown_s", 10.0)) - (now - last_any)
	# seul le mini-boss a une recharge propre : pour les autres, la commune suffit (et se remet seule à zéro)
	var own := send_cooldown_s(kind, deb) - (now - last_kind) if send_is_miniboss(kind, deb) else 0.0
	return maxf(maxf(common, own), 0.0)


## Affixes permis pour l'envoi `kind` (`deb.sends.<kind>.affixes`) : vide s'il ne se choisit pas (tout sauf le Champion).
static func send_affixes(kind: String, deb: Dictionary) -> Array:
	var spec: Variant = (deb.get("sends", {}) as Dictionary).get(kind)
	if not (spec is Dictionary) or not bool((spec as Dictionary).get("elite", false)):
		return []
	return ((spec as Dictionary).get("affixes", []) as Array).duplicate()


## Affixe qui partira pour l'envoi `kind` si le joueur demande `affix` : lui s'il est permis, sinon le premier de la
## liste, « » si l'envoi n'a pas d'affixe. Même règle que `send_entries`.
static func send_affix(kind: String, affix: String, deb: Dictionary) -> String:
	var allowed := send_affixes(kind, deb)
	if allowed.is_empty():
		return ""
	return affix if allowed.has(affix) else str(allowed[0])


## D5 anti-sabotage, CA-P17 — un envoi dont le prix dépasse `confirm.above_rancune` (30) ne part qu'après la
## confirmation d'un 2e membre de l'équipe ; en équipe de 1, jamais de confirmation.
## Exemple (seuil 30) : (30, 2) → false ; (31, 2) → true ; (80, 1) → false.
static func send_needs_confirm(price: float, team_size: int, deb: Dictionary) -> bool:
	var c: Dictionary = deb.get("confirm", {})
	return team_size >= 2 and price > float(c.get("above_rancune", 30.0))


## D5 — une demande d'envoi en attente posée à `asked_at` est-elle encore confirmable à `now` (`confirm.window_s`, 5 s) ?
static func confirm_open(asked_at: float, now: float, deb: Dictionary) -> bool:
	return now - asked_at < float((deb.get("confirm", {}) as Dictionary).get("window_s", 5.0))


## Crans de pression d'une moitié pour l'interface : `total` = seuil de débordement de base (crans dessinés), `limit` =
## seuil en vigueur (il baisse en mort subite : les crans au-delà sont condamnés), `filled` = monstres pondérés sous le
## seuil en vigueur, `over` = monstres au-delà (chacun retire des PV au Fanal, F-P9), `overflowing` = over > 0.
## Exemple (base 22) : (15, 22) → filled 15, over 0 ; (25, 22) → filled 22, over 3 ; mort subite (14, 12) → limit 12, over 2.
static func pressure_notches(weighted_alive: float, threshold_now: float, deb: Dictionary) -> Dictionary:
	var total := maxi(int(float((deb.get("fanal", {}) as Dictionary).get("overflow_threshold", 22))), 1)
	var limit := clampi(ceili(threshold_now), 0, total)
	var n := maxi(roundi(weighted_alive), 0)
	return {"total": total, "limit": limit, "filled": mini(n, limit), "over": maxi(n - limit, 0),
		"overflowing": float(n) > threshold_now, "count": n}


## Nature d'un envoi : « monsters » (meute, barrage, pétards, mur, champion), « curse » (`deb.curses`), « gift »
## (cadeau empoisonné, `deb.gift`) ou « » s'il est inconnu.
static func send_nature(kind: String, deb: Dictionary) -> String:
	if (deb.get("curses", {}) as Dictionary).has(kind):
		return "curse"
	if kind == "gift" and deb.has("gift"):
		return "gift"
	if (deb.get("sends", {}) as Dictionary).get(kind) is Dictionary:
		return "monsters"
	return ""


## Durée (s) de la malédiction `kind`, 0 si ce n'en est pas une.
static func curse_duration(kind: String, deb: Dictionary) -> float:
	return float(((deb.get("curses", {}) as Dictionary).get(kind, {}) as Dictionary).get("duration_s", 0.0))


## Ouverture du cadeau empoisonné : `roll` dans [0, 1[ tiré par le serveur ; sous `gold_chance` → {"gold": n} avec
## n = gold_per_level × niveau moyen de l'équipe qui ouvre (arrondi, au moins 1) ; sinon {"petards": n}.
static func gift_outcome(roll: float, avg_level: float, deb: Dictionary) -> Dictionary:
	var gift: Dictionary = deb.get("gift", {})
	if roll < float(gift.get("gold_chance", 0.6)):
		return {"gold": maxi(1, roundi(float(gift.get("gold_per_level", 10)) * maxf(avg_level, 1.0)))}
	return {"petards": maxi(1, int(gift.get("petards", 3)))}


## Point de chute du cadeau empoisonné chez `target` : devant les défenseurs, entre leur ligne de départ et le mur
## (`gift.drop_x` m du centre), sur un couloir z qui change à chaque envoi (`gift.drop_lanes_z`) ; replié hors du mur,
## de la fosse et du muret.
static func gift_drop(target: String, send_index: int, deb: Dictionary, layout: Dictionary, half: float) -> Vector3:
	var gift: Dictionary = deb.get("gift", {})
	var lanes: Array = gift.get("drop_lanes_z", [0.0])
	var z := float(lanes[posmod(send_index, maxi(lanes.size(), 1))]) if not lanes.is_empty() else 0.0
	return fold(Vector3(float(gift.get("drop_x", 14.0)) * side(target), 0.0, z), target, layout, half)


## Point d'arrivée d'un envoi chez `target` : bord extérieur de sa moitié (à `arrive_edge` m du muret), décalé sur z selon
## l'index de l'envoi pour ne pas toujours sortir au même endroit (−, 0, +, …).
static func send_arrival(target: String, send_index: int, layout: Dictionary, half: float, deb: Dictionary) -> Vector3:
	var edge := float((deb.get("sends", {}) as Dictionary).get("arrive_edge", 4.0))
	var lanes := [0.0, 0.5, -0.5, 0.25, -0.25]
	var z := float(lanes[posmod(send_index, lanes.size())]) * (half - edge) * 1.6
	return fold(Vector3((half - edge) * side(target), 0.0, clampf(z, -(half - edge), half - edge)), target, layout, half)


# --- Boss commun du centre (audit pvp-equilibrage §3.6) ----------------------------------------------

## Index de la Brèche qui fait apparaître le boss commun (`boss_breaches_s` : 11:30, 17:30), ou −1. `opens_at` = début de la
## Brèche ouverte (`breach_state`), comparé à 1 s près.
static func centre_boss_slot(opens_at: float, deb: Dictionary) -> int:
	var times: Array = deb.get("boss_breaches_s", [])
	for i in times.size():
		if absf(float(times[i]) - opens_at) < 1.0:
			return i
	return -1


## PV du boss commun : `boss_hp_per_h` × H(w), H(w) = multiplicateur de PV des monstres de la vague `w` (un héros).
## Exemple : H(10) ≈ 6,5 → ≈ 11 400 PV.
static func centre_boss_hp(h_of_w: float, deb: Dictionary) -> float:
	return float(deb.get("boss_hp_per_h", 1750.0)) * maxf(h_of_w, 1.0)


## Équipe qui remporte le boss commun : celle qui lui a infligé le plus de dégâts ; à `tie_ratio` près (5 %), celle du
## dernier coup. Aucune (« ») si personne ne l'a touché. Exemple : {rouge: 6000, bleu: 5800}, dernier coup bleu → bleu.
static func centre_boss_winner(damage: Dictionary, last_team: String, deb: Dictionary) -> String:
	var r := float(damage.get("rouge", 0.0))
	var b := float(damage.get("bleu", 0.0))
	if r <= 0.0 and b <= 0.0:
		return ""
	var tie := float((deb.get("centre_boss", {}) as Dictionary).get("tie_ratio", 0.05))
	if absf(r - b) <= tie * maxf(r, b) and (last_team == "rouge" or last_team == "bleu"):
		return last_team
	return "rouge" if r >= b else "bleu"


## Récompense d'équipe du boss commun : {rancune, repair}. Rancune = `boss_rancune` × s(w) ; rattrapage : gagnant au palier 2
## → ×`lead_rancune_mult` et pas de réparation ; gagnant en retard (indice ≤ `behind_index`) → ×`behind_rancune_mult`.
static func centre_boss_reward(s_of_w: float, winner_tier: int, lead_index: float, deb: Dictionary) -> Dictionary:
	var c: Dictionary = deb.get("centre_boss", {})
	var rancune := float(deb.get("boss_rancune", 35.0)) * s_of_w
	var repair := float(deb.get("boss_repair", 0.06))
	if winner_tier >= 2:
		rancune *= float(c.get("lead_rancune_mult", 0.75))
		repair = 0.0
	elif lead_index <= float(c.get("behind_index", -10.0)):
		rancune *= float(c.get("behind_rancune_mult", 1.25))
	return {"rancune": rancune, "repair": repair}


## Boss commun retiré à la fermeture des Brèches sans avoir été tué : récompense partielle de CHAQUE équipe, au prorata
## de ses dégâts sur les PV max du boss : Rancune = `boss_rancune` × s(w) × `centre_boss.partial_rancune_mult` × part.
## Ni réparation ni offre (réservées à qui le tue). Part bornée à 1 ; 0 si `partial_rancune_mult` est absent ou nul.
## Exemple (35, s = 2, ×0,6, boss 10 000 PV) : {rouge: 5000, bleu: 2000} → {rouge: 21, bleu: 8,4}.
static func centre_boss_partial(damage: Dictionary, boss_max_hp: float, s_of_w: float, deb: Dictionary) -> Dictionary:
	var mult := float((deb.get("centre_boss", {}) as Dictionary).get("partial_rancune_mult", 0.0))
	var full := float(deb.get("boss_rancune", 35.0)) * s_of_w * mult
	var out := {}
	for team: String in TEAMS:
		var share := clampf(float(damage.get(team, 0.0)) / boss_max_hp, 0.0, 1.0) if boss_max_hp > 0.0 else 0.0
		out[team] = full * share
	return out


## Plafond de coups de héros comptés sur un Fanal : au plus `hits_per_s` coups par héros et par seconde (F-P10).
class HitLimiter:
	extends RefCounted
	var _times := {}

	## Vrai si le coup de l'attaquant `key` au temps `t` (s) compte.
	func admit(key: int, t: float, per_s: int) -> bool:
		var list: Array = _times.get(key, [])
		list = list.filter(func(x: float) -> bool: return t - x < 1.0)
		if list.size() >= per_s:
			_times[key] = list
			return false
		list.append(t)
		_times[key] = list
		return true


## Couleurs de la barre de vie d'un monstre (`pvp.json > enemy_bar`) : jamais le rouge du corps à corps. Monstre des
## vagues (`sender_color` vide) : remplissage neutre ; envoi : couleur relative de l'équipe qui l'envoie. Même calcul
## chez l'hôte (directeur) et chez l'invité (miroir). Pure.
## Exemple : `enemy_bar_colors(deb, "")` → {fill: #A89F92, trail: #EDE4D3, empty: #15131A}.
static func enemy_bar_colors(deb: Dictionary, sender_color: String) -> Dictionary:
	var c: Dictionary = deb.get("enemy_bar", {})
	var fill := Color(str(c.get("fill", "#A89F92")))
	if sender_color != "" and bool(c.get("sent_team_color", true)):
		fill = Color(sender_color)
	return {"fill": fill, "trail": Color(str(c.get("trail", "#EDE4D3"))), "empty": Color(str(c.get("empty", "#15131A")))}
