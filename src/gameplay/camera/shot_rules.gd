extends RefCounted
## Plans de caméra des séquences de héros (arrivée, mort, réapparition, relève) : logique pure, sans nœud ni hasard
## (2026-11-25, demande de Juan David : « que la caméra les suive [...] puis qu'elle se mette directement en position
## là où elle est censée être » ; « pour la mort, la caméra s'élève pour montrer le personnage d'en haut »).
## GDD Feedback & juice R-F8, ADR-0017. Présentation locale seulement (ADR-0005) : rien ici ne touche la simulation.
##
## Un plan = une liste de points clés exprimés RELATIVEMENT au héros (ou à la caméra de jeu au départ du plan) :
##   t        : temps (s) dans la séquence ;
##   yaw      : angle autour de la cible (degrés ; 0 = derrière, comme la caméra de jeu ; 90 = à droite ; 180 = de face) ;
##   elev     : élévation (degrés ; positif = au-dessus, regard plongeant ; négatif = sous la cible, contre-plongée) ;
##   dist     : distance à la cible (m) ;
##   fov      : champ de vision (degrés ; absent = celui du joueur) ;
##   aim_up / aim_fwd / aim_side : cible = pieds du héros + décalages (m, repère du plan) ;
##   follow   : part (0 à 1) du décalage du corps suivie (chute, émergence, glissade), amortie par le nœud ;
##   roll     : roulis (degrés, à garder petit) ;
##   ease     : courbe du segment qui ARRIVE à la clé (EntranceRules.curve : linear, in, out, inout, snap).
## Chaque champ est interpolé sur les seules clés qui le donnent (EntranceRules.track) : une grue ne touche qu'`elev`,
## une poussée que `dist`, une orbite que `yaw`, un suivi de chute que `follow`.
## Les mouvements réutilisables (grue, travelling, orbite, poussée, whip-pan, suivi amorti, face vers dos) sont donc des
## combinaisons de pistes, pas du code propre à un héros.
##
## Exemple :
##   var shot := ShotRules.resolve(common, entrance_camera, "arrival", "full", false)
##   var s := ShotRules.sample(shot, 0.4)
##   var pos := ShotRules.orbit_position(aim, ref_yaw, s["yaw"], s["elev"], s["dist"])

const Rules := preload("res://src/gameplay/player/entrance_rules.gd")

## Réglage « Plans cinématiques » (Options > Jeu) : valeurs de `Settings.gameplay["cinematic_camera"]`.
const MODES := ["full", "reduced", "off"]
## Champs interpolés et leur valeur par défaut (pose proche de la caméra de jeu).
const FIELDS := {"yaw": 0.0, "elev": 10.0, "dist": 4.0, "aim_up": 1.6, "aim_fwd": 0.0, "aim_side": 0.0, "follow": 0.0,
	"roll": 0.0}
## Élévation bornée : au-delà, la visée vers le bas devient verticale et l'orientation n'est plus définie.
const ELEV_MAX := 84.0
## Avancement maximal du raccord tant que le verrou de l'arrivée tient encore (la remise se fait au tick du verrou).
const HOLD_BEFORE_LOCK := 0.999


## Mode valide (`full` par défaut pour une valeur inconnue).
static func mode_of(value: Variant) -> String:
	var m := str(value)
	return m if MODES.has(m) else "full"


## Plan résolu de `phase` pour `mode` (« full », « reduced », « off ») : copie du bloc `entrance > camera > <phase>`
## des données du héros, avec la variante `coop` qui remplace ses champs quand `coop` est vrai. Vide = pas de plan
## (mode « off », phase absente ou sans clés). Les réglages communs (`feedback.json > sequence_camera`) sont recopiés
## sous `common`.
static func resolve(common: Dictionary, camera: Dictionary, phase: String, mode: String, coop: bool) -> Dictionary:
	if mode_of(mode) == "off" or not (camera.get(phase) is Dictionary):
		return {}
	var shot := (camera[phase] as Dictionary).duplicate(true)
	if coop and shot.get("coop") is Dictionary:
		shot.merge((shot["coop"] as Dictionary).duplicate(true), true)
	shot.erase("coop")
	if not (shot.get("keys") is Array) or (shot["keys"] as Array).is_empty():
		return {}
	shot["mode"] = mode_of(mode)
	shot["phase"] = phase
	shot["common"] = common
	if shot["mode"] == "reduced":
		var red: Dictionary = common.get("reduced", {})
		shot["shake"] = []
		shot["drift_deg_s"] = 0.0
		shot["frame"] = "camera"   # aucune rotation autour du héros : le plan part de la caméra de jeu
		var cap := float(red.get("max_blend_in_s", 0.4))
		shot["blend_in_s"] = minf(float(shot.get("blend_in_s", 0.0)), cap) if shot.has("blend_in_s") else 0.0
	return shot


## Fin des clés (s) du plan.
static func last_key_time(shot: Dictionary) -> float:
	var last := 0.0
	for key: Variant in shot.get("keys", []):
		if key is Dictionary:
			last = maxf(last, float((key as Dictionary).get("t", 0.0)))
	return last


## Valeurs du plan au temps `t` (s) : un dictionnaire de FIELDS + « fov » (NAN si aucune clé ne le donne). Après la
## dernière clé, le lacet dérive de `drift_deg_s` °/s (tenue de la mort). En mode réduit, `reduce` est appliqué avec
## la pose de jeu `game` (voir `game_pose`).
static func sample(shot: Dictionary, t: float, game: Dictionary = {}) -> Dictionary:
	var keys: Variant = shot.get("keys", [])
	var out := {}
	for field: String in FIELDS:
		out[field] = Rules.track(keys, t, field, float(game.get(field, FIELDS[field])))
	out["fov"] = Rules.track(keys, t, "fov", NAN)
	var last := last_key_time(shot)
	if t > last:
		out["yaw"] = float(out["yaw"]) + float(shot.get("drift_deg_s", 0.0)) * (t - last)
	out["elev"] = clampf(float(out["elev"]), -ELEV_MAX, ELEV_MAX)
	if str(shot.get("mode", "full")) == "reduced":
		var amount := float((shot.get("common", {}) as Dictionary).get("reduced", {}).get("amount", 0.4))
		out = reduce(out, game, amount)
	return out


## Mode réduit : ni orbite, ni roulis ; élévation, distance, cible et champ de vision ramenés vers la pose de jeu
## (`amount` = part du mouvement gardée, 0 = caméra de jeu). Pure.
static func reduce(values: Dictionary, game: Dictionary, amount: float) -> Dictionary:
	var out := values.duplicate()
	var k := clampf(amount, 0.0, 1.0)
	out["yaw"] = 0.0
	out["roll"] = 0.0
	for field: String in ["elev", "dist", "aim_up", "aim_fwd", "aim_side"]:
		var g := float(game.get(field, FIELDS[field]))
		out[field] = g + (float(values[field]) - g) * k
	if not is_nan(float(values["fov"])) and game.has("fov"):
		out["fov"] = float(game["fov"]) + (float(values["fov"]) - float(game["fov"])) * k
	return out


## Pose de la caméra de jeu dans les termes d'un plan (`hero_controller.json > camera`) : derrière (yaw 0), élévation
## = −tangage, distance du bras, cible à la hauteur du pivot et décalée de l'épaule. `fov` : celui du joueur.
static func game_pose(camera_cfg: Dictionary, fov: float) -> Dictionary:
	return {"yaw": 0.0, "elev": -float(camera_cfg.get("pitch_deg", -10.0)), "dist": float(camera_cfg.get("distance", 3.9)),
		"aim_up": float(camera_cfg.get("pivot_height", 1.6)), "aim_fwd": 0.0,
		"aim_side": float(camera_cfg.get("shoulder_offset", 0.0)), "follow": 0.0, "roll": 0.0, "fov": fov}


## Avant (horizontal) d'un repère d'angle `ref_yaw` (radians, convention `Node3D.rotation.y`).
static func forward_of(ref_yaw: float) -> Vector3:
	return Vector3(-sin(ref_yaw), 0.0, -cos(ref_yaw))


## Droite (horizontale) d'un repère d'angle `ref_yaw`.
static func right_of(ref_yaw: float) -> Vector3:
	return Vector3(cos(ref_yaw), 0.0, -sin(ref_yaw))


## Cible du plan : `anchor` (pieds du héros) + décalages `aim_*` dans le repère `ref_yaw`, + `follow_offset` (décalage
## du corps déjà amorti et pondéré).
static func aim_point(anchor: Vector3, ref_yaw: float, values: Dictionary, follow_offset := Vector3.ZERO) -> Vector3:
	return anchor + Vector3.UP * float(values["aim_up"]) + forward_of(ref_yaw) * float(values["aim_fwd"]) \
		+ right_of(ref_yaw) * float(values["aim_side"]) + follow_offset


## Position de la caméra en orbite autour de `aim` : `yaw_deg` autour du repère `ref_yaw` (0 = derrière), `elev_deg`
## au-dessus, à `dist` m. Pure.
## Exemple : `orbit_position(Vector3.ZERO, 0.0, 0.0, 0.0, 4.0)` → (0, 0, 4) (derrière un héros qui regarde −Z).
static func orbit_position(aim: Vector3, ref_yaw: float, yaw_deg: float, elev_deg: float, dist: float) -> Vector3:
	var a := ref_yaw + deg_to_rad(yaw_deg)
	var h := Vector3(sin(a), 0.0, cos(a))
	var e := deg_to_rad(clampf(elev_deg, -ELEV_MAX, ELEV_MAX))
	return aim + (h * cos(e) + Vector3.UP * sin(e)) * maxf(dist, 0.05)


## Orientation d'une caméra en `from` qui regarde `to`, avec `roll_deg` de roulis. Pure.
static func look_basis(from: Vector3, to: Vector3, roll_deg := 0.0) -> Basis:
	var dir := to - from
	if dir.length_squared() < 0.000001:
		dir = Vector3.FORWARD
	var b := Basis.looking_at(dir.normalized(), Vector3.UP)
	if absf(roll_deg) > 0.001:
		b = b * Basis(Vector3.BACK, deg_to_rad(roll_deg))
	return b.orthonormalized()


## Mélange de deux poses de caméra : positions linéaires, rotations sphériques, `w` de 0 (a) à 1 (b). Pure.
static func blend_transform(a: Transform3D, b: Transform3D, w: float) -> Transform3D:
	w = clampf(w, 0.0, 1.0)
	if w <= 0.0:
		return a
	if w >= 1.0:
		return b
	var qa := a.basis.orthonormalized().get_rotation_quaternion()
	var qb := b.basis.orthonormalized().get_rotation_quaternion()
	return Transform3D(Basis(qa.slerp(qb, w)), a.origin.lerp(b.origin, w))


## Mort en coop : lacet (degrés, à AJOUTER au plan) qui écarte la caméra d'un allié placé entre elle et le corps.
## `cam_dir` = direction horizontale cible → caméra, `ally_dir` = corps → allié (seuls x et z comptent). Si l'angle
## entre les deux est sous `clear_deg`, renvoie la rotation la plus courte qui l'y amène (l'allié passe sur le côté
## ou derrière le corps, toujours dans le cadre) ; sinon 0. `prefer` (signe du lacet déjà appliqué) départage un
## allié pile dans l'axe, pour ne pas basculer d'un côté à l'autre d'une image à la suivante. Pure.
## Exemple : `ally_clear_yaw(Vector3(0, 0, 1), Vector3(4, 0, 2.5), 120.0, 0.0)` → lacet négatif (caméra vers −X).
static func ally_clear_yaw(cam_dir: Vector3, ally_dir: Vector3, clear_deg: float, prefer := 0.0) -> float:
	if Vector2(ally_dir.x, ally_dir.z).length() < 0.01 or Vector2(cam_dir.x, cam_dir.z).length() < 0.0001:
		return 0.0
	var diff := wrapf(atan2(cam_dir.x, cam_dir.z) - atan2(ally_dir.x, ally_dir.z), -PI, PI)
	var clear := deg_to_rad(clampf(clear_deg, 0.0, 180.0))
	if absf(diff) >= clear:
		return 0.0
	var side := signf(diff)
	if absf(diff) < deg_to_rad(5.0) and prefer != 0.0:
		side = signf(prefer)
	elif side == 0.0:
		side = 1.0
	return rad_to_deg(side * clear - diff)


## Avance du raccord vers la caméra de jeu. `s` (0 à 1) avance linéairement de façon à valoir EXACTEMENT 1 quand
## `remaining` (s avant la remise du contrôle) atteint 0 ; il ne commence à bouger que quand `remaining` ≤ `return_s`.
## Un raccourci (arrivée passée, joueur qui bouge) réduit `remaining` : le raccord accélère sans saut. Pure.
## Exemple : `advance_blend(0.0, 0.1, 0.5, 0.5)` → 0,2.
static func advance_blend(s: float, dt: float, remaining: float, return_s: float) -> float:
	if remaining <= 0.0:
		return 1.0
	if remaining > return_s or dt <= 0.0:
		return s
	return clampf(s + (1.0 - s) * minf(dt / remaining, 1.0), 0.0, 1.0)


## Poids du raccord à appliquer pour l'avancement `s` (départ et arrivée en douceur).
static func blend_weight(s: float) -> float:
	return Rules.curve("inout", s)


## Secousse du plan au temps `t` : décalage (x = lacet, y = tangage, en degrés) des événements
## `[{"t", "amount", "decay_s"}]` (amount en degrés au pic), × `scale` (Options > secousse de l'écran). Oscillation
## régulière (sinus) : déterministe, sans hasard. Pure.
static func shake_offset(events: Variant, t: float, scale: float) -> Vector2:
	if not (events is Array) or scale <= 0.0:
		return Vector2.ZERO
	var out := Vector2.ZERO
	for ev: Variant in events:
		if not (ev is Dictionary):
			continue
		var e := ev as Dictionary
		var dt := t - float(e.get("t", 0.0))
		if dt < 0.0:
			continue
		var decay := maxf(float(e.get("decay_s", 0.3)), 0.02)
		if dt > decay * 4.0:
			continue
		var a := float(e.get("amount", 0.0)) * exp(-dt / decay)
		out += Vector2(sin(dt * 71.0) * 0.6 + sin(dt * 43.0) * 0.4, sin(dt * 59.0 + 1.3) * 0.7 + sin(dt * 37.0) * 0.3) * a
	return out * scale
