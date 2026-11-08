extends Node3D
## Lame boomerang (compétence clic droit). Part tout droit, puis revient vers le lanceur.
## Elle touche à l'aller ET au retour : bien se placer = double dégâts.
## Re-clic droit pendant le vol = rappel immédiat.

signal caught

var thrower: Node3D
var direction := Vector3.FORWARD
var speed := 22.0
var return_speed := 26.0
var max_distance := 13.0
var damage := 12.0
var hit_radius := 1.4
var knockback := 3.0
## Lame de l'ultime : n'est pas rattrapée et ne remplit pas la jauge
var from_ult := false

var _returning := false
var _travelled := 0.0
var _life := 5.0
var _hit_ids := {}
var _spinner: Node3D


func _ready() -> void:
	_spinner = Node3D.new()
	add_child(_spinner)
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(1.0, 0.6, 0.15)
	for i in 2:
		var blade := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = Vector3(1.1, 0.06, 0.22)
		blade.mesh = box
		blade.material_override = mat
		blade.rotation.y = i * PI * 0.5
		_spinner.add_child(blade)
	var light := OmniLight3D.new()
	light.light_color = mat.albedo_color
	light.light_energy = 1.2
	light.omni_range = 3.0
	add_child(light)


func recall() -> void:
	if not _returning:
		_start_return()


func _start_return() -> void:
	_returning = true
	_hit_ids.clear()  # peut retoucher les mêmes ennemis au retour


func _physics_process(delta: float) -> void:
	_life -= delta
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
	_hit_enemies()


func _hit_enemies() -> void:
	# La lame renvoie les orbes ennemis qu'elle croise
	for node in get_tree().get_nodes_in_group("enemy_projectile"):
		var orb := node as Node3D
		if orb.global_position.distance_to(global_position) < hit_radius + float(orb.get("size")) \
				and not _hit_ids.has(orb.get_instance_id()):
			_hit_ids[orb.get_instance_id()] = true
			var travel := direction if not _returning else (orb.global_position - thrower.global_position)
			travel.y = 0.0
			orb.call("reflect", travel.normalized())
	for node in get_tree().get_nodes_in_group("enemy"):
		var enemy := node as Node3D
		var id := enemy.get_instance_id()
		if _hit_ids.has(id):
			continue
		var center := enemy.global_position + Vector3(0.0, 0.8, 0.0)
		if center.distance_to(global_position) < hit_radius:
			_hit_ids[id] = true
			var bonus := float(thrower.call("rust_rip", enemy, not from_ult)) if thrower.has_method("rust_rip") else 0.0
			enemy.call("take_hit", damage + bonus, global_position, knockback)
			if thrower.has_method("on_blade_hit"):
				thrower.call("on_blade_hit", from_ult)
			thrower.call("add_shake", 0.15 if not from_ult else 0.05)
