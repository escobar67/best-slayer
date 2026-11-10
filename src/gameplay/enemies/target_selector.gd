extends RefCounted
## Choix de cible par menace (GDD IA ennemie, R4, F1) : logique pure, une instance par ennemi.
## s_i = d_i − threat_bonus × h_i, h_i = 1 si le héros i a frappé cet ennemi dans les `threat_window` dernières s.
## Cible = plus petit s_i (égalité → plus petit emplacement). Hystérésis : on ne change que si
## s_nouveau < s_actuel − switch_margin ET switch_cooldown s depuis le dernier changement,
## sauf si la cible actuelle n'est plus ciblable (changement immédiat).
## L'horloge (`now`, en secondes) est fournie par l'appelant : aucune dépendance au temps réel.

var threat_bonus := 6.0
var threat_window := 3.0
var switch_margin := 2.0
var switch_cooldown := 2.0

## Clé du héros ciblé (-1 = aucune cible)
var current_key := -1
var _last_switch := -INF
## clé du héros → instant de son dernier coup sur cet ennemi
var _last_hit := {}


## Réglages (enemies.json → ai.targeting).
func configure(cfg: Dictionary) -> void:
	threat_bonus = float(cfg.get("threat_bonus", threat_bonus))
	threat_window = float(cfg.get("threat_window", threat_window))
	switch_margin = float(cfg.get("switch_margin", switch_margin))
	switch_cooldown = float(cfg.get("switch_cooldown", switch_cooldown))


## Le héros `key` a infligé des dégâts à cet ennemi à l'instant `now`.
func record_hit(key: int, now: float) -> void:
	_last_hit[key] = now


## F1 — score d'un héros (plus petit = plus menaçant).
func score(key: int, distance: float, now: float) -> float:
	var h := 1.0 if _last_hit.has(key) and now - float(_last_hit[key]) <= threat_window else 0.0
	return distance - threat_bonus * h


## Choisit la cible parmi `candidates` : [{"key": int, "slot": int, "distance": float, "targetable": bool}].
## Renvoie la clé retenue, ou -1 si aucun héros n'est ciblable.
func pick(candidates: Array, now: float) -> int:
	var best_key := -1
	var best_score := INF
	var best_slot := 1 << 30
	var current_score := INF
	var current_valid := false
	for c: Dictionary in candidates:
		if not bool(c.get("targetable", true)):
			continue
		var key := int(c["key"])
		var s := score(key, float(c["distance"]), now)
		var slot := int(c.get("slot", 0))
		if key == current_key:
			current_valid = true
			current_score = s
		if s < best_score or (is_equal_approx(s, best_score) and slot < best_slot):
			best_key = key
			best_score = s
			best_slot = slot
	if best_key == -1:
		current_key = -1
		return -1
	if not current_valid:
		_switch(best_key, now)
	elif best_key != current_key and best_score < current_score - switch_margin \
			and now - _last_switch >= switch_cooldown:
		_switch(best_key, now)
	return current_key


func _switch(key: int, now: float) -> void:
	current_key = key
	_last_switch = now
