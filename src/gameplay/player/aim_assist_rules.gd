extends RefCounted
## Aide à la visée à la manette (viseur fixe, morceau 2 du 2026-12-03 ; décidé avec Juan David le 2026-12-02 : « aide
## légère à la manette »). Règles pures, présentation locale : l'aide tourne la caméra du joueur, et la visée qui part
## dans la trame vient de cette caméra (rien de neuf côté serveur ni réseau). Deux effets, seulement quand le stick
## droit bouge (jamais à la souris, jamais caméra immobile) :
## - ralentissement : près d'un ennemi, la caméra tourne moins vite (`slow_factor` au centre, 1 au bord du cône) ;
## - léger collage : la caméra glisse vers l'ennemi à `pull_deg_s` au plus, en proportion de l'appui sur le stick.
## Réglages : `hero_controller.json > aim > assist` ; option « Aide à la visée (manette) » (Options > Jeu).
##
## Exemple :
##   var i := AimAssistRules.pick(cam_pos, cam_dir, [enemy_chest], 6.0, 30.0)   # 0, ou -1 si aucun ennemi dans le cône

## Indice de la cible la plus proche du centre de l'écran parmi `points`, si elle est à moins de `cone_deg` de l'axe
## `cam_dir` et à moins de `max_m` de `cam_pos` ; -1 sinon.
static func pick(cam_pos: Vector3, cam_dir: Vector3, points: Array, cone_deg: float, max_m: float) -> int:
	var best := -1
	var best_angle := deg_to_rad(cone_deg)
	for i in points.size():
		var to: Vector3 = points[i] - cam_pos
		var dist := to.length()
		if dist < 0.001 or dist > max_m:
			continue
		var angle := cam_dir.angle_to(to)
		if angle <= best_angle:
			best_angle = angle
			best = i
	return best


## Facteur de vitesse de la caméra au stick : `slow_factor` quand la cible est au centre (`angle_deg` 0), 1 au bord du
## cône et au-delà.
static func slowdown(angle_deg: float, cone_deg: float, slow_factor: float) -> float:
	if cone_deg <= 0.0 or angle_deg >= cone_deg:
		return 1.0
	return lerpf(slow_factor, 1.0, clampf(angle_deg / cone_deg, 0.0, 1.0))


## Rotation de collage pour ce tick (radians, `Vector2(lacet, tangage)`) : ramène l'écart `error` (radians, même
## convention) vers 0 à `pull_deg_s` au plus, en proportion de l'appui `stick` (0 à 1) ; ne dépasse jamais l'écart.
static func pull(error: Vector2, stick: float, pull_deg_s: float, delta: float) -> Vector2:
	var step := deg_to_rad(pull_deg_s) * clampf(stick, 0.0, 1.0) * delta
	var length := error.length()
	if length < 0.00001 or step <= 0.0:
		return Vector2.ZERO
	return error * minf(step / length, 1.0)


## Écart (lacet, tangage) en radians entre l'axe de la caméra `cam_dir` et la direction de `cam_pos` vers `point`.
static func error_to(cam_pos: Vector3, cam_dir: Vector3, point: Vector3) -> Vector2:
	var to := point - cam_pos
	var now := Vector2(atan2(-cam_dir.x, -cam_dir.z), atan2(cam_dir.y, Vector2(cam_dir.x, cam_dir.z).length()))
	var want := Vector2(atan2(-to.x, -to.z), atan2(to.y, Vector2(to.x, to.z).length()))
	return Vector2(wrapf(want.x - now.x, -PI, PI), want.y - now.y)


## Lacet d'attaque de mêlée aimanté (questionnaire 2026-12-13, « léger, 10° ») : lacet de la visée `aim_yaw` (radians), ramené
## vers l'ennemi de `points` (positions à plat autour de `origin`) le plus proche de l'axe si son écart est sous `cone_deg`
## et sa distance sous `max_m` ; sinon `aim_yaw` inchangé. Ne touche jamais la caméra.
static func melee_snap_yaw(origin: Vector3, aim_yaw: float, points: Array, cone_deg: float, max_m: float) -> float:
	var best := aim_yaw
	var best_err := deg_to_rad(cone_deg)
	for p in points:
		var to: Vector3 = p - origin
		to.y = 0.0
		var dist := to.length()
		if dist < 0.001 or dist > max_m:
			continue
		var yaw := atan2(-to.x, -to.z)
		var err := absf(wrapf(yaw - aim_yaw, -PI, PI))
		if err <= best_err:
			best_err = err
			best = aim_yaw + wrapf(yaw - aim_yaw, -PI, PI)
	return best
