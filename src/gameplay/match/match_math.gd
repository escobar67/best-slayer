extends RefCounted
## Règles de partie (GDD Gestion de partie, F1 à F7). Logique pure, sans scène.

const PREP_SECONDS := 5.0
const WAVE_SECONDS := 65.0
const BREAK_SECONDS := 6.0
const BOSS_TIMES: Array[float] = [600.0, 1200.0]
const FINAL_BOSS_LATEST := 1620.0
const ENRAGE_START := 1800.0
const HARD_CAP := 2400.0
const SOLO_RESPAWNS := 2
const RESPAWN_TICKS := 180
const SPAWN_INVULN_TICKS := 120
const STREAK_GAP := 4.0
const SAFE_ENEMY_DIST := 10.0
const SAFE_HAZARD_DIST := 4.0

enum Outcome { NONE, VICTORY, DEFEAT }


## F1 : une vague se termine au nettoyage complet ou à la durée maximale.
static func wave_should_end(elapsed: float, enemies_alive: int) -> bool:
	return enemies_alive <= 0 or elapsed >= WAVE_SECONDS


static func boss_due(clock: float, boss_index: int) -> bool:
	return boss_index >= 0 and boss_index < BOSS_TIMES.size() and clock >= BOSS_TIMES[boss_index]


## F2 : une réapparition solo est possible tant que `respawns_used` < 2.
static func can_respawn_solo(respawns_used: int) -> bool:
	return respawns_used < SOLO_RESPAWNS


static func spawn_invulnerable(spawn_tick: int, now_tick: int) -> bool:
	return now_tick >= spawn_tick and now_tick < spawn_tick + SPAWN_INVULN_TICKS


## Le délai de réapparition est gelé tant qu'une offre est ouverte.
static func advance_respawn(remaining_ticks: int, offer_open: bool) -> int:
	return remaining_ticks if offer_open else maxi(0, remaining_ticks - 1)


## F3 : délai coop, en secondes (t en minutes) : min(base + per_minute × t ; cap). Les valeurs du jeu viennent de
## `arena_waves.json > coop_respawn` (MatchServer.respawn_seconds) ; les défauts sont ceux du GDD.
static func coop_respawn_seconds(minutes: float, base := 5.0, per_minute := 0.5, cap := 20.0) -> float:
	return minf(base + per_minute * maxf(minutes, 0.0), cap)


## F4 : délai PVP, en secondes (niveau, t en minutes) : min(base + per_level × L + per_minute × t ; cap). Les valeurs
## du jeu viennent de `arena_waves.json > pvp_respawn` (MatchServer.respawn_seconds) ; les défauts sont ceux du GDD.
static func pvp_respawn_seconds(level: int, minutes: float, base := 6.0, per_level := 0.6, per_minute := 0.3,
		cap := 30.0) -> float:
	return minf(base + per_level * float(level) + per_minute * minutes, cap)


## F5 : la série monte si l'écart avec l'élimination précédente est ≤ 4 s, sinon elle repart à 1.
static func next_streak(streak: int, last_kill: float, now: float) -> int:
	return streak + 1 if streak > 0 and now - last_kill <= STREAK_GAP else 1


static func streak_expired(last_kill: float, now: float) -> bool:
	return now - last_kill > STREAK_GAP


## F5 : +1 % de `damage` (add) par tranche de 10, maximum +10 %.
static func streak_damage_bonus(streak: int) -> float:
	return minf(float(streak / 10) * 0.01, 0.10)


## F7 : multiplicateur de dégâts du boss (+10 % par minute après 30:00).
static func enrage_multiplier(clock: float) -> float:
	return 1.0 if clock <= ENRAGE_START else 1.0 + 0.1 * (clock - ENRAGE_START) / 60.0


## Défaite d'équipe (GDD Multijoueur PVE M2) : à la fin d'un tick, aucun héros connecté n'est vivant.
## États : "alive" (vivant), "dead" (mort, délai ou stèle en cours : NE compte PAS comme vivant), "disconnected" (ignoré),
## "respawning" = revient À CE TICK (M2 : compte comme vivant ; MatchServer, lui, résout les réapparitions du tick
## avant le contrôle et passe donc ce héros comme "alive"). Si tous sont déconnectés, pas de défaite ici (attente de 60 s).
static func team_wiped(states: Array) -> bool:
	var connected := 0
	for s: String in states:
		if s == "disconnected":
			continue
		connected += 1
		if s == "alive" or s == "respawning":
			return false
	return connected > 0


## Ordre du tick : victoire avant défaite ; limite dure de 40 min en PVE.
static func resolve_tick(final_boss_dead: bool, defeat_condition: bool, clock: float) -> Outcome:
	if final_boss_dead:
		return Outcome.VICTORY
	if defeat_condition or clock >= HARD_CAP:
		return Outcome.DEFEAT
	return Outcome.NONE


## F6 : choix du point de réapparition. `candidates` : [{"index": int, "pos": Vector3}].
## Valide : ≥ 10 m de tout ennemi, ≥ 4 m de tout danger. Coop : le plus proche d'un allié ; sinon du centre.
## Sans point valide : le plus éloigné des ennemis. Égalité : plus petit indice. Renvoie l'indice, -1 si aucun candidat.
static func choose_safe_point(candidates: Array, enemies: Array, hazards: Array, allies: Array, center: Vector3) -> int:
	var best := -1
	var best_score := INF
	for c: Dictionary in candidates:
		var pos: Vector3 = c["pos"]
		if _min_dist(pos, enemies) < SAFE_ENEMY_DIST or _min_dist(pos, hazards) < SAFE_HAZARD_DIST:
			continue
		var score := _min_dist(pos, allies) if not allies.is_empty() else pos.distance_to(center)
		var idx := int(c["index"])
		if score < best_score or (is_equal_approx(score, best_score) and idx < best):
			best_score = score
			best = idx
	if best >= 0:
		return best
	var far := -INF
	for c: Dictionary in candidates:
		var d := _min_dist(c["pos"], enemies)
		var idx := int(c["index"])
		if d > far or (is_equal_approx(d, far) and idx < best):
			far = d
			best = idx
	return best


static func _min_dist(pos: Vector3, points: Array) -> float:
	var m := INF
	for p: Vector3 in points:
		m = minf(m, pos.distance_to(p))
	return m
