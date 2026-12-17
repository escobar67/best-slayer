extends RefCounted
## Cerveau des bots du Débordement (plan PvP lot 7 ; GDD multijoueur-pvp.md D2, D5 ; rapport du juge du 2026-12-16 :
## « Bots : tournent en rond ; ne visent, n'envahissent, ne défendent pas »). Fonctions pures et déterministes : aucune
## lecture de la scène, aucun hasard, aucune horloge réelle. Mêmes entrées, mêmes décisions ; à égalité, le premier de
## la liste gagne. Le pilote (`pvp_bot_pilot.gd`) relève l'état de la partie et applique les décisions par des trames
## d'entrées ; le directeur (`debordement_director.gd > _auto_send`) applique les envois.
## Réglages : `pvp.json > modes.debordement > bots` (`cfg` ci-dessous). Pressions en part du seuil de débordement
## (1 = la moitié déborde), PV en part du maximum, distances en m, durées en s.
##
## Buts (table des transitions : chaque réflexion recalcule les utilités, le but le plus haut gagne) :
## - `defend`  : tuer les monstres de sa moitié, les plus proches de sa Foreuse et les plus dangereux d'abord.
## - `invade`  : passer une Brèche ouverte pour frapper un héros adverse ou sa Foreuse (pression basse, PV favorables,
##               un allié reste à la maison).
## - `boss`    : aller frapper le boss commun dans la fosse (moitié calme) ; abandonné si la Foreuse déborde. Le bot
##               allié d'un humain l'y accompagne (escorte) si la moitié est presque vide.
## - `retreat` : rentrer dans sa moitié quand les PV passent sous le seuil de repli (`retreat_hp`, relevé avec la
##               distance du retour) loin de chez soi.
##
## Exemple :
##   var goal := PvpBotBrain.decide({"hp_ratio": 0.9, "in_home": true, "pressure": 0.2, "breach_open": true,
##       "breach_left_s": 30.0, "boss_active": false, "anchor": false, "ally_home": true, "solo": false,
##       "enemy_hp_ratio": 0.6, "prev_goal": "defend"}, cfg)                 # "invade"

const DEFEND := "defend"
const INVADE := "invade"
const BOSS := "boss"
const RETREAT := "retreat"
## Ordre d'examen des buts : à utilité égale, le premier gagne (déterminisme).
const GOALS: Array[String] = [RETREAT, DEFEND, BOSS, INVADE]


static func _sub(cfg: Dictionary, key: String) -> Dictionary:
	return cfg.get(key, {}) as Dictionary


## Vrai si le bot a le droit de quitter sa moitié : seul dans son équipe, ou pas la sentinelle (`anchor`) et un allié
## vivant tient la maison (`ally_home`). Garantit qu'un des deux reste défendre.
static func can_leave(ctx: Dictionary) -> bool:
	if bool(ctx.get("solo", false)):
		return true
	return not bool(ctx.get("anchor", false)) and bool(ctx.get("ally_home", false))


## Seuil de PV du repli à `home_dist` m de chez soi : `retreat.hp` + `retreat.hp_per_m` × distance, borné à
## `retreat.hp_max` (plus on est loin, plus tôt on rentre : le trajet du retour se fait sous les coups).
## Exemple (0,35 ; 0,005 par m ; plafond 0,55) : 0,35 sur le seuil de sa moitié ; 0,55 à 40 m et au-delà.
static func retreat_hp(home_dist: float, cfg: Dictionary) -> float:
	var ret: Dictionary = _sub(cfg, "retreat")
	var base := float(ret.get("hp", 0.35))
	return minf(base + float(ret.get("hp_per_m", 0.0)) * maxf(home_dist, 0.0), maxf(float(ret.get("hp_max", base)), base))


## Utilité de chaque but pour l'état `ctx` : {defend, invade, boss, retreat}. Un but interdit vaut −INF.
## `ctx` : hp_ratio, in_home, home_dist (m jusqu'à son poste, 0 chez soi), pressure, breach_open, breach_left_s,
## boss_active, anchor, ally_home, solo, escort_boss (l'allié humain est dans la fosse avec le boss), enemy_hp_ratio
## (part de PV du héros adverse vivant le mieux portant, 0 s'il n'y en a pas), prev_goal.
## Rapport de PV favorable : hp_ratio ≥ enemy_hp_ratio × `invade.hp_advantage` pour partir ; une invasion engagée est
## abandonnée s'il s'inverse nettement (hp_ratio < enemy_hp_ratio × `invade.abort_hp_ratio`).
static func utilities(ctx: Dictionary, cfg: Dictionary) -> Dictionary:
	var u: Dictionary = _sub(cfg, "utility")
	var inv: Dictionary = _sub(cfg, "invade")
	var bo: Dictionary = _sub(cfg, "boss")
	var ret: Dictionary = _sub(cfg, "retreat")
	var prev := str(ctx.get("prev_goal", DEFEND))
	var hp_ratio := float(ctx.get("hp_ratio", 1.0))
	var enemy_ratio := float(ctx.get("enemy_hp_ratio", 0.0))
	var pressure := float(ctx.get("pressure", 0.0))
	var keep := float(u.get("keep_bonus", 0.0))
	var away := not bool(ctx.get("in_home", true))
	var out := {DEFEND: float(u.get("defend_base", 0.5)) + float(u.get("defend_pressure", 2.0)) * pressure,
		INVADE: -INF, BOSS: -INF, RETREAT: -INF}
	# Repli : seulement loin de chez soi, d'autant plus tôt qu'on est loin ; tenu jusqu'au retour (ou PV remontés)
	var low := hp_ratio < retreat_hp(float(ctx.get("home_dist", 0.0)), cfg)
	var still_low := prev == RETREAT and hp_ratio < float(ret.get("recover_hp", 0.6))
	if away and (low or still_low):
		out[RETREAT] = float(u.get("retreat", 10.0))
	var free := can_leave(ctx)
	# Invasion : Brèche ouverte seulement ; entrée stricte, maintien plus souple (hystérésis)
	if bool(ctx.get("breach_open", false)) and free:
		var staying := prev == INVADE
		var ok := false
		if staying:
			ok = pressure < float(inv.get("abort_pressure", 0.8)) \
				and hp_ratio >= enemy_ratio * float(inv.get("abort_hp_ratio", 0.0))
		else:
			var favorable := hp_ratio >= enemy_ratio * float(inv.get("hp_advantage", 1.0))
			ok = pressure <= float(inv.get("max_pressure", 0.45)) and hp_ratio >= float(inv.get("min_hp", 0.6)) \
				and favorable and float(ctx.get("breach_left_s", 0.0)) >= float(inv.get("min_time_left_s", 20.0))
		if ok:
			out[INVADE] = float(u.get("invade", 1.5)) + (keep if staying else 0.0)
	# Boss commun : moitié calme pour y aller, on le quitte quand la Foreuse déborde. Escorte : le bot allié d'un humain
	# le suit dans la fosse si la moitié est presque vide (personne ne garde : seuils plus bas, `boss.escort_*`)
	var escort := bool(ctx.get("escort_boss", false)) and not bool(ctx.get("anchor", false)) and not free
	if bool(ctx.get("boss_active", false)) and (free or escort):
		var at_boss := prev == BOSS
		var enter := float(bo.get("escort_max_pressure", 0.2)) if escort else float(bo.get("max_pressure", 0.5))
		var leave := float(bo.get("escort_leave_pressure", 0.5)) if escort else float(bo.get("leave_pressure", 0.85))
		var calm := pressure < leave if at_boss else (pressure <= enter and hp_ratio >= float(bo.get("min_hp", 0.5)))
		if calm:
			out[BOSS] = float(u.get("boss", 1.7)) + (keep if at_boss else 0.0)
	return out


## Booléen temporisé (hystérésis dans le temps) : la valeur rendue ne suit `raw` qu'une fois `raw` resté différent
## pendant `hold_ticks` ticks d'affilée. `state` ({value, since}) est tenu par l'appelant ; premier appel : `raw`.
## Sert à `ally_home` : un allié qui longe le mur ou la fosse ne fait pas basculer le bot entre deux buts.
static func held_flag(state: Dictionary, raw: bool, now_tick: int, hold_ticks: int) -> bool:
	if not state.has("value"):
		state["value"] = raw
		state["since"] = now_tick
	elif raw == bool(state["value"]):
		state["since"] = now_tick
	elif now_tick - int(state["since"]) >= hold_ticks:
		state["value"] = raw
		state["since"] = now_tick
	return bool(state["value"])


## But choisi pour l'état `ctx` : celui de plus haute utilité (`GOALS` départage les égalités).
static func decide(ctx: Dictionary, cfg: Dictionary) -> String:
	var u := utilities(ctx, cfg)
	var best := DEFEND
	var best_u := -INF
	for goal in GOALS:
		if float(u[goal]) > best_u:
			best_u = float(u[goal])
			best = goal
	return best


## Monstre à tuer en premier parmi `monsters` ([{id, pos: Vector3, type, weight}]) : index dans la liste, −1 si vide.
## Note = danger du type (`target.danger`, ex. Pétard, héros envahisseur) + `weight_bonus` × (poids de débordement − 1)
## (Élite 2, mini-boss 4 : c'est le nombre pondéré de vivants qui fait déborder) + `keep_bonus` pour la cible déjà
## engagée (`prev_id`) − `ally_malus` si l'allié la vise déjà (`ally_id` : on se partage les cibles)
## − distance au bot × `self_weight` − distance à la Foreuse × `foreuse_weight`.
static func pick_monster(monsters: Array, foreuse: Vector3, me: Vector3, prev_id: int, cfg: Dictionary, ally_id := -1) -> int:
	var t: Dictionary = _sub(cfg, "target")
	var danger: Dictionary = t.get("danger", {})
	var best := -1
	var best_score := -INF
	for i in monsters.size():
		var m: Dictionary = monsters[i]
		var pos: Vector3 = m.get("pos", Vector3.ZERO)
		var id := int(m.get("id", -1))
		var score := float(danger.get(str(m.get("type", "")), 0.0))
		score += float(t.get("weight_bonus", 0.0)) * (float(m.get("weight", 1.0)) - 1.0)
		if id == prev_id and prev_id != -1:
			score += float(t.get("keep_bonus", 0.0))
		if id == ally_id and ally_id != -1:
			score -= float(t.get("ally_malus", 0.0))
		score -= float(t.get("self_weight", 1.0)) * flat_distance(pos, me)
		score -= float(t.get("foreuse_weight", 0.3)) * flat_distance(pos, foreuse)
		if score > best_score:
			best_score = score
			best = i
	return best


## Suite tournante des envois : chaque `kind` de `rotation` ([{kind, weight}]) y revient `weight` fois, étalé au mieux
## (tourniquet pondéré lissé ; à égalité, le premier de la liste). Longueur = somme des poids. Fonction pure.
## Exemple : [{a, 2}, {b, 1}] → ["a", "b", "a"].
static func rotation_sequence(rotation: Array) -> Array[String]:
	var out: Array[String] = []
	var total := 0
	var credit: Array[int] = []
	for e: Dictionary in rotation:
		total += maxi(int(e.get("weight", 1)), 0)
		credit.append(0)
	for step in total:
		var best := -1
		for i in rotation.size():
			credit[i] += maxi(int((rotation[i] as Dictionary).get("weight", 1)), 0)
			if best == -1 or credit[i] > credit[best]:
				best = i
		credit[best] -= total
		out.append(str((rotation[best] as Dictionary).get("kind", "")))
	return out


## Envoi à demander maintenant, ou « » (rien d'abordable, ou trop tôt). `s` : rancune, menu (`menu_entries` du
## directeur : [{kind, price, ok}]), enemy_pressure, duel (un héros se bat hors de sa moitié pendant une Brèche),
## heavy_used (Chair lourde déjà lancée pendant cette Brèche), send_index (envois déjà faits par ce bot), now,
## last_send (heure du dernier envoi du bot, −INF si aucun).
## Règles (`bots.send`) : cadence plafonnée (`min_interval_s`) ; duel en Brèche → `duel_kinds` (Chair lourde), une
## seule fois par Brèche ; sinon dépense régulière : la suite tournante `rotation` (pondérée, sans hasard), reprise à
## `send_index`, donne le premier envoi permis qui laisse `reserve` en banque. Pression adverse ≥ `monsters_pressure` :
## seuls les envois de `pressure_kinds` (monstres, Brouillard) ; ≥ `finish_pressure` : la réserve y passe aussi, et
## les `finish_kinds` (mini-boss, lot 8) passent devant : 4 crans de plus sur une moitié qui déborde déjà.
## Épargne (`save`) : quand vient le tour d'un envoi de `save.kinds` refusé faute de Rancune SEULEMENT (ouvert, hors
## recharge), le bot n'envoie rien et garde sa Rancune pour lui, au plus `save.max_wait_s` s après son dernier envoi.
static func plan_send(s: Dictionary, cfg: Dictionary) -> String:
	var c: Dictionary = _sub(cfg, "send")
	var now := float(s.get("now", 0.0))
	if now - float(s.get("last_send", -INF)) < float(c.get("min_interval_s", 12.0)):
		return ""
	var rancune := float(s.get("rancune", 0.0))
	var pressure := float(s.get("enemy_pressure", 0.0))
	var reserve := 0.0 if pressure >= float(c.get("finish_pressure", 0.9)) else float(c.get("reserve", 10.0))
	var wanted: Array = []
	if bool(s.get("duel", false)) and not bool(s.get("heavy_used", false)):
		wanted.append_array(c.get("duel_kinds", []))
	if pressure >= float(c.get("finish_pressure", 0.9)):
		for kind: Variant in c.get("finish_kinds", []):
			if not wanted.has(kind):
				wanted.append(kind)
	var sequence := rotation_sequence(c.get("rotation", []))
	var only: Array = c.get("pressure_kinds", []) if pressure >= float(c.get("monsters_pressure", 0.5)) else []
	for k in sequence.size():
		var kind := sequence[(int(s.get("send_index", 0)) + k) % sequence.size()]
		if (only.is_empty() or only.has(kind)) and not wanted.has(kind):
			wanted.append(kind)
	var menu: Array = s.get("menu", [])
	if saves_for(s, c, sequence, reserve):
		return ""
	for kind: Variant in wanted:
		for e: Dictionary in menu:
			if str(e.get("kind", "")) == str(kind) and bool(e.get("ok", false)) \
					and rancune - float(e.get("price", 0.0)) >= reserve:
				return str(kind)
	return ""


## Vrai si le bot épargne au lieu d'envoyer (`send.save`) : l'envoi dont c'est le tour dans la suite tournante est un
## envoi d'épargne (`save.kinds`), le menu ne le refuse que faute de Rancune (« funds », ou permis mais sans laisser
## `reserve`), et le bot n'attend pas depuis plus de `save.max_wait_s` s. `c` = `bots.send`.
## Exemple : tour du mini-boss à 76 de Rancune, 50 en banque, dernier envoi il y a 20 s (attente 45 s au plus) → vrai.
static func saves_for(s: Dictionary, c: Dictionary, sequence: Array[String], reserve: float) -> bool:
	var save: Dictionary = c.get("save", {})
	var kinds: Array = save.get("kinds", [])
	if sequence.is_empty() or kinds.is_empty():
		return false
	var turn := sequence[int(s.get("send_index", 0)) % sequence.size()]
	if not kinds.has(turn):
		return false
	if float(s.get("now", 0.0)) - float(s.get("last_send", -INF)) >= float(save.get("max_wait_s", 45.0)):
		return false
	for e: Dictionary in s.get("menu", []):
		if str(e.get("kind", "")) != turn:
			continue
		var short := float(s.get("rancune", 0.0)) - float(e.get("price", 0.0)) < reserve
		return str(e.get("reason", "")) == "funds" or (bool(e.get("ok", false)) and short)
	return false


# --- Déplacement ---------------------------------------------------------------------------------

## Distance au sol (y ignoré).
static func flat_distance(a: Vector3, b: Vector3) -> float:
	return Vector2(a.x - b.x, a.z - b.z).length()


## Lacet (rad) d'une trame qui regarde de `from` vers `to` : l'avant d'un héros au lacet θ est (−sin θ, 0, −cos θ).
## `fallback` si les deux points se confondent.
static func yaw_to(from: Vector3, to: Vector3, fallback := 0.0) -> float:
	var d := Vector2(to.x - from.x, to.z - from.z)
	return fallback if d.length() < 0.001 else atan2(-d.x, -d.y)


## Direction de marche d'une trame (repère de la caméra : x = droite, y = arrière) pour avancer selon `world_dir`
## (x, z du monde) avec le lacet `yaw` ; inverse de `HeroMovement.camera_relative_direction`.
static func move_for(world_dir: Vector2, yaw: float) -> Vector2:
	if world_dir.length() < 0.001:
		return Vector2.ZERO
	var v := Vector3(world_dir.x, 0.0, world_dir.y).normalized().rotated(Vector3.UP, -yaw)
	return Vector2(v.x, v.z)


## Obstacles ronds de l'arène pour le contournement : [{c: Vector2 (x, z), r}] tirés de `arena_debordement.json`
## (`arena` = le domaine entier) : socles, îlots (rayon = demi-grand côté), les deux Foreuses (étriers compris) et la
## fosse. Ordre fixe (celui des données).
static func obstacles(arena: Dictionary) -> Array:
	var out: Array = []
	var layout: Dictionary = arena.get("layout", {})
	for p: Dictionary in arena.get("plinths", []):
		var at: Array = p.get("pos", [0.0, 0.0])
		out.append({"c": Vector2(float(at[0]), float(at[1])), "r": float(p.get("radius", 1.0))})
	for it: Dictionary in (arena.get("islands", {}) as Dictionary).get("items", []):
		var at: Array = it.get("pos", [0.0, 0.0])
		var size: Array = it.get("size", [1.0, 1.0, 1.0])
		out.append({"c": Vector2(float(at[0]), float(at[1])), "r": maxf(float(size[0]), float(size[2])) * 0.5})
	var fx := float(layout.get("foreuse_x", 24.0))
	var st: Dictionary = layout.get("foreuse_stirrups", {})
	var fr := maxf(float(layout.get("foreuse_radius", 3.4)),
		float(st.get("radius", 0.0)) + float((st.get("size", [0.0]) as Array)[0]) * 0.5)
	out.append({"c": Vector2(-fx, 0.0), "r": fr})
	out.append({"c": Vector2(fx, 0.0), "r": fr})
	out.append({"c": Vector2.ZERO, "r": float(layout.get("pit_radius", 11.0)), "pit": true})
	return out


## Prochain point de passage de `pos` vers `target` dans l'arène (`layout` = `arena_debordement.json > layout`) :
## la cible si elle est du même côté du mur ; sinon l'entrée puis la sortie de la Brèche la plus courte (`gaps_z`) ;
## pour la fosse, son entrée du côté du bot (axe z = 0). `move.gap_clear` = recul des points de passage (m),
## `move.waypoint_reach` = distance à laquelle un point est tenu pour atteint.
static func next_waypoint(pos: Vector3, target: Vector3, layout: Dictionary, cfg: Dictionary) -> Vector3:
	var mv: Dictionary = _sub(cfg, "move")
	var clear := float(mv.get("gap_clear", 2.5))
	var reach := float(mv.get("waypoint_reach", 1.5))
	var pit := float(layout.get("pit_radius", 11.0))
	var lane := float(layout.get("pit_gap_width", 4.0)) * 0.5
	var pos_in := Vector2(pos.x, pos.z).length() < pit
	var target_in := Vector2(target.x, target.z).length() < pit
	if pos_in and target_in:
		return target
	if pos_in:
		# sortir de la fosse du côté de la cible : s'aligner sur l'entrée, puis la franchir
		var s := signf(target.x) if absf(target.x) > 0.001 else (signf(pos.x) if absf(pos.x) > 0.001 else 1.0)
		var inner := Vector3(s * (pit - clear), pos.y, 0.0)
		var aligned := absf(pos.z) < lane * 0.6 and s * pos.x >= pit - clear - reach
		return Vector3(s * (pit + clear), pos.y, 0.0) if aligned or flat_distance(pos, inner) < reach else inner
	if target_in:
		var s := signf(pos.x) if absf(pos.x) > 0.001 else 1.0
		var outer := Vector3(s * (pit + clear), pos.y, 0.0)
		var aligned := absf(pos.z) < lane * 0.6 and s * pos.x <= pit + clear + reach
		return target if aligned or flat_distance(pos, outer) < reach else outer
	if pos.x * target.x >= 0.0:
		return target
	# changer de moitié : Brèche qui rallonge le moins le trajet (la première de la liste à égalité)
	var best_z := 0.0
	var best_cost := INF
	for z: Variant in layout.get("gaps_z", []):
		var cost := absf(pos.z - float(z)) + absf(target.z - float(z))
		if cost < best_cost:
			best_cost = cost
			best_z = float(z)
	var side := signf(pos.x) if absf(pos.x) > 0.001 else -signf(target.x)
	var entry := Vector3(side * clear, pos.y, best_z)
	var in_lane := absf(pos.z - best_z) < float(layout.get("gap_width", 4.0)) * 0.3 and absf(pos.x) <= clear + reach
	return Vector3(-side * clear, pos.y, best_z) if in_lane or flat_distance(pos, entry) < reach else entry


## Direction de marche (x, z du monde, normée ; nulle si on y est) de `pos` vers `waypoint` en contournant les
## obstacles ronds `obstacles` gonflés de `margin` m : si le segment en coupe un, on vise sa tangente du côté le plus
## court (le côté gauche à égalité). Un obstacle qui contient le point visé est ignoré (on y va exprès : fosse, Foreuse).
static func steer(pos: Vector3, waypoint: Vector3, p_obstacles: Array, margin: float) -> Vector2:
	var from := Vector2(pos.x, pos.z)
	var to := Vector2(waypoint.x, waypoint.z)
	var span := to - from
	var dist := span.length()
	if dist < 0.001:
		return Vector2.ZERO
	var dir := span / dist
	var blocker := {}
	var blocker_along := INF
	for o: Dictionary in p_obstacles:
		var c: Vector2 = o["c"]
		var r := float(o["r"]) + margin
		if (to - c).length() < r:
			continue
		if bool(o.get("pit", false)) and (from - c).length() < float(o["r"]):
			continue   # dans la fosse : son anneau n'est pas un obstacle rond, on en sort par l'entrée
		var along := (c - from).dot(dir)
		if along <= 0.0 or along >= dist:
			continue   # derrière le bot, ou derrière le point visé (qui n'est pas dans l'obstacle : vu plus haut)
		var off := (c - from) - dir * along
		if off.length() < r and along < blocker_along:
			blocker_along = along
			blocker = o
	if blocker.is_empty():
		return dir
	var c: Vector2 = blocker["c"]
	var r := float(blocker["r"]) + margin
	var rel := c - from
	var d := rel.length()
	var left := Vector2(-dir.y, dir.x)
	# côté de contournement : celui où l'obstacle dépasse le moins de la ligne droite
	var side := 1.0 if rel.dot(left) <= 0.0 else -1.0
	if d <= r:
		# déjà dans la marge : glisser le long du bord en s'écartant un peu
		var out_dir := (-rel / d) if d > 0.001 else left
		var tangent := Vector2(-out_dir.y, out_dir.x)
		if tangent.dot(dir) < 0.0:
			tangent = -tangent
		return (tangent + out_dir * 0.5).normalized()
	var angle := asin(clampf(r / d, 0.0, 1.0))
	return (rel / d).rotated(angle * side)
