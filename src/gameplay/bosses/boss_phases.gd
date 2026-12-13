extends RefCounted
## Phases d'un boss par seuils de PV (GDD Boss scriptés R5 et cas limites). Logique pure.
##
## - Les seuils sont des fractions décroissantes des PV max (ex. [0.5] ou [0.66, 0.33]).
## - **Pas de saut de phase** : un coup ne descend jamais sous le prochain seuil, le reste est perdu.
## - Seuil atteint pendant l'Étourdi : le changement est **différé** (`pending`) jusqu'à la fin de l'Étourdi.
##   En attendant, les dégâts passent jusqu'au seuil **suivant** (audit 2026-12-04 point 7, décision de Juan David) ;
##   avant la dernière phase, ils s'arrêtent à `MIN_PENDING_HP` : le boss ne meurt pas sans avoir joué sa phase.
##
## Exemple :
##   var ph := BossPhases.new([0.5])
##   dmg = ph.clamp_damage(health, max_health, dmg)
##   if ph.reached(health_after, max_health): ph.advance()

var thresholds: Array[float] = []
var phase := 1
## Seuil atteint mais changement de phase pas encore joué (Étourdi en cours)
var pending := false
## PV plancher quand un changement vers la dernière phase est en attente (aucun seuil suivant)
const MIN_PENDING_HP := 1.0


func _init(fractions: Array = []) -> void:
	for f in fractions:
		thresholds.append(float(f))


func phase_count() -> int:
	return thresholds.size() + 1


## PV du prochain seuil, ou -1 s'il n'y en a plus (dernière phase).
## Pendant un changement en attente (`pending`), c'est le seuil d'après : celui de la phase en attente est déjà atteint.
func next_threshold_hp(max_health: float) -> float:
	var i := phase - 1 + (1 if pending else 0)
	if i < thresholds.size():
		return max_health * thresholds[i]
	return -1.0


## Dégâts réellement retirés : plafonnés pour s'arrêter au prochain seuil.
func clamp_damage(health: float, max_health: float, dmg: float) -> float:
	var t := next_threshold_hp(max_health)
	if t < 0.0:
		if pending:
			return minf(dmg, maxf(health - MIN_PENDING_HP, 0.0))
		return dmg
	return minf(dmg, maxf(health - t, 0.0))


## Vrai si les PV sont au prochain seuil (ou dessous).
func reached(health: float, max_health: float) -> bool:
	var t := next_threshold_hp(max_health)
	return t >= 0.0 and health <= t + 0.001


## Passe à la phase suivante et renvoie son numéro.
func advance() -> int:
	pending = false
	phase = mini(phase + 1, phase_count())
	return phase


## Changement de phase à durée fixe (questionnaire du 2026-12-13, boss final) : vrai si le combat actif a duré au moins
## `interval_ticks` × la phase en cours et qu'il reste une phase à jouer. `fight_ticks` ne compte que le combat actif.
## Exemple : BossPhases.time_due(4500, 1, 4500, 3) → true ; BossPhases.time_due(4499, 1, 4500, 3) → false.
static func time_due(fight_ticks: int, current_phase: int, interval_ticks: int, phase_count: int) -> bool:
	if interval_ticks <= 0 or current_phase >= phase_count:
		return false
	return fight_ticks >= interval_ticks * current_phase
