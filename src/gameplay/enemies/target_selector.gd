extends RefCounted
## Choix de cible par menace (GDD IA ennemie, R4, F1) : logique pure, une instance par ennemi.
## s_i = d_i − threat_bonus × h_i, h_i = 1 si le héros i a frappé cet ennemi dans les `threat_window` dernières s.
## Cible = plus petit s_i (égalité → plus petit emplacement). Hystérésis : on ne change que si
## s_nouveau < s_actuel − switch_margin ET switch_cooldown s depuis le dernier changement,
## sauf si la cible actuelle n'est plus ciblable (changement immédiat).
## L'horloge (`now`, en secondes) est fournie par l'appelant : aucune dépendance au temps réel.
## Menace par les dégâts (boss et Élites, décision de Juan David du 2026-11-22, GDD Multijoueur PVE B4) : chaque coup
## ajoute ses dégâts à la menace T_i du héros, qui décroît de moitié toutes les `damage_half_life` s (fenêtre glissante).
## Le héros qui a infligé le plus de dégâts récemment gagne `damage_threat_bonus` m, les autres en proportion :
## s_i = d_i − threat_bonus × h_i − damage_threat_bonus × T_i / max_j T_j. 0 m (ennemis normaux) = règle d'origine.
## Provocation de la garde (GDD Multijoueur PVE S1) : un candidat `guarding` à moins de `guard_radius` m est
## **prioritaire** (il passe devant tout héros sans garde, sans attendre l'hystérésis) et son bonus vaut au moins
## `guard_threat_bonus` : s_i = d_i − max(bonus, garde).

var threat_bonus := 6.0
var threat_window := 3.0
var switch_margin := 2.0
var switch_cooldown := 2.0
var guard_threat_bonus := 0.0
var guard_radius := 0.0
var damage_threat_bonus := 0.0
var damage_half_life := 3.0

## Clé du héros ciblé (-1 = aucune cible)
var current_key := -1
var _last_switch := -INF
## clé du héros → instant de son dernier coup sur cet ennemi
var _last_hit := {}
## clé du héros → [menace (dégâts) à l'instant `at`, at]
var _threat := {}


## Réglages (enemies.json → ai.targeting).
func configure(cfg: Dictionary) -> void:
	threat_bonus = float(cfg.get("threat_bonus", threat_bonus))
	threat_window = float(cfg.get("threat_window", threat_window))
	switch_margin = float(cfg.get("switch_margin", switch_margin))
	switch_cooldown = float(cfg.get("switch_cooldown", switch_cooldown))
	guard_threat_bonus = float(cfg.get("guard_threat_bonus", guard_threat_bonus))
	guard_radius = float(cfg.get("guard_radius", guard_radius))
	damage_threat_bonus = float(cfg.get("damage_threat_bonus", damage_threat_bonus))
	damage_half_life = maxf(float(cfg.get("damage_half_life", damage_half_life)), 0.01)


## Le héros `key` a infligé `amount` dégâts à cet ennemi à l'instant `now`.
func record_hit(key: int, now: float, amount := 0.0) -> void:
	_last_hit[key] = now
	if damage_threat_bonus > 0.0 and amount > 0.0:
		_threat[key] = [damage_threat(key, now) + amount, now]


## Menace de dégâts du héros `key` à l'instant `now` (dégâts récents, moitié en moins toutes les `damage_half_life` s).
## Exemple (demi-vie 4 s) : 100 dégâts à t = 0 → 50 à t = 4, 25 à t = 8.
func damage_threat(key: int, now: float) -> float:
	if not _threat.has(key):
		return 0.0
	var entry: Array = _threat[key]
	return float(entry[0]) * pow(0.5, maxf(now - float(entry[1]), 0.0) / damage_half_life)


## F1 — score d'un héros (plus petit = plus menaçant). `guarding` : le héros tient sa garde (provocation S1).
## `top` : plus grande menace de dégâts parmi les candidats (−1 : calculée sur tous les héros qui ont frappé).
## Exemple (6 ; 12 ; 8 m) : à 5 m en garde sans frapper → 5 − 12 = −7 ; à 3 m qui frappe → 3 − 6 = −3.
## Exemple boss (6 ; 10 m) : à 6 m, auteur de tous les dégâts récents → 6 − 6 − 10 = −10.
func score(key: int, distance: float, now: float, guarding := false, top := -1.0) -> float:
	var h := 1.0 if _last_hit.has(key) and now - float(_last_hit[key]) <= threat_window else 0.0
	var bonus := threat_bonus * h
	if damage_threat_bonus > 0.0:
		if top < 0.0:
			top = 0.0
			for k: Variant in _threat:
				top = maxf(top, damage_threat(int(k), now))
		if top > 0.0:
			bonus += damage_threat_bonus * damage_threat(key, now) / top
	if _taunts(guarding, distance):
		bonus = maxf(bonus, guard_threat_bonus)
	return distance - bonus


func _taunts(guarding: bool, distance: float) -> bool:
	return guarding and guard_threat_bonus > 0.0 and distance <= guard_radius


## Choisit la cible parmi `candidates` : [{"key": int, "slot": int, "distance": float, "targetable": bool,
## "guarding": bool (facultatif)}].
## Renvoie la clé retenue, ou -1 si aucun héros n'est ciblable.
func pick(candidates: Array, now: float) -> int:
	var top := 0.0
	if damage_threat_bonus > 0.0:
		for c: Dictionary in candidates:
			if bool(c.get("targetable", true)):
				top = maxf(top, damage_threat(int(c["key"]), now))
	var best_key := -1
	var best_score := INF
	var best_slot := 1 << 30
	var best_tier := -1
	var current_score := INF
	var current_tier := 0
	var current_valid := false
	for c: Dictionary in candidates:
		if not bool(c.get("targetable", true)):
			continue
		var key := int(c["key"])
		var distance := float(c["distance"])
		var guarding := bool(c.get("guarding", false))
		var s := score(key, distance, now, guarding, top)
		var tier := 1 if _taunts(guarding, distance) else 0
		var slot := int(c.get("slot", 0))
		if key == current_key:
			current_valid = true
			current_score = s
			current_tier = tier
		if tier > best_tier or (tier == best_tier and (s < best_score or (is_equal_approx(s, best_score) and slot < best_slot))):
			best_key = key
			best_score = s
			best_slot = slot
			best_tier = tier
	if best_key == -1:
		current_key = -1
		return -1
	if not current_valid or (best_key != current_key and best_tier > current_tier):
		_switch(best_key, now)   # cible perdue, ou provocation : changement immédiat
	elif best_key != current_key and best_tier == current_tier and best_score < current_score - switch_margin \
			and now - _last_switch >= switch_cooldown:
		_switch(best_key, now)
	return current_key


func _switch(key: int, now: float) -> void:
	current_key = key
	_last_switch = now
