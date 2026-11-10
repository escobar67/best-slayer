extends Node3D
## Mouvements procéduraux des modèles d'ennemis (sans squelette) : dandinement et rebond selon la vitesse,
## penchée vers l'avant, gonflement pendant l'alerte d'attaque (set_glow), petit coup quand l'alerte se relâche,
## bouclier du Tank lu sur le nœud « Shield » caché. Présentation seulement.

## [penchée max (rad), dandinement (rad), fréquence (Hz·2π), rebond (m), gonflement à l'alerte, torsion du coup]
const PROFILES := {
	"rouillard": [0.32, 0.06, 11.0, 0.05, 0.05, 0.9],
	"cracheur": [0.10, 0.12, 9.0, 0.06, 0.10, 0.0],
	"bastion": [0.10, 0.05, 5.5, 0.04, 0.03, 0.0],
	"petard": [0.12, 0.28, 15.0, 0.10, 0.22, 0.0],
}

var enemy: Node3D
var _p: Array = [0.15, 0.08, 9.0, 0.05, 0.08, 0.0]
var _t := 0.0
var _last_glow := 0.0
var _swing := 0.0
var _shield: Node3D


func setup(p_enemy: Node3D, enemy_id: String) -> void:
	enemy = p_enemy
	_p = PROFILES.get(enemy_id, _p)
	_shield = enemy.get_node_or_null("Body/Shield") as Node3D
	_t = float(enemy.get_instance_id() % 997) * 0.37   # désynchronise les ennemis entre eux


func _process(delta: float) -> void:
	if enemy == null or not is_instance_valid(enemy):
		return
	var v: Vector3 = enemy.get("velocity")
	var speed := Vector2(v.x, v.z).length()
	var move := clampf(speed / 5.0, 0.0, 1.0)
	_t += delta * float(_p[2]) * (0.35 + move)
	var glow: float = float(enemy.get("_glow"))
	# coup : l'alerte retombe d'un coup → torsion rapide puis retour
	if _last_glow > 1.5 and glow < 0.2:
		_swing = 1.0
	_last_glow = glow
	_swing = move_toward(_swing, 0.0, delta * 4.0)
	var lean := -float(_p[0]) * move
	if _shield != null:
		lean += -(_shield.position.y - 1.0) * 0.3   # bouclier levé : pousse en avant ; baissé : recule
	rotation.x = lerpf(rotation.x, lean, minf(delta * 8.0, 1.0))
	rotation.z = sin(_t) * float(_p[1]) * (0.3 + move)
	rotation.y = -float(_p[5]) * sin(_swing * PI)
	position.y = absf(sin(_t)) * float(_p[3]) * move
	var swell := 1.0 + float(_p[4]) * clampf(glow / 4.0, 0.0, 1.0)
	scale = Vector3(swell, 1.0 + (swell - 1.0) * 0.6, swell)
