extends "res://src/gameplay/enemies/enemy_base.gd"
## « Pétard » : kamikaze (GDD IA ennemie).
## Fonce vers le héros ; à 2,5 m il s'arrête et allume sa mèche (clignote de plus en plus vite),
## puis explose : dégâts de feu à TOUS (héros et ennemis) dans 3 m.
## Tué avant la mèche : pas d'explosion. Tué pendant la mèche : explosion immédiate.
## Contre : le tuer vite, s'éloigner au dash, ou le repousser au finisher dans un groupe d'ennemis.

const EnemyRules := preload("res://src/gameplay/enemies/enemy_rules.gd")

var fuse_range := 2.5
var fuse_time := 1.0
var radius := 3.0
var blast_knockback := 9.0
## F5 : fenêtre de crédit au héros qui l'a repoussé
var credit_window := 2.0

var _fuse := 1.0
## Mèche allumée (Préparation en cours) : un Pétard tué maintenant explose
var _fuse_lit := false
var _beep_left := 0.0


func _setup() -> void:
	fuse_range = float(data.get("fuse_range", 2.5))
	fuse_time = float(data.get("fuse", 1.0))
	radius = float(data.get("radius", 3.0)) * (1.0 if not is_elite else 1.3)
	blast_knockback = float(data.get("knockback", 9.0))
	credit_window = float(data.get("credit_window", 2.0))


func _think(delta: float) -> Vector3:
	var to_player := player_offset()
	var dist := to_player.length()
	match ai_phase:
		Phase.MOVE:
			if not has_target():
				return Vector3.ZERO
			face(to_player, delta)
			if dist < fuse_range and is_decision_tick():
				_fuse = prep_time(fuse_time)
				set_phase(Phase.WINDUP)
				return Vector3.ZERO
			return to_player / maxf(dist, 0.01) * move_speed
		Phase.WINDUP:
			var t := clampf(phase_time / _fuse, 0.0, 1.0)
			# Clignotement qui accélère
			var blink := sin(phase_time * (10.0 + 40.0 * t))
			set_glow(4.0 if blink > 0.0 else 0.5)
			_beep_left -= delta
			if _beep_left <= 0.0:
				_beep_left = lerpf(0.3, 0.08, t)
				Audio.play("fuse_beep", global_position)
			body.scale = Vector3.ONE * _visual_scale * (1.0 + 0.3 * t)
			if phase_time >= _fuse:
				set_phase(Phase.ACTIVE)
				_explode(global_position, false)
				_die(false)
	return Vector3.ZERO


func _on_phase_entered(p: int) -> void:
	super._on_phase_entered(p)
	if p != Phase.DEAD:
		_fuse_lit = p == Phase.WINDUP


## Tué pendant sa mèche : il explose au tick suivant (GDD : réaction en chaîne autorisée, une explosion par tick,
## jamais de boucle dans un même tick). Tué avant : rien.
func _on_death(killed_by_hero: bool) -> void:
	if not EnemyRules.petard_explodes_on_death(_fuse_lit, killed_by_hero):
		return
	var at := global_position
	get_tree().physics_frame.connect(_explode.bind(at, true), CONNECT_ONE_SHOT)


## F5 : dégâts pleins dans le rayon, héros ET ennemis ; dégâts aux ennemis crédités au tueur (mèche) ou au pousseur.
func _explode(at: Vector3, killed_during_fuse: bool) -> void:
	if not is_inside_tree():
		return
	var credit := EnemyRules.blast_credit(killer, killed_during_fuse, last_pusher, last_push_at, ai_clock(),
			credit_window) as Node3D
	Audio.play("explosion", at)
	blast(at, radius, damage, true, blast_knockback, credit)
	Fx.ring(get_parent(), at, radius, Color(1.0, 0.55, 0.12, 0.95))
	for node in get_tree().get_nodes_in_group("player"):
		if node.has_method("add_shake") and (node as Node3D).global_position.distance_to(at) < 12.0:
			node.call("add_shake", 0.4)
