extends Node3D

const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
## Danger au sol télégraphié : cercle d'avertissement, puis soit une explosion unique (burst_damage > 0),
## soit une zone qui brûle pendant `duration` (dps). Touche seulement les héros.

var radius := 1.5
var warn_time := 0.3
var duration := 3.0
var dps := 6.0
var burst_damage := 0.0
var color := Color(1.0, 0.5, 0.1)
var sound := ""
## Type de dégâts (Incendiaire : feu ; Instable : foudre)
var damage_type := "feu"
## Intervalle entre deux brûlures de la zone persistante (dps × intervalle par brûlure)
var tick_interval := 0.5
## Recul de l'explosion unique
var burst_knockback := 8.0

var _t := 0.0
var _mat: StandardMaterial3D
var _disc: MeshInstance3D
var _tick := 0.0


func _ready() -> void:
	add_to_group("hazard")
	_disc = MeshInstance3D.new()
	var cyl := CylinderMesh.new()
	cyl.top_radius = radius
	cyl.bottom_radius = radius
	cyl.height = 0.03
	_disc.mesh = cyl
	_mat = StandardMaterial3D.new()
	_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_mat.albedo_color = Color(color.r, color.g, color.b, 0.25)
	_disc.material_override = _mat
	_disc.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_disc)


func _physics_process(delta: float) -> void:
	_t += delta
	if _t < warn_time:
		_mat.albedo_color.a = 0.2 + 0.3 * (_t / warn_time)
		return
	if burst_damage > 0.0:
		if sound != "":
			Audio.play(sound, global_position)
		_hurt(burst_damage)
		Fx_ring()
		queue_free()
		return
	_mat.albedo_color = Color(color.r, color.g, color.b, 0.65)
	_tick -= delta
	if _tick <= 0.0:
		_tick = tick_interval
		_hurt(dps * tick_interval)
	if _t >= warn_time + duration:
		queue_free()


func _hurt(amount: float) -> void:
	for hero in HitQuery.disc(get_world_3d(), global_position, radius, HitQuery.LAYER_HERO):
		Combat.hit(hero, amount, global_position, 0.0 if burst_damage <= 0.0 else burst_knockback,
				{"type": damage_type, "team": "enemy", "area": true, "soft": burst_damage <= 0.0, "tag": "hazard"})


func Fx_ring() -> void:
	var fx := preload("res://src/core/fx.gd")
	fx.ring(get_parent(), global_position, radius, Color(color.r, color.g, color.b, 0.9))
