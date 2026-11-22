extends RefCounted
## Tampon d'interpolation d'une entité chez l'invité (ADR-0015 point 5 ; plan multijoueur E13b) : garde les derniers
## états reçus (tick serveur, position, cap) et rend l'état au tick d'affichage, en retard de `interp_delay_ms` sur
## l'hôte : la position glisse entre deux instantanés au lieu de sauter 20 fois par seconde. Pas d'extrapolation : au-delà
## du dernier état, il est tenu (un instantané perdu ne fait pas partir l'entité dans le décor). Pure, testée seule.
##
## Exemple : buf.push(360, pos, yaw); var s := buf.sample(357.5)   # {"pos": Vector3, "yaw": float}

## États gardés au plus (4 = 200 ms à 20 instantanés par seconde).
const KEEP := 4

var _ticks: Array[int] = []
var _pos: Array[Vector3] = []
var _yaw: Array[float] = []


## Ajoute l'état du tick serveur `tick` (ignoré s'il n'est pas plus récent que le dernier).
func push(tick: int, pos: Vector3, yaw: float) -> void:
	if not _ticks.is_empty() and tick <= _ticks.back():
		return
	_ticks.append(tick)
	_pos.append(pos)
	_yaw.append(yaw)
	if _ticks.size() > KEEP:
		_ticks.pop_front()
		_pos.pop_front()
		_yaw.pop_front()


func is_empty() -> bool:
	return _ticks.is_empty()


func latest_tick() -> int:
	return _ticks.back() if not _ticks.is_empty() else -1


## État au tick (fractionnaire) `t` : interpolé entre les deux états qui l'encadrent, le plus ancien avant, le plus
## récent après. {} si rien n'a été reçu.
func sample(t: float) -> Dictionary:
	if _ticks.is_empty():
		return {}
	if t <= float(_ticks[0]):
		return {"pos": _pos[0], "yaw": _yaw[0]}
	for i in range(1, _ticks.size()):
		if t <= float(_ticks[i]):
			var a := float(_ticks[i - 1])
			var w := (t - a) / maxf(float(_ticks[i]) - a, 0.0001)
			return {"pos": _pos[i - 1].lerp(_pos[i], w), "yaw": lerp_angle(_yaw[i - 1], _yaw[i], w)}
	return {"pos": _pos.back(), "yaw": _yaw.back()}


## Position et cap échantillonnés par `sample_at` (lus juste après l'appel ; aucune allocation par tick).
var pos := Vector3.ZERO
var yaw := 0.0


## Comme `sample`, sans dictionnaire : pose `pos` et `yaw`. Renvoie faux si rien n'a été reçu.
func sample_at(t: float) -> bool:
	if _ticks.is_empty():
		return false
	if t <= float(_ticks[0]):
		pos = _pos[0]
		yaw = _yaw[0]
		return true
	for i in range(1, _ticks.size()):
		if t <= float(_ticks[i]):
			var a := float(_ticks[i - 1])
			var w := (t - a) / maxf(float(_ticks[i]) - a, 0.0001)
			pos = _pos[i - 1].lerp(_pos[i], w)
			yaw = lerp_angle(_yaw[i - 1], _yaw[i], w)
			return true
	pos = _pos.back()
	yaw = _yaw.back()
	return true
