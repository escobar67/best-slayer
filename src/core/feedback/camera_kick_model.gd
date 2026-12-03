extends RefCounted
## Coup de caméra directionnel (« kick ») des coups du héros LOCAL — logique pure (GDD Feedback & juice F2, ADR-0005).
## La caméra part dans le sens du coup vu à l'écran puis revient : montée en `in_s` (sortie douce), retour en `out_s`
## (entrée-sortie douce). Amplitude en mètres (h_offset / v_offset de la Camera3D), multipliée par le réglage joueur
## 0..1 (Options > Secousse de l'écran : 0 % coupe le kick). Horloge injectée (secondes), aucun tirage aléatoire.
## Valeurs : `feedback.json > shake > kick` ({light_m, crit_m, finisher_m, in_s, out_s}).
##   var k := CameraKickModel.new(0.03, 0.12)
##   k.kick(now_s, 0.06, Vector2.RIGHT)
##   camera.h_offset += k.offset(now_s + 0.03, 1.0).x   # → 0,06 (pic)

var in_s := 0.03
var out_s := 0.12
var _start_s := -INF
var _amp := 0.0
var _dir := Vector2.ZERO


func _init(rise_s := 0.03, fall_s := 0.12) -> void:
	in_s = maxf(rise_s, 0.0)
	out_s = maxf(fall_s, 0.001)


## Lance un coup de `amount_m` m dans `dir` (écran : x vers la droite, y vers le haut). Un coup plus faible que ce qui
## reste du coup en cours est ignoré (le plus fort l'emporte, sans cumul).
func kick(now_s: float, amount_m: float, dir: Vector2) -> void:
	if amount_m <= 0.0 or dir.length_squared() < 1e-6:
		return
	if _amp * envelope(now_s - _start_s) > amount_m:
		return
	_start_s = now_s
	_amp = amount_m
	_dir = dir.normalized()


## Enveloppe 0..1 à `t` s du départ : 0 avant, pic à `in_s`, 0 à partir de `in_s + out_s`.
func envelope(t: float) -> float:
	if t < 0.0 or t >= in_s + out_s:
		return 0.0
	if t < in_s:
		return sin(t / in_s * PI * 0.5)
	var u := (t - in_s) / out_s
	return 1.0 - u * u * (3.0 - 2.0 * u)


## Décalage écran (m) à l'instant `now_s` pour un réglage joueur 0..1 ; |décalage| ≤ amplitude du coup.
func offset(now_s: float, setting: float) -> Vector2:
	return _dir * _amp * envelope(now_s - _start_s) * clampf(setting, 0.0, 1.0)


func active(now_s: float) -> bool:
	return envelope(now_s - _start_s) > 0.0


## Sens du coup à l'écran : composante latérale (droite de la caméra) et léger appui vers le bas pour la profondeur
## (un coup droit devant « pèse » au lieu de ne rien montrer). Vecteur nul si le coup est vertical.
##   screen_dir(Vector3(1, 0, 0), Basis.IDENTITY)  # → (1, 0)
static func screen_dir(world_dir: Vector3, cam_basis: Basis) -> Vector2:
	var flat := Vector3(world_dir.x, 0.0, world_dir.z)
	var right := Vector3(cam_basis.x.x, 0.0, cam_basis.x.z)
	var fwd := Vector3(-cam_basis.z.x, 0.0, -cam_basis.z.z)
	if flat.length_squared() < 1e-6 or right.length_squared() < 1e-6 or fwd.length_squared() < 1e-6:
		return Vector2.ZERO
	flat = flat.normalized()
	var v := Vector2(flat.dot(right.normalized()), -0.5 * absf(flat.dot(fwd.normalized())))
	return v.normalized() if v.length_squared() > 1e-6 else Vector2.ZERO
