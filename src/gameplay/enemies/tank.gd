extends "res://src/gameplay/enemies/enemy_base.gd"
## « Tank » : tank à bouclier (GDD IA ennemie).
## Avance lentement face au héros ; son bouclier frontal réduit fortement les coups venant de face.
## Il lève le bouclier puis frappe en cône ; après le coup, il est vulnérable 1 s (bouclier baissé).
## Contre : le contourner, frapper pendant sa récupération, la lame boomerang au retour (dans le dos).
## Audit du 2026-12-04, point 25 : son orientation se fige après `turn_lock_fraction` de la préparation, et un cône
## rouge (TelegraphDecal) montre au sol dès le début la zone exacte du coup (portée `slam_reach()`, 2 × slam_half_angle).


var trigger_range := 2.6
var windup_base := 0.8
var slam_range := 2.2
var slam_half_angle := 45.0
var slam_knockback := 14.0
var recover_time := 1.0
var shield_half_angle := 60.0
var shield_reduction := 0.8

var _windup := 0.8
var _shield: MeshInstance3D
## Marge de portée du coup au-delà de slam_range (m, avant échelle) : rayon des héros touchés par le bord du cône
var slam_hit_margin := 0.5
## Fraction de la préparation pendant laquelle le Tank suit encore le héros ; au-delà, l'orientation est figée
var turn_lock_fraction := 0.55
## Cône au sol de la préparation (visuel local, groupe « fx » : jamais répliqué comme nœud ; chez l'invité, il est
## posé par `_on_phase_entered` à la réception de la phase)
var _mark: MeshInstance3D
## Âge du cône (s), compté à l'affichage : chez l'invité, phase_time n'avance pas (ADR-0006)
var _mark_age := 0.0


const EnemyRules := preload("res://src/gameplay/enemies/enemy_rules.gd")
const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
var slam_time := 0.15
var _shield_rest_y := 1.0


func _setup() -> void:
	trigger_range = float(data.get("trigger_range", 2.6)) * _visual_scale
	windup_base = float(data.get("windup", 0.8))
	slam_range = float(data.get("slam_range", 2.2)) * _visual_scale
	slam_half_angle = float(data.get("slam_half_angle", 45.0))
	slam_knockback = float(data.get("slam_knockback", 14.0))
	recover_time = float(data.get("recover", 1.0))
	shield_half_angle = float(data.get("shield_half_angle", 60.0))
	shield_reduction = float(data.get("shield_reduction", 0.8))
	slam_time = float(data.get("slam_time", 0.15))
	slam_hit_margin = float(data.get("slam_hit_margin", 0.5))
	turn_lock_fraction = clampf(float(data.get("turn_lock_fraction", 0.55)), 0.0, 1.0)
	_windup = windup_base
	_shield = get_node_or_null("Body/Shield") as MeshInstance3D
	if _shield:
		_shield_rest_y = _shield.position.y


func _think(delta: float) -> Vector3:
	var to_player := player_offset()
	var dist := to_player.length()
	match ai_phase:
		Phase.MOVE:
			if not has_target():
				return Vector3.ZERO
			face(to_player, delta)
			if dist < trigger_range and is_decision_tick():
				_windup = prep_time(windup_base)
				Audio.play_telegraph(enemy_id, global_position)
				set_phase(Phase.WINDUP)
				return Vector3.ZERO
			return to_player / maxf(dist, 0.01) * move_speed
		Phase.WINDUP:
			if phase_time < _windup * turn_lock_fraction:
				face(to_player, delta * 0.5)
			var t := clampf(phase_time / _windup, 0.0, 1.0)
			set_glow(t * 4.0)
			if _shield:
				_shield.position.y = _shield_rest_y + 0.5 * t
			if phase_time >= _windup:
				set_phase(Phase.ACTIVE)
				_slam()
		Phase.ACTIVE:
			if phase_time >= slam_time:
				set_phase(Phase.RECOVER)
		Phase.RECOVER:
			if phase_time >= recover_time:
				set_phase(Phase.MOVE)
	return Vector3.ZERO


## Portée réelle du coup (m) : celle du cône touché par `HitQuery.wedge` et du cône dessiné au sol.
func slam_reach() -> float:
	return slam_range + slam_hit_margin


## Cône au sol de la préparation en cours, ou null.
func telegraph_mark() -> MeshInstance3D:
	return _mark if is_instance_valid(_mark) else null


## Pose le cône au sol (secteur de rayon `slam_reach()`, ouverture 2 × slam_half_angle, axe −Z local).
func _show_mark() -> void:
	_hide_mark()
	var half := deg_to_rad(slam_half_angle)
	var a0 := -PI * 0.5 - half   # −Z = angle −90° dans le plan xz de BossZones.sector_triangles
	var c := _telegraph_color()
	var mesh := ArrayMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = BossZones.sector_triangles(a0, 2.0 * half, 0.0, slam_reach(), 12)
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_mark = MeshInstance3D.new()
	_mark.mesh = mesh
	_mark.material_override = TelegraphDecal.sector(Color(c.r, c.g, c.b, float(TelegraphDecal.config().get("reference_alpha", 0.3))),
			0.0, slam_reach(), a0, 2.0 * half)
	_mark.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_mark_age = 0.0
	_mark.add_to_group(&"fx")
	_mark.top_level = true
	add_child(_mark)
	_sync_mark()


func _hide_mark() -> void:
	if is_instance_valid(_mark):
		_mark.queue_free()
	_mark = null


## Le cône suit la position et l'orientation du corps (donc se fige avec lui) ; la jauge suit la préparation.
func _sync_mark() -> void:
	if not is_instance_valid(_mark):
		return
	_mark.global_transform = Transform3D(Basis(Vector3.UP, body.global_rotation.y),
			Vector3(global_position.x, global_position.y + BossZones.MARK_HEIGHT, global_position.z))
	var t := 1.0 if ai_phase == Phase.ACTIVE else clampf(_mark_age / maxf(_windup, 0.01), 0.0, 1.0)
	TelegraphDecal.set_progress(_mark.material_override, t)


func _process(delta: float) -> void:
	_mark_age += delta
	_sync_mark()


func _slam() -> void:
	var fwd := forward()
	fwd.y = 0.0
	fwd = fwd.normalized()
	for hero in HitQuery.wedge(get_world_3d(), global_position, fwd, slam_reach(), slam_half_angle, HitQuery.LAYER_HERO, [self]):
		Combat.hit(hero, damage, global_position, slam_knockback, enemy_opts())
	# Plus d'anneau d'impact (1,32 m, plus petit que le coup) : le cône au sol passe en zone active pendant le coup
	Audio.play("hit", global_position)
	Feedback.shake_near("tank_slam", global_position + fwd * slam_range * 0.6)
	on_attack_performed(global_position + fwd * 1.5)




## F4 — Bouclier : un coup de face (angle ≤ 60°), hors zone, est réduit de 80 % ; pas pendant la récupération.
func incoming_multiplier(packet: RefCounted) -> float:
	var fwd := forward()
	var to_source: Vector3 = packet.origin - global_position
	var mult := EnemyRules.shield_multiplier(fwd, to_source, packet.area, ai_phase == Phase.RECOVER,
			shield_half_angle, shield_reduction)
	if mult < 1.0:
		var f := Vector3(fwd.x, 0.0, fwd.z).normalized()
		Fx.ring(get_parent(), global_position + f * 0.9 + Vector3(0, 1.0, 0), 0.5, Color(0.7, 0.8, 1.0, 0.8), 0.15)
		Audio.play("shield_block", global_position)
	return mult


func _on_phase_entered(p: int) -> void:
	super._on_phase_entered(p)
	if p == Phase.WINDUP:
		_show_mark()
	elif p != Phase.ACTIVE:
		_hide_mark()
	if _shield == null:
		return
	if p == Phase.RECOVER:
		_shield.position.y = 0.45  # bouclier baissé : dos et face exposés
	elif p == Phase.MOVE:
		_shield.position.y = _shield_rest_y
