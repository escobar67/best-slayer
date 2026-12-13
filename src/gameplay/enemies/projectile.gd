extends Node3D

const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const GameData := preload("res://src/core/game_data.gd")
const ORB_SHADER := preload("res://assets/shaders/fx_enemy_orb.gdshader")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
## Audit 2026-11-13 : une lumière dynamique par orbe coûtait cher quand plusieurs Tireurs tirent ensemble ; seules
## les `projectile_lights_max` premières orbes en portent une (`feedback.json` > `readability`), et les sphères de
## même taille partagent leur maillage.
static var _lights_alive := 0
static var _spheres := {}
## Orbe tiré par un Tireur. Un coup d'épée du joueur le RENVOIE (vitesse x1,8, dégâts x2).

var direction := Vector3.FORWARD
var speed := 11.0
var damage := 10.0
var damage_type := "faille"
var reflect_speed_mult := 1.8
var reflect_damage_mult := 2.0
var lifetime := 4.0
var reflected := false
## Taille (rayon visuel) ; les zones de touche suivent
var size := 0.28
## Coups nécessaires pour renvoyer (orbe géant de la Mère-Crachat : 3)
var hits_to_reflect := 1
## Dégâts du renvoi (0 = dégâts × 2)
var reflect_damage := 0.0
var reflect_target: Node3D
var knockback_on_player := 5.0
var _hits := 0

## Héros crédité d'un renvoi (stat de dégâts, source du coup) : celui qui a renvoyé l'orbe (plan multijoueur E03c) ;
## avant tout renvoi, le héros local (repli des appelants qui ne disent pas qui renvoie).
var _player: Node3D
var _mat: ShaderMaterial
var _light: OmniLight3D
var _reflect_meter: Node3D
var _reflect_pips: Array[MeshInstance3D] = []
var _pip_active: StandardMaterial3D
var _flipbook: Node3D


func _ready() -> void:
	add_to_group("enemy_projectile")
	_player = Feedback.local_hero_near(self)
	var mesh_instance := MeshInstance3D.new()
	mesh_instance.mesh = _sphere(size)
	# Audit AAA 2026-12-09 (constat 12) : sphère d'énergie (cœur blanc, corps vert acide, liseré, fondu près de la
	# caméra) au lieu d'un disque uni ; réglages `feedback.json > enemy_orb`.
	var oc := _orb_cfg()
	_mat = ShaderMaterial.new()
	_mat.shader = ORB_SHADER
	_mat.set_shader_parameter(&"body_color", Color(str(oc.get("body_color", "#52FF2E"))))
	_mat.set_shader_parameter(&"core_color", Color(str(oc.get("core_color", "#EBFFD9"))))
	_mat.set_shader_parameter(&"energy", float(oc.get("energy", 1.4)))
	_mat.set_shader_parameter(&"core_energy", float(oc.get("core_energy", 1.7)))
	_mat.set_shader_parameter(&"core_size", float(oc.get("core_size", 0.18)))
	var nf: Array = oc.get("near_fade_m", [0.8, 1.8])
	_mat.set_shader_parameter(&"near_fade", Vector2(float(nf[0]), float(nf[1])))
	mesh_instance.material_override = _mat
	mesh_instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(mesh_instance)
	# Zone de détection pour les coups du héros (calque 8, trouvée par les requêtes de forme)
	var hurtbox := Area3D.new()
	hurtbox.name = "Hurtbox"
	hurtbox.collision_layer = HitQuery.LAYER_PROJECTILE
	hurtbox.collision_mask = 0
	hurtbox.monitoring = false
	var hb_shape := CollisionShape3D.new()
	var hb_sphere := SphereShape3D.new()
	hb_sphere.radius = size + 0.25
	hb_shape.shape = hb_sphere
	hurtbox.add_child(hb_shape)
	add_child(hurtbox)
	if _lights_alive < _lights_max():
		_light = OmniLight3D.new()
		_light.light_color = Color(str(oc.get("body_color", "#52FF2E")))
		_light.light_energy = 1.5
		_light.omni_range = 3.0 * maxf(size / 0.28, 1.0)
		add_child(_light)
		_lights_alive += 1
		_light.tree_exited.connect(func() -> void: _lights_alive = maxi(_lights_alive - 1, 0), CONNECT_ONE_SHOT)
	if hits_to_reflect > 1:
		_make_reflect_meter()
	# Cœur bouillonnant en boucle et traînée de volutes en planches animées (audit AAA 2026-12-09, constat 16)
	_flipbook = FxFlipbooks.attach_orb(self, size, Color(str(oc.get("body_color", "#52FF2E"))))


## `feedback.json > enemy_orb` (couleurs et énergie de l'orbe, couleur une fois renvoyé, fondu près de la caméra).
static func _orb_cfg() -> Dictionary:
	var c: Variant = GameData.get_domain("feedback").get("enemy_orb", {})
	return c if c is Dictionary else {}


static func _lights_max() -> int:
	return int((GameData.get_domain("feedback").get("readability", {}) as Dictionary).get("projectile_lights_max", 8))


static func _sphere(radius: float) -> SphereMesh:
	var key := snappedf(radius, 0.01)
	if not _spheres.has(key):
		var sphere := SphereMesh.new()
		sphere.radius = radius
		sphere.height = radius * 2.0
		_spheres[key] = sphere
	return _spheres[key]


func _physics_process(delta: float) -> void:
	lifetime -= delta
	if lifetime <= 0.0:
		queue_free()
		return
	var from := global_position
	var to := from + direction * speed * delta
	var query := PhysicsRayQueryParameters3D.create(from, to, 1)
	if not get_world_3d().direct_space_state.intersect_ray(query).is_empty():
		_pop()
		return
	global_position = to
	if is_instance_valid(_reflect_meter) and _reflect_meter.visible:
		var camera := get_viewport().get_camera_3d()
		if camera:
			_reflect_meter.global_basis = camera.global_basis.orthonormalized()
	if reflected:
		_check_enemies(from, to)
	else:
		_check_player(from, to)


func _check_player(from: Vector3, to: Vector3) -> void:
	# Capsule balayée : un dash bien placé traverse l'orbe (Combat ignore le héros invulnérable)
	for hero in HitQuery.sweep(get_world_3d(), from, to, size + 0.1, HitQuery.LAYER_HERO):
		if Combat.hit(hero, damage, global_position, knockback_on_player,
				{"type": damage_type, "team": "enemy", "tag": "projectile"}) > 0:
			_pop()
			return


func _check_enemies(from: Vector3, to: Vector3) -> void:
	var stat := 1.0
	var tag := "giant_reflect" if hits_to_reflect > 1 else "reflect"
	if reflect_damage <= 0.0 and is_instance_valid(_player) and _player.has_method("stat"):
		stat = float(_player.call("stat", "damage_mult"))
	for enemy in HitQuery.sweep(get_world_3d(), from, to, size + 0.2, HitQuery.LAYER_ENEMY):
		if Combat.hit(enemy, damage, global_position, 6.0,
				{"type": damage_type, "team": "hero", "tag": tag, "damage_stat": stat, "source": _player}) > 0:
			_pop()
			return


## Renvoi par un coup de héros. `by` = le héros qui renvoie : il est crédité des dégâts du renvoi (sa stat de dégâts,
## source du coup) ; null = garder le héros déjà retenu.
func reflect(new_direction: Vector3, by: Node3D = null) -> void:
	if reflected:
		return
	if is_instance_valid(by):
		_player = by
	_hits += 1
	if _hits < hits_to_reflect:
		if _hits <= _reflect_pips.size():
			_reflect_pips[_hits - 1].material_override = _pip_active
		# Pas encore : l'orbe tremble et ralentit un peu
		speed *= 0.85
		scale = Vector3.ONE * (1.0 + 0.15 * _hits)
		Audio.play("shield_block", global_position)
		return
	Audio.play("reflect", global_position)
	reflected = true
	if is_instance_valid(_reflect_meter):
		_reflect_meter.hide()
	remove_from_group("enemy_projectile")
	direction = new_direction.normalized()
	if is_instance_valid(reflect_target):
		var to_target := reflect_target.global_position - global_position
		to_target.y = 0.0
		if not to_target.is_zero_approx():
			direction = to_target.normalized()
	speed *= reflect_speed_mult
	damage = reflect_damage if reflect_damage > 0.0 else damage * reflect_damage_mult
	lifetime = 3.0
	var reflected_color := Color(str(_orb_cfg().get("reflected_color", "#FFD94D")))
	_mat.set_shader_parameter(&"body_color", reflected_color)
	if _light != null:
		_light.light_color = reflected_color
	FxFlipbooks.tint_orb(_flipbook, reflected_color)


func _make_reflect_meter() -> void:
	_reflect_meter = Node3D.new()
	_reflect_meter.position.y = size + 0.24
	add_child(_reflect_meter)
	var pip_mesh := SphereMesh.new()
	pip_mesh.radius = 0.08
	pip_mesh.height = 0.16
	var inactive := StandardMaterial3D.new()
	inactive.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	inactive.albedo_color = Color(0.43, 0.52, 0.46)
	_pip_active = inactive.duplicate()
	_pip_active.albedo_color = Color(1.0, 0.85, 0.3)
	for i in hits_to_reflect:
		var pip := MeshInstance3D.new()
		pip.mesh = pip_mesh
		pip.position.x = (float(i) - float(hits_to_reflect - 1) * 0.5) * 0.25
		pip.material_override = inactive
		pip.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		_reflect_meter.add_child(pip)
		_reflect_pips.append(pip)


## Projectile arrêté par un obstacle du héros (murs du Bastion relevé de Brèche) : il éclate sans toucher.
func block() -> void:
	if reflected:
		return
	_pop()


func _pop() -> void:
	set_physics_process(false)
	remove_from_group("enemy_projectile")
	var tween := create_tween()
	tween.tween_property(self, "scale", Vector3.ONE * 1.8, 0.06)
	tween.tween_property(self, "scale", Vector3.ONE * 0.01, 0.1)
	tween.tween_callback(queue_free)
