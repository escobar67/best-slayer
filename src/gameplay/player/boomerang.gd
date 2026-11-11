extends Node3D
## Lame boomerang (compétence clic droit). Part tout droit, puis revient vers le lanceur.
## Elle touche à l'aller ET au retour : bien se placer = double dégâts.
## Re-clic droit pendant le vol = rappel immédiat.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const HitRegistry := preload("res://src/gameplay/combat/hit_registry.gd")
const Toon := preload("res://src/core/toon.gd")
const GHOST_SHADER := preload("res://assets/shaders/hero_ghost.gdshader")
const BLADES_SCENE := "res://assets/models/characters/chr_fantassin_lames.glb"
const ENERGY := Color(0.25, 0.95, 0.85)
const VISUAL_SCALE := 1.35
static var _cached_mesh: Mesh

signal caught

var thrower: Node3D
var direction := Vector3.FORWARD
var speed := 22.0
var return_speed := 26.0
var return_damage_mult := 1.0
var max_distance := 13.0
var damage := 12.0
var hit_radius := 1.4
var knockback := 3.0
## Lame de l'ultime : n'est pas rattrapée et ne remplit pas la jauge
var from_ult := false

var _returning := false
var _travelled := 0.0
var _life := 5.0
var _hits: RefCounted = HitRegistry.new()
var _spinner: Node3D
var _blade: MeshInstance3D
var _trail_timer := 0.0


func _ready() -> void:
	# Bible §5 : la lame boomerang EST la croix de lames du dos du Fantassin (métal sombre, fissures turquoise).
	# Lame normale = la vraie croix ; lames de l'ultime = copies en pure énergie turquoise.
	_spinner = Node3D.new()
	add_child(_spinner)
	var blade := MeshInstance3D.new()
	blade.mesh = _blade_mesh()
	var aabb := blade.mesh.get_aabb()
	blade.rotation_degrees.x = -90.0       # à plat, tourne comme un shuriken
	blade.position = Vector3(-aabb.get_center().x, 0.0, aabb.get_center().y) * VISUAL_SCALE
	blade.scale = Vector3.ONE * VISUAL_SCALE
	blade.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF if from_ult else GeometryInstance3D.SHADOW_CASTING_SETTING_ON
	if from_ult:
		blade.material_override = _energy_material(0.95)
	else:
		Toon.stylize(blade, {"outline": 0.01, "rim": 0.5, "rim_tint": 0.4})
		blade.material_overlay = _energy_material(0.35)
	_spinner.add_child(blade)
	_blade = blade
	var light := OmniLight3D.new()
	light.light_color = ENERGY
	light.light_energy = 1.2
	light.omni_range = 3.0
	add_child(light)


func _process(delta: float) -> void:
	# Traînée : copies figées de la lame qui s'éteignent (présentation seulement)
	_trail_timer -= delta
	if _trail_timer > 0.0 or _blade == null or not is_inside_tree():
		return
	_trail_timer = 0.025
	var ghost := MeshInstance3D.new()
	ghost.mesh = _blade.mesh
	var mat := _energy_material(0.55 if not from_ult else 0.4)
	ghost.material_override = mat
	ghost.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	get_parent().add_child(ghost)
	ghost.global_transform = _blade.global_transform
	var tw := ghost.create_tween()
	tw.tween_method(func(a: float) -> void: mat.set_shader_parameter("alpha", a), 0.55, 0.0, 0.18)
	tw.tween_callback(ghost.queue_free)


static func _blade_mesh() -> Mesh:
	if _cached_mesh == null:
		var scene := (load(BLADES_SCENE) as PackedScene).instantiate()
		var mi := scene.find_children("*", "MeshInstance3D", true, false)[0] as MeshInstance3D
		_cached_mesh = mi.mesh
		scene.free()
	return _cached_mesh


static func _energy_material(alpha: float) -> ShaderMaterial:
	var mat := ShaderMaterial.new()
	mat.shader = GHOST_SHADER
	mat.set_shader_parameter("energy", ENERGY)
	mat.set_shader_parameter("alpha", alpha)
	return mat


func recall() -> bool:
	if _returning:
		return false
	_start_return()
	return true


func _start_return() -> void:
	_returning = true
	_hits.reset()  # peut retoucher les mêmes ennemis au retour


func _physics_process(delta: float) -> void:
	_life -= delta
	var prev := global_position
	_spinner.rotation.y += 28.0 * delta
	if not is_instance_valid(thrower) or _life <= 0.0:
		queue_free()
		return
	if not _returning:
		var step := direction * speed * delta
		var query := PhysicsRayQueryParameters3D.create(global_position, global_position + step, 1)
		if not get_world_3d().direct_space_state.intersect_ray(query).is_empty():
			_start_return()
		else:
			global_position += step
			_travelled += step.length()
			if _travelled >= max_distance:
				_start_return()
	else:
		var target := thrower.global_position + Vector3(0.0, 1.1, 0.0)
		var to := target - global_position
		if to.length() < 1.0:
			if not from_ult:
				caught.emit()
			queue_free()
			return
		global_position += to.normalized() * minf(return_speed * delta, to.length())
	_hit_enemies(prev)


func _hit_enemies(prev: Vector3) -> void:
	var world := get_world_3d()
	# La lame renvoie les orbes ennemis qu'elle croise (capsule balayée entre deux ticks)
	for area in HitQuery.sweep(world, prev, global_position, hit_radius, HitQuery.LAYER_PROJECTILE):
		var orb := area.get_parent() as Node3D
		if orb == null or not _hits.try_register(orb):
			continue
		var travel := direction if not _returning else (orb.global_position - thrower.global_position)
		travel.y = 0.0
		orb.call("reflect", travel.normalized())
	var stat := float(thrower.call("stat", "damage_mult")) if thrower.has_method("stat") else 1.0
	for enemy in HitQuery.sweep(world, prev, global_position, hit_radius, HitQuery.LAYER_ENEMY, [thrower]):
		if not _hits.try_register(enemy):
			continue
		var bonus := float(thrower.call("rust_rip", enemy, not from_ult)) if thrower.has_method("rust_rip") else 0.0
		var landed := Combat.hit(enemy, damage * (return_damage_mult if _returning else 1.0) + bonus, global_position, knockback,
				{"source": thrower, "team": "hero", "damage_stat": stat, "tag": "blade_ult" if from_ult else "blade"})
		if landed > 0:
			if thrower.has_method("on_blade_hit"):
				thrower.call("on_blade_hit", from_ult)
			thrower.call("add_shake", 0.15 if not from_ult else 0.05)
