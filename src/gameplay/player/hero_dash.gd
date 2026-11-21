extends RefCounted
## Dash du héros (GDD Contrôleur du héros, règle 3 et F4) : machine d'états en ticks, sans Timer ni scène.
## Testable seul ; `player.gd` l'avance d'un tick par `_physics_process`.
##
## États et transitions :
## | État     | Entrée                                   | Sortie                                     |
## |----------|------------------------------------------|--------------------------------------------|
## | PRÊT     | recharge à 0 et (au sol ou dash aérien dispo) | → DASH (`try_start`)                  |
## | DASH     | `duration_ticks` ticks, invulnérable      | → RECHARGE (fin des ticks)                 |
## | RECHARGE | démarre AU DÉBUT du dash                  | → PRÊT (recharge à 0)                      |
## Le dash aérien (`air_dashes` par séquence en l'air) est rechargé par `on_floor_contact()`.

const TICKS_PER_SECOND := 60.0

## Valeurs par défaut du GDD ; les vraies valeurs viennent de `configure()` (hero_controller.json + fiche du héros).
var speed := 24.0
var duration_ticks := 9
var cooldown_seconds := 0.7
var cooldown_mult_floor := 0.3
## Plancher absolu en secondes ajouté à la durée du dash (hero_controller.json > dash > cooldown_min_extra_seconds).
var cooldown_min_extra_seconds := 0.25
var air_dashes := 1

var direction := Vector3.FORWARD
var ticks_left := 0
var cooldown_ticks_left := 0
var cooldown_ticks_total := 1
var air_dashes_used := 0


## Lit le bloc `dash` de hero_controller.json ; `hero_cooldown` = recharge propre au héros (secondes).
func configure(dash_cfg: Dictionary, hero_cooldown: float) -> void:
	speed = float(dash_cfg.get("speed", speed))
	duration_ticks = int(dash_cfg.get("duration_ticks", duration_ticks))
	cooldown_mult_floor = float(dash_cfg.get("cooldown_mult_floor", cooldown_mult_floor))
	cooldown_min_extra_seconds = float(dash_cfg.get("cooldown_min_extra_seconds", cooldown_min_extra_seconds))
	air_dashes = int(dash_cfg.get("air_dashes", air_dashes))
	cooldown_seconds = hero_cooldown


func is_dashing() -> bool:
	return ticks_left > 0


## F4 : recharge en ticks = dash_cooldown × max(mult, plancher), jamais sous durée du dash + `cooldown_min_extra_seconds`.
func cooldown_ticks_for(cooldown_mult: float) -> int:
	var ticks := ceili(cooldown_seconds * maxf(cooldown_mult, cooldown_mult_floor) * TICKS_PER_SECOND - 0.0001)
	var min_ticks := duration_ticks + ceili(cooldown_min_extra_seconds * TICKS_PER_SECOND - 0.0001)
	return maxi(1, maxi(ticks, min_ticks))


## Le dash peut-il partir ? (pas pendant un dash, une recharge, un étourdissement ; dash aérien limité)
func can_start(grounded: bool, staggered: bool) -> bool:
	if staggered or is_dashing() or cooldown_ticks_left > 0:
		return false
	return grounded or air_dashes_used < air_dashes


## Démarre le dash si possible. `dir` est aplati et normalisé. La recharge démarre tout de suite (F4).
func try_start(dir: Vector3, grounded: bool, staggered: bool, cooldown_mult: float) -> bool:
	if not can_start(grounded, staggered):
		return false
	var flat := Vector3(dir.x, 0.0, dir.z)
	direction = flat.normalized() if flat.length() > 0.0001 else Vector3.FORWARD
	ticks_left = duration_ticks
	cooldown_ticks_total = cooldown_ticks_for(cooldown_mult)
	cooldown_ticks_left = cooldown_ticks_total
	if not grounded:
		air_dashes_used += 1
	return true


## Avance d'un tick. Renvoie vrai si le dash vient de se terminer à ce tick.
func tick() -> bool:
	if cooldown_ticks_left > 0:
		cooldown_ticks_left -= 1
	if ticks_left > 0:
		ticks_left -= 1
		return ticks_left == 0
	return false


## Atterrissage : le dash aérien est rechargé.
func on_floor_contact() -> void:
	air_dashes_used = 0


## Vitesse imposée pendant le dash (horizontale, sans gravité).
func dash_velocity() -> Vector3:
	return direction * speed


## Distance d'un dash complet (F4 : 9 ticks à 24 m/s = 3,6 m).
func distance() -> float:
	return speed * duration_ticks / TICKS_PER_SECOND


## Ratio de recharge pour l'interface, borné à [0, 1].
func cooldown_ratio() -> float:
	return clampf(float(cooldown_ticks_left) / float(maxi(cooldown_ticks_total, 1)), 0.0, 1.0)


## Réduit la recharge restante (Sablier : secondes).
func reduce_cooldown(seconds: float) -> void:
	cooldown_ticks_left = maxi(cooldown_ticks_left - roundi(seconds * TICKS_PER_SECOND), 0)


## Edge case du GDD : recharge modifiée en cours → restant × nouveau_total / ancien_total.
func rescale_cooldown(cooldown_mult: float) -> void:
	var new_total := cooldown_ticks_for(cooldown_mult)
	if cooldown_ticks_left > 0 and cooldown_ticks_total > 0:
		cooldown_ticks_left = roundi(float(cooldown_ticks_left) * new_total / cooldown_ticks_total)
	cooldown_ticks_total = new_total


## Réapparition : tout est remis à zéro.
func reset() -> void:
	ticks_left = 0
	cooldown_ticks_left = 0
	air_dashes_used = 0
