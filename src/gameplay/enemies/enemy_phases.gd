extends RefCounted
## Squelette commun des ennemis (GDD IA ennemie, « States and Transitions ») : logique pure.
## Apparition → Déplacement → Préparation → Active → Récupération → Déplacement…,
## avec Étourdi et Mort possibles depuis toute phase vivante.
## Chaque type d'ennemi ne choisit que QUAND passer d'une phase à l'autre ; la table ci-dessous dit ce qui est permis.

enum Phase { SPAWN, MOVE, WINDUP, ACTIVE, RECOVER, STUNNED, DEAD }

## Table de transitions explicite (état → états de sortie permis).
## WINDUP → RECOVER : interruption (R7) ou plus de cible ; ACTIVE → DEAD : le Pétard explose et meurt.
## STUNNED → STUNNED : un nouvel étourdissement prolonge le premier.
const TRANSITIONS := {
	Phase.SPAWN: [Phase.MOVE, Phase.STUNNED, Phase.DEAD],
	Phase.MOVE: [Phase.WINDUP, Phase.STUNNED, Phase.DEAD],
	Phase.WINDUP: [Phase.ACTIVE, Phase.RECOVER, Phase.STUNNED, Phase.DEAD],
	Phase.ACTIVE: [Phase.RECOVER, Phase.STUNNED, Phase.DEAD],
	Phase.RECOVER: [Phase.MOVE, Phase.STUNNED, Phase.DEAD],
	Phase.STUNNED: [Phase.MOVE, Phase.STUNNED, Phase.DEAD],
	Phase.DEAD: [],
}


## Vrai si la transition `from` → `to` figure dans la table.
static func can_transition(from: int, to: int) -> bool:
	return (TRANSITIONS.get(from, []) as Array).has(to)


## Une phase où l'ennemi peut attaquer ou se déplacer de lui-même (ni Apparition, ni Étourdi, ni Mort).
static func is_acting(phase: int) -> bool:
	return phase == Phase.MOVE or phase == Phase.WINDUP or phase == Phase.ACTIVE or phase == Phase.RECOVER


## Nom lisible (journal, réseau, débogage).
static func name_of(phase: int) -> String:
	return Phase.keys()[phase] if phase >= 0 and phase < Phase.size() else "?"


## Vrai si ce tick de vie est un tick de décision (R11 : tous les `interval` ticks). Les ennemis apparaissent à des ticks
## différents : compter depuis l'apparition les répartit d'eux-mêmes, de façon déterministe.
static func is_decision_tick(ticks_alive: int, interval: int) -> bool:
	return interval <= 1 or ticks_alive % interval == 0
