extends RefCounted
## Armure adaptative à palier du boss final (questionnaire du 2026-12-13, idée « Isaac »). Aucun nœud, aucun hasard.
##
## Les dégâts reçus sont cumulés sur une fenêtre glissante (`window_ticks`). Chaque fois que le cumul dépasse
## `threshold_share` des PV max, l'armure monte d'un palier (jusqu'à `max_tier`) ; chaque palier réduit les
## dégâts de `reduction_per_tier`. Après `calm_ticks` sans dégât, un palier retombe. Un joueur qui empile les
## multiplicateurs butte donc sur l'armure, un joueur qui alterne esquive et coups la garde basse.
## Données : `bosses.json > armor` (désactivée si `enabled` est faux).

var enabled := false
var window_ticks := 300
var threshold_share := 0.12
var max_tier := 3
var reduction_per_tier := 0.15
var calm_ticks := 180

var tier := 0
var _window: Array = []   # [{"tick": int, "dmg": float}]
var _tick := 0
var _last_hit_tick := 0


func _init(cfg: Dictionary = {}) -> void:
	enabled = bool(cfg.get("enabled", false))
	window_ticks = int(cfg.get("window_ticks", window_ticks))
	threshold_share = float(cfg.get("threshold_share", threshold_share))
	max_tier = int(cfg.get("max_tier", max_tier))
	reduction_per_tier = float(cfg.get("reduction_per_tier", reduction_per_tier))
	calm_ticks = int(cfg.get("calm_ticks", calm_ticks))


## Avance d'un tick de simulation : purge la fenêtre et fait retomber un palier après le calme.
func tick() -> void:
	_tick += 1
	while not _window.is_empty() and _tick - int(_window[0]["tick"]) > window_ticks:
		_window.pop_front()
	if tier > 0 and _tick - _last_hit_tick >= calm_ticks:
		tier -= 1
		_last_hit_tick = _tick


## Multiplicateur de dégâts du palier courant (1 = aucune armure).
func damage_mult() -> float:
	if not enabled:
		return 1.0
	return maxf(1.0 - reduction_per_tier * float(tier), 0.0)


## Enregistre `dmg` points réellement infligés ; monte d'un palier si le cumul de la fenêtre dépasse le seuil.
func record(dmg: float, max_health: float) -> void:
	if not enabled or dmg <= 0.0 or max_health <= 0.0:
		return
	_window.append({"tick": _tick, "dmg": dmg})
	_last_hit_tick = _tick
	var total := 0.0
	for e: Dictionary in _window:
		total += float(e["dmg"])
	if total >= threshold_share * max_health and tier < max_tier:
		tier += 1
		_window.clear()
