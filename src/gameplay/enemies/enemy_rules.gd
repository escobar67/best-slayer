extends RefCounted
## Règles propres aux types d'ennemis (GDD IA ennemie, F4, F5) : logique pure, sans nœud ni physique.


## F4 — bouclier du Bastion. Multiplicateur du dégât brut : (1 − reduction) si le coup vient « de face » (angle entre
## l'avant du Bastion et la direction vers la source ≤ half_angle_deg), n'est pas un dégât de zone et que le bouclier
## n'est pas baissé (récupération) ; sinon 1. Les vecteurs sont projetés au sol.
static func shield_multiplier(forward: Vector3, to_source: Vector3, is_area: bool, lowered: bool,
		half_angle_deg: float, reduction: float) -> float:
	if is_area or lowered:
		return 1.0
	var f := Vector3(forward.x, 0.0, forward.z)
	var t := Vector3(to_source.x, 0.0, to_source.z)
	if f.length() < 0.001 or t.length() < 0.05:
		return 1.0
	return 1.0 - reduction if rad_to_deg(f.angle_to(t)) <= half_angle_deg else 1.0


## Vrai si un coup venant de `to_source` serait bloqué par le bouclier (pour le retour visuel et sonore).
static func is_frontal(forward: Vector3, to_source: Vector3, half_angle_deg: float) -> bool:
	return shield_multiplier(forward, to_source, false, false, half_angle_deg, 1.0) < 1.0


## Pétard : il explose à sa mort seulement s'il est tué PENDANT sa mèche (tué avant : pas d'explosion).
static func petard_explodes_on_death(fuse_lit: bool, killed_by_damage: bool) -> bool:
	return fuse_lit and killed_by_damage


## F5 — à qui créditer les dégâts de l'explosion sur les ennemis : au héros qui a tué le Pétard pendant sa mèche,
## sinon au héros qui l'a repoussé dans les `window` dernières secondes, sinon à personne (null).
static func blast_credit(killer: Object, killed_during_fuse: bool, pusher: Object, pushed_at: float, now: float,
		window: float) -> Object:
	if killed_during_fuse and is_instance_valid(killer):
		return killer
	if is_instance_valid(pusher) and now - pushed_at <= window:
		return pusher
	return null
