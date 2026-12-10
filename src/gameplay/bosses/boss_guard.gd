extends RefCounted
## Garde d'un boss « fermé » (logique pure, testée) : l'Astrarique fermée encaisse une part réduite des dégâts au lieu
## d'être intouchable. Demande de Juan David du 2026-12-10 : « je n'avais même pas remarqué qu'elle était fermée » ;
## fermée, elle prend des dégâts réduits, et l'état fermé se voit sur la barre de vie du HUD et sur le boss.
## Réglages : `bosses.json > <boss> > guard` (`closed_damage_mult`, `shell_*`, `bar_*`).
##
## Exemple :
##   var closed := BossGuard.is_closed(boss.state)
##   mult *= BossGuard.damage_mult(closed, boss.boss.get("guard", {}))

## États de `boss_base.gd > State` où la garde est levée (le boss est « ouvert ») : récupération et Étourdi.
const OPEN_STATES: Array[int] = [4, 6]   # State.RECOVER, State.STUNNED
## Part des dégâts encaissée fermée quand les données n'en donnent pas.
const DEFAULT_CLOSED_MULT := 0.1


## Vrai si le boss est fermé dans l'état `state` (`boss_base.gd > State`). Exemple : `is_closed(State.RECOVER)` → faux.
static func is_closed(state: int) -> bool:
	return not OPEN_STATES.has(state)


## Multiplicateur des dégâts reçus : `closed_damage_mult` (borné à 0..1) fermé, 1 ouvert.
## Exemple : `damage_mult(true, {"closed_damage_mult": 0.1})` → 0,1.
static func damage_mult(closed: bool, guard_cfg: Dictionary) -> float:
	if not closed:
		return 1.0
	return clampf(float(guard_cfg.get("closed_damage_mult", DEFAULT_CLOSED_MULT)), 0.0, 1.0)


## Rapproche `current` (0..1, opacité de la coque) de `target` en `fade_s` secondes pour un trajet complet.
## Exemple : `approach(0.0, 1.0, 0.1, 0.2)` → 0,5.
static func approach(current: float, target: float, delta: float, fade_s: float) -> float:
	if fade_s <= 0.0:
		return target
	return move_toward(current, target, delta / fade_s)
