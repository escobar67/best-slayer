extends RefCounted
## Règles propres aux types d'ennemis (GDD IA ennemie, F4, F5) : logique pure, sans nœud ni physique.


## F4 — bouclier du Tank. Multiplicateur du dégât brut : (1 − reduction) si le coup vient « de face » (angle entre
## l'avant du Tank et la direction vers la source ≤ half_angle_deg), n'est pas un dégât de zone et que le bouclier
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


## Projection contre le décor (idée retenue du 2026-12-02, `enemies.json > ai > wall_slam`) : vrai si un coup dont le
## recul après résistance vaut `effective_knockback` (m/s) « arme » l'ennemi, c'est-à-dire peut l'étourdir s'il heurte
## un mur ou un obstacle avant que son recul ne retombe. Seul un coup de héros arme (`from_hero`).
static func wall_slam_arms(cfg: Dictionary, effective_knockback: float, from_hero: bool) -> bool:
	return bool(cfg.get("enabled", true)) and from_hero \
			and effective_knockback >= float(cfg.get("min_knockback", 9.5))


## Vitesse (m/s) avec laquelle le recul `knockback` rentre dans une surface de normale `normal`, projetées au sol ;
## 0 si la surface est un sol ou une pente (|n.y| > `max_normal_y`) ou si le recul n'entre pas dedans.
## Exemple : recul (−8, 0, 0) contre un mur de normale (1, 0, 0) → 8.
static func wall_impact_speed(knockback: Vector3, normal: Vector3, max_normal_y: float) -> float:
	if absf(normal.y) > max_normal_y:
		return 0.0
	var n := Vector3(normal.x, 0.0, normal.z)
	if n.length_squared() < 0.0001:
		return 0.0
	return maxf(-Vector3(knockback.x, 0.0, knockback.z).dot(n.normalized()), 0.0)


## Durée d'étourdissement (s) d'un ennemi armé qui heurte le décor à `impact_speed` m/s : `stun_s` (Élite :
## `elite_stun_s`) si l'impact atteint `min_impact_speed`, sinon 0.
static func wall_slam_stun(cfg: Dictionary, impact_speed: float, is_elite: bool) -> float:
	if impact_speed < float(cfg.get("min_impact_speed", 3.0)):
		return 0.0
	return float(cfg.get("elite_stun_s" if is_elite else "stun_s", 0.5 if is_elite else 1.0))
