extends RefCounted
## Joueur d'attaque par phases (ADR-0003, ADR-0004 ; GDD Combat & dégâts R4, F3, F4).
## Logique pure en ticks : aucune scène, aucune requête physique. Le propriétaire (héros, ennemi) appelle `step()`
## une fois par tick de physique et, pendant la phase ACTIVE, interroge la physique sur `current_sector()`.
##
## États et transitions :
## | Phase       | Durée (ticks)            | Sortie                                                |
## |-------------|--------------------------|-------------------------------------------------------|
## | IDLE        | —                        | → WINDUP (`start`)                                    |
## | WINDUP      | phases[0]                | → ACTIVE · → IDLE (`cancel` : dash, interruption)      |
## | ACTIVE      | phases[1], secteur k/n   | → RECOVERY · → IDLE (`cancel`)                        |
## | RECOVERY    | phases[2]                | → IDLE · → WINDUP (coup suivant du combo, `start`)    |
## La fenêtre de combo s'ouvre au début de la récupération (F3) ; elle est gérée par le propriétaire.

const HitRegistry := preload("res://src/gameplay/combat/hit_registry.gd")

enum Phase { IDLE, WINDUP, ACTIVE, RECOVERY }

signal phase_changed(phase: int, elapsed: int)

var phase := Phase.IDLE
## Durées [préparation, active, récupération] du coup en cours, en ticks
var phases: Array[int] = [0, 0, 0]
## Ticks écoulés depuis `start` (le tick de départ compte comme 1 après le premier `step`)
var elapsed := 0
## Arc total balayé (degrés) et sens du balayage (F4 : droite → gauche, inversé pour le coup 2)
var arc_deg := 140.0
var mirrored := false
## Registre « déjà touché » du coup en cours : une seule touche par cible et par coup
var registry: RefCounted = HitRegistry.new()


## Lance un coup : registre remis à zéro, phase de préparation.
func start(phase_ticks: Array[int], total_arc_deg: float, mirror := false) -> void:
	phases = phase_ticks.duplicate()
	for i in 3:
		phases[i] = maxi(phases[i], 1 if i == 1 else 0)
	arc_deg = total_arc_deg
	mirrored = mirror
	elapsed = 0
	registry.reset()
	_set_phase(Phase.WINDUP)


## Annule le coup (dash, interruption, étourdissement).
func cancel() -> void:
	elapsed = 0
	_set_phase(Phase.IDLE)


func is_busy() -> bool:
	return phase != Phase.IDLE


## Avance d'un tick et renvoie la phase de ce tick.
func step() -> int:
	if phase == Phase.IDLE:
		return phase
	elapsed += 1
	var w := phases[0]
	var a := phases[1]
	var r := phases[2]
	var next := Phase.IDLE
	if elapsed <= w:
		next = Phase.WINDUP
	elif elapsed <= w + a:
		next = Phase.ACTIVE
	elif elapsed <= w + a + r:
		next = Phase.RECOVERY
	if next != phase:
		_set_phase(next)
	return phase


## Indice du tick actif courant (1..n), 0 hors phase active.
func active_index() -> int:
	if phase != Phase.ACTIVE:
		return 0
	return elapsed - phases[0]


func is_first_active_tick() -> bool:
	return active_index() == 1


## Secteur balayé au tick actif courant, en degrés relatifs à la direction d'attaque (x = début, y = fin).
func current_sector() -> Vector2:
	return sector(active_index(), phases[1], arc_deg, mirrored)


## F4 : secteur du tick actif k sur n : de −arc/2 + arc(k−1)/n à −arc/2 + arc·k/n (inversé si `mirror`).
static func sector(k: int, n: int, total_arc_deg: float, mirror := false) -> Vector2:
	if k <= 0 or n <= 0:
		return Vector2.ZERO
	var half := total_arc_deg * 0.5
	var from := -half + total_arc_deg * float(k - 1) / float(n)
	var to := -half + total_arc_deg * float(k) / float(n)
	if mirror:
		return Vector2(-from, -to)
	return Vector2(from, to)


## Durée totale du coup en ticks.
func total_ticks() -> int:
	return phases[0] + phases[1] + phases[2]


func _set_phase(p: int) -> void:
	phase = p
	phase_changed.emit(phase, elapsed)
