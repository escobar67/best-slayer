extends "res://src/gameplay/enemies/enemy_base.gd"
## « Pétard » : kamikaze (GDD IA ennemie).
## Fonce vers le héros ; à 2,5 m il s'arrête et allume sa mèche (clignote de plus en plus vite),
## puis explose : dégâts de feu à TOUS (héros et ennemis) dans 3 m.
## Tué avant la mèche : pas d'explosion. Tué pendant la mèche : explosion immédiate.
## Contre : le tuer vite, s'éloigner au dash, ou le repousser au finisher dans un groupe d'ennemis.


var fuse_range := 2.5
var fuse_time := 1.0
var radius := 3.0

var _fuse := 1.0
var _beep_left := 0.0
var _beep_count := 0


const EnemyRules := preload("res://src/gameplay/enemies/enemy_rules.gd")
var blast_knockback := 9.0
var credit_window := 2.0
var _fuse_lit := false


func _setup() -> void:
	fuse_range = float(data.get("fuse_range", 2.5))
	fuse_time = float(data.get("fuse", 1.0))
	radius = float(data.get("radius", 3.0)) * elite_mod("radius_mult")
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
				_beep_count = 0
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
				# Préparation propre (audio.json > enemy_telegraphs.petard = tic de minuterie, sans baisse de musique ;
				# audit 64). La mèche (vocalisation) ne s'allume qu'au premier tic (2026-12-10 : avant, un couinement
				# était rejoué à chaque bip).
				Audio.play_telegraph(enemy_id, global_position, _beep_count == 0)
				_beep_count += 1
			body.scale = Vector3.ONE * _visual_scale * (1.0 + 0.3 * t)
			if phase_time >= _fuse:
				set_phase(Phase.ACTIVE)
				_explode(global_position, false)
				_die(false)
	return Vector3.ZERO


func _on_death(killed_by_hero: bool) -> void:
	if not EnemyRules.petard_explodes_on_death(_fuse_lit, killed_by_hero):
		return
	var at := global_position
	get_tree().physics_frame.connect(_explode.bind(at, true), CONNECT_ONE_SHOT)


func _explode(at: Vector3, killed_during_fuse: bool) -> void:
	if not is_inside_tree():
		return
	var credit := EnemyRules.blast_credit(killer, killed_during_fuse, last_pusher, last_push_at, ai_clock(),
			credit_window) as Node3D
	Audio.play("petard_explosion", at)   # fer-blanc qui éclate (2026-12-10) ; « explosion » reste celle des objets
	blast(at, radius, damage, true, blast_knockback, credit)
	Fx.ring(get_parent(), at, radius, Color(1.0, 0.55, 0.12, 0.95))
	Fx.explosion(get_parent(), at, radius)   # boule de feu en planches animées (audit AAA 2026-12-09, constat 16)
	Feedback.shake_near("petard_explosion", at)   # trauma qui baisse avec la distance (feedback.json > shake_near)


## Mèche allumée : une projection contre le décor ne l'éteint pas (le repousser dans un groupe reste le contre prévu).
func can_wall_stun() -> bool:
	return super.can_wall_stun() and not _fuse_lit


func _on_phase_entered(p: int) -> void:
	super._on_phase_entered(p)
	if p != Phase.DEAD:
		_fuse_lit = p == Phase.WINDUP
