extends RefCounted
## Partage d'XP par proximité (GDD XP & niveaux R3, F4, CA-05). Logique pure, appelée par le serveur seulement.
## Le héros qui ramasse une gemme en reçoit toute la valeur ; chaque coéquipier VIVANT à moins de `share_distance`
## (mesurée à plat, sur X/Z, depuis le ramasseur au tick du ramassage) reçoit `valeur × share_fraction`
## (1,0 par défaut : pas de division). Un coéquipier éloigné ou mort ne reçoit rien. En solo, rien ne change.

const DEFAULT_SHARE_DISTANCE := 15.0
const DEFAULT_SHARE_FRACTION := 1.0


## Distance « à plat » (la hauteur est ignorée : un héros qui saute reste dans le rayon).
static func flat_distance(a: Vector3, b: Vector3) -> float:
	return Vector2(a.x - b.x, a.z - b.z).length()


## Gains d'XP de chaque héros, dans l'ordre de `positions`.
## `picker` : index du ramasseur ; `alive[i]` : le héros i est vivant.
## Renvoie un tableau de même taille (0.0 pour ceux qui ne reçoivent rien).
## `is_server` faux (client) : rien n'est distribué — seul le serveur décide (ADR-0006).
static func shares(picker: int, positions: Array, alive: Array, value: float,
		share_distance: float = DEFAULT_SHARE_DISTANCE, share_fraction: float = DEFAULT_SHARE_FRACTION,
		is_server: bool = true) -> Array[float]:
	var out: Array[float] = []
	out.resize(positions.size())
	out.fill(0.0)
	if not is_server or picker < 0 or picker >= positions.size() or value <= 0.0:
		return out
	out[picker] = value
	var origin: Vector3 = positions[picker]
	for i in positions.size():
		if i == picker:
			continue
		var is_alive := bool(alive[i]) if i < alive.size() else false
		if not is_alive:
			continue  # GDD : héros mort dans le rayon exclu, il ne perd rien
		if flat_distance(origin, positions[i]) < share_distance:
			out[i] = value * clampf(share_fraction, 0.0, 1.0)
	return out


## Lecture des réglages dans les données (GameData, domaine `progression`).
static func settings(progression: Dictionary) -> Dictionary:
	return {
		"distance": float(progression.get("xp_share_distance", DEFAULT_SHARE_DISTANCE)),
		"fraction": float(progression.get("xp_share_fraction", DEFAULT_SHARE_FRACTION)),
	}
