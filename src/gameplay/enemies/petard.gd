extends "res://src/gameplay/enemies/enemy_base.gd"
## « Pétard » : kamikaze (GDD IA ennemie).
## Fonce vers le héros ; à 2,5 m il s'arrête et allume sa mèche (clignote de plus en plus vite),
## puis explose : dégâts de feu à TOUS (héros et ennemis) dans 3 m.
## Tué avant la mèche : pas d'explosion. Tué pendant la mèche : explosion immédiate.
## Contre : le tuer vite, s'éloigner au dash, ou le repousser au finisher dans un groupe d'ennemis.

enum State { CHASE, FUSE }

var fuse_range := 2.5
var fuse_time := 1.0
var radius := 3.0

var state := State.CHASE
var _state_time := 0.0
var _fuse := 1.0
var _beep_left := 0.0


func _setup() -> void:
	fuse_range = float(data.get("fuse_range", 2.5))
	fuse_time = float(data.get("fuse", 1.0))
	radius = float(data.get("radius", 3.0)) * (1.0 if not is_elite else 1.3)


func _think(delta: float) -> Vector3:
	_state_time += delta
	var to_player := player_offset()
	var dist := to_player.length()
	match state:
		State.CHASE:
			if not has_target():
				return Vector3.ZERO
			face(to_player, delta)
			if dist < fuse_range:
				_fuse = prep_time(fuse_time)
				state = State.FUSE
				_state_time = 0.0
				return Vector3.ZERO
			return to_player / maxf(dist, 0.01) * move_speed
		State.FUSE:
			var t := clampf(_state_time / _fuse, 0.0, 1.0)
			# Clignotement qui accélère
			var blink := sin(_state_time * (10.0 + 40.0 * t))
			set_glow(4.0 if blink > 0.0 else 0.5)
			_beep_left -= delta
			if _beep_left <= 0.0:
				_beep_left = lerpf(0.3, 0.08, t)
				Audio.play("fuse_beep", global_position)
			body.scale = Vector3.ONE * _visual_scale * (1.0 + 0.3 * t)
			if _state_time >= _fuse:
				_explode()
				_die(false)
	return Vector3.ZERO


func _on_death(killed_by_hero: bool) -> void:
	if killed_by_hero and state == State.FUSE:
		_explode()


func _explode() -> void:
	Audio.play("explosion", global_position)
	blast(global_position, radius, damage, true, 9.0)
	Fx.ring(get_parent(), global_position, radius, Color(1.0, 0.55, 0.12, 0.95))
	for node in get_tree().get_nodes_in_group("player"):
		if node.has_method("add_shake") and (node as Node3D).global_position.distance_to(global_position) < 12.0:
			node.call("add_shake", 0.4)
