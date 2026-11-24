extends CharacterBody3D
## Faux héros pour `capture_pose.gd` : expose les signaux et les données que `hero_animator.gd` attend, rien d'autre.

signal attacked(step: int)
signal special_attack(kind: String)
signal plunge_landed(hits: int)
signal skill_used
signal ultimate_used
signal dashed(direction: Vector3)
signal jumped
signal died
signal respawned
signal health_changed(current: float, maximum: float)

var hero := {}
