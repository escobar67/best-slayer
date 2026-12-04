extends RefCounted
## Déroulé d'une attaque en ticks de simulation (GDD Combat F3, F4 ; ADR-0004, ADR-0006).
## Phases préparation → active → récupération ; la fenêtre de combo s'ouvre au début de la récupération.
## Logique pure : aucune requête de forme ici, le propriétaire interroge la zone pendant les ticks actifs.

enum Phase { IDLE, WINDUP, ACTIVE, RECOVERY }

const DEFAULT_PHASES := [3, 3, 8]
const DEFAULT_FINISHER_PHASES := [22, 4, 14]
const DEFAULT_COMBO_WINDOW := 24

var phase: int = Phase.IDLE
var phases: Array = [0, 0, 0]
var _left := 0
## Index du tick actif en cours (1..n) — 0 hors phase active
var active_index := 0
var combo_window_left := 0
var combo_window_ticks := DEFAULT_COMBO_WINDOW


## F3 : chaque phase = max(1, arrondi(base / attack_speed)), attack_speed ≥ 0,3.
static func scaled_phases(base: Array, attack_speed: float) -> Array:
	var asp := maxf(attack_speed, 0.3)
	return base.map(func(b): return maxi(1, roundi(float(b) / asp)))


## F4 : secteur (degrés, négatif = droite) couvert au tick actif k sur n ; `reverse` pour le coup 2 (gauche → droite).
static func sector(k: int, n: int, half_arc_deg: float, reverse := false) -> Vector2:
	var arc := half_arc_deg * 2.0
	var a := -half_arc_deg + arc * float(k - 1) / float(n)
	var b := -half_arc_deg + arc * float(k) / float(n)
	return Vector2(-b, -a) if reverse else Vector2(a, b)


func is_busy() -> bool:
	return phase != Phase.IDLE


func total_ticks() -> int:
	return int(phases[0]) + int(phases[1]) + int(phases[2])


## Ticks restants avant la fin du coup en cours (0 au repos). Sert à borner la mémoire de clic (audit 2026-12-04, point 6).
func ticks_left() -> int:
	match phase:
		Phase.WINDUP:
			return _left + int(phases[1]) + int(phases[2])
		Phase.ACTIVE:
			return _left + int(phases[2])
		Phase.RECOVERY:
			return _left
	return 0


func start(p_phases: Array) -> void:
	phases = p_phases.duplicate()
	phase = Phase.WINDUP
	_left = int(phases[0])
	active_index = 0
	combo_window_left = 0


## Annule l'attaque (dash) ; `keep_combo` laisse la fenêtre de combo ouverte.
func cancel(keep_combo: bool) -> void:
	phase = Phase.IDLE
	active_index = 0
	_left = 0
	combo_window_left = combo_window_ticks if keep_combo else 0


func close_combo() -> void:
	combo_window_left = 0


## Avance d'un tick. Renvoie le nom de l'événement : "", "active" (tick actif, voir active_index), "recovery", "done".
func step() -> String:
	if combo_window_left > 0:
		combo_window_left -= 1
	if phase == Phase.IDLE:
		return ""
	if phase == Phase.WINDUP:
		_left -= 1
		if _left <= 0:
			phase = Phase.ACTIVE
			_left = int(phases[1])
			active_index = 0
		return ""
	if phase == Phase.ACTIVE:
		active_index += 1
		_left -= 1
		if _left <= 0:
			phase = Phase.RECOVERY
			_left = int(phases[2])
			combo_window_left = combo_window_ticks
		return "active"
	# RECOVERY
	active_index = 0
	_left -= 1
	if _left <= 0:
		phase = Phase.IDLE
		return "done"
	return "recovery"
