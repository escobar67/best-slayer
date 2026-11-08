extends RefCounted
## Calculs purs du contrôleur du héros (GDD Contrôleur, F1 à F7). Aucune dépendance à la scène :
## testables sans lancer le jeu. Les valeurs de réglage viennent du héros (@export) ou des données.

const TICK_SECONDS := 1.0 / 60.0
const SPEED_MULT_MIN := 0.5
const SPEED_MULT_MAX := 2.5
const COYOTE_SECONDS := 0.10


## F1 : direction de déplacement tournée par le lacet de la caméra (entrée x/y, lacet en radians).
static func camera_relative_direction(input: Vector2, yaw: float) -> Vector3:
	return Vector3(input.x, 0.0, input.y).rotated(Vector3.UP, yaw)


## F2 : multiplicateur de vitesse borné.
static func clamp_speed_mult(mult: float) -> float:
	return clampf(mult, SPEED_MULT_MIN, SPEED_MULT_MAX)


## F3 : hauteur d'un saut sur sol plat (v² / 2g).
static func jump_height(jump_velocity: float, gravity_effective: float) -> float:
	return jump_velocity * jump_velocity / (2.0 * gravity_effective)


## F3 : temps en l'air d'un saut sur sol plat (2v / g).
static func air_time(jump_velocity: float, gravity_effective: float) -> float:
	return 2.0 * jump_velocity / gravity_effective


## F4 : durée du dash en secondes à partir d'un nombre de ticks.
static func ticks_to_seconds(ticks: int) -> float:
	return ticks * TICK_SECONDS


## F4 : distance parcourue par un dash.
static func dash_distance(speed: float, duration_seconds: float) -> float:
	return speed * duration_seconds


## F7 : le saut est accepté tant que le héros a quitté le sol depuis moins de COYOTE_SECONDS.
static func coyote_allows_jump(seconds_since_left_floor: float) -> bool:
	return seconds_since_left_floor >= 0.0 and seconds_since_left_floor <= COYOTE_SECONDS
