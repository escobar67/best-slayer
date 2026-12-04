extends RefCounted
## Visée au viseur fixe (décision de Juan David du 2026-12-02 : « le viseur doit être fixe […] même si on vise vers le
## haut, le projectile part vers le haut », mêlée comprise) : règles pures. Le centre de l'écran désigne un point (décor
## ou ennemi touché par le rayon de la caméra) ; le héros vise CE point depuis sa poitrine, ce qui corrige la parallaxe
## de la caméra à l'épaule (le héros est à gauche de l'écran). Réglages : `hero_controller.json > aim`.
##
## Exemple :
##   AimRules.aim_from(Vector3(0, 1.2, 0), Vector3(0, 1.2, -10), Vector3.FORWARD, 2.0)   # Vector2(0, 0) : droit devant

## Lacet et tangage (radians, `Vector2(lacet, tangage)`) pour viser `point` depuis `origin`. Un point trop proche
## (moins de `min_dist` à l'horizontale, ex. le rayon touche un mur collé au héros) n'a pas de direction fiable : on vise
## alors dans l'axe `fallback_dir` (le rayon de la caméra). Convention du jeu : lacet 0 = −Z, tangage positif = haut.
static func aim_from(origin: Vector3, point: Vector3, fallback_dir: Vector3, min_dist: float) -> Vector2:
	var d := point - origin
	var flat := Vector2(d.x, d.z).length()
	if flat < min_dist or not d.is_finite():
		d = fallback_dir
		flat = Vector2(d.x, d.z).length()
	if flat < 0.0001 and absf(d.y) < 0.0001:
		return Vector2.ZERO
	return Vector2(atan2(-d.x, -d.z), atan2(d.y, flat))


## Direction 3D (longueur 1) d'un lacet et d'un tangage (inverse de `aim_from`).
static func vector(yaw: float, pitch: float) -> Vector3:
	return Vector3.FORWARD.rotated(Vector3.RIGHT, pitch).rotated(Vector3.UP, yaw)


## Point d'arrivée d'un tir lancé de `origin` vers `dir` sur `reach` mètres, jamais sous `floor_y + clearance` : un tir
## visé vers le sol s'arrête au ras du sol au lieu de s'enfoncer (les ennemis au sol restent touchables).
static func clamp_above_floor(origin: Vector3, dir: Vector3, reach: float, floor_y: float, clearance: float) -> Vector3:
	var p := origin + dir * reach
	var lowest := floor_y + clearance
	if p.y < lowest and dir.y < -0.0001:
		var t := (origin.y - lowest) / -dir.y
		p = origin + dir * clampf(t, 0.0, reach)
		p.y = maxf(p.y, lowest)
	return p


## Distance à l'horizontale (m) où un regard parti de `height` m au-dessus d'un sol plat, incliné de `pitch` radians
## (négatif = vers le bas), touche ce sol ; bornée à [`min_m`, `max_m`]. Regard horizontal ou vers le haut : `max_m`.
## Sert aux zones posées au sol sous le viseur (`player.gd > aim_ground_distance`).
##   AimRules.ground_distance(-PI / 4.0, 1.2, 1.5, 6.0)   # 1.5 (le sol est touché à 1,2 m, relevé au minimum)
static func ground_distance(pitch: float, height: float, min_m: float, max_m: float) -> float:
	if not is_finite(pitch) or pitch > -0.0001 or height <= 0.0:
		return max_m
	return clampf(height / tan(-pitch), min_m, max_m)
