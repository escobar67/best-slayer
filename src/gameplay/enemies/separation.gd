extends RefCounted
## Séparation entre ennemis (GDD IA ennemie, R6) : logique pure.
## Sans jetons d'attaque, la lisibilité vient de groupes qui ne se superposent pas : chaque ennemi garde au moins
## `min_dist` (1,2 m) entre son centre et celui de ses voisins.
## Pilotage : (1) la part de la vitesse voulue qui va VERS un voisin proche (à moins de min_dist × lookahead) est
## annulée — on « fait la queue » au lieu de pousser dans le tas, avec un peu d'anticipation ; (2) une poussée
## proportionnelle au chevauchement (× gain) écarte les voisins déjà trop proches.

## Coefficient d'angle d'or : direction de repli déterministe quand deux centres sont confondus.
const GOLDEN_ANGLE := 2.39996


## Vitesse horizontale corrigée pour l'ennemi en `pos` qui veut `desired`, face aux centres `neighbors` (lui exclu).
static func steer(pos: Vector3, desired: Vector3, neighbors: PackedVector3Array, min_dist: float, gain: float,
		lookahead := 1.25) -> Vector3:
	var push := Vector3.ZERO
	var look := min_dist * maxf(lookahead, 1.0)
	var look_sq := look * look
	var v := Vector3(desired.x, 0.0, desired.z)
	var aways: Array[Vector3] = []
	for i in neighbors.size():
		var off := Vector3(pos.x - neighbors[i].x, 0.0, pos.z - neighbors[i].z)
		var d_sq := off.length_squared()
		if d_sq >= look_sq:
			continue
		var d := sqrt(d_sq)
		var away := off / d if d > 0.0001 else Vector3.RIGHT.rotated(Vector3.UP, GOLDEN_ANGLE * float(i + 1))
		aways.append(away)
		if d < min_dist:
			push += away * (min_dist - d)
	# Deux passes : retirer la composante vers un voisin peut en réintroduire une vers un autre
	for pass_i in 2:
		for away in aways:
			var into := v.dot(-away)
			if into > 0.0:
				v += away * into
	return v + push * gain


## Plus petite distance au sol entre deux centres (mesure de CA-13).
static func min_pair_distance(points: PackedVector3Array) -> float:
	var best := INF
	for i in points.size():
		for j in range(i + 1, points.size()):
			var a := points[i]
			var b := points[j]
			best = minf(best, Vector2(a.x - b.x, a.z - b.z).length())
	return best


## Grille de voisinage (cellules de `cell` m) : clé de cellule d'un point.
static func cell_of(p: Vector3, cell: float) -> Vector2i:
	return Vector2i(floori(p.x / cell), floori(p.z / cell))
