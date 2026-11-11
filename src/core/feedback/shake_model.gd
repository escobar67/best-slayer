extends RefCounted
## Secousse d'écran — logique pure (GDD Feedback & juice R7, F2).
##   décalage = trauma² × force_max × réglage_joueur ; trauma -= décroissance × dt ; trauma plafonné à 1,0.
## Le « bruit » est une somme de sinus fonction du temps : lisse, déterministe, et sans aucun tirage aléatoire
## (aucun flux de hasard, ni de gameplay ni cosmétique, n'est consommé).

var trauma := 0.0
var max_offset := 0.35
var max_roll_deg := 2.0
var decay := 2.5


func _init(offset := 0.35, roll_deg := 2.0, decay_per_s := 2.5) -> void:
	max_offset = offset
	max_roll_deg = roll_deg
	decay = decay_per_s


func add(amount: float) -> void:
	trauma = clampf(trauma + amount, 0.0, 1.0)


func step(dt: float) -> void:
	trauma = maxf(trauma - decay * dt, 0.0)


## Amplitude courante (mètres) pour un réglage joueur 0..1.
func magnitude(setting: float) -> float:
	return trauma * trauma * max_offset * clampf(setting, 0.0, 1.0)


## Décalage à l'instant `t` (secondes) : x, y en mètres, z = roulis en degrés (≤ max_roll_deg).
func offset(t: float, setting: float) -> Vector3:
	var k := trauma * trauma * clampf(setting, 0.0, 1.0)
	if k <= 0.0:
		return Vector3.ZERO
	return Vector3(
		_noise(t, 0.0) * max_offset * k,
		_noise(t, 7.3) * max_offset * k,
		_noise(t, 13.1) * max_roll_deg * k)


## Bruit lisse dans [-1, 1].
static func _noise(t: float, phase: float) -> float:
	return clampf(0.6 * sin(t * 37.0 + phase) + 0.4 * sin(t * 59.0 + phase * 1.7), -1.0, 1.0)
