extends RefCounted
## Silhouettes provisoires des ennemis (bible artistique §3 : « la forme dit le rôle »), construites en primitives
## en attendant les modèles 3D. Les pièces de corps partagent le matériau de l'ennemi (flash, couleur d'Élite) ;
## les pièces d'accent sont en métal sombre. Présentation seulement : aucune collision ajoutée.
##   Rouillard (corps à corps) : voûté, penché en avant, bras-lames, pointes dans le dos.
##   Cracheur (tir) : cuve ronde, bouche cerclée, petites pattes.
##   Bastion (tank) : carré, épaulières, casque, bouclier riveté.
##   Pétard (kamikaze) : petit, rond, cerclé, pattes courtes.

const Toon := preload("res://src/core/toon.gd")


static func decorate(enemy: Node3D, body_mat: BaseMaterial3D) -> void:
	var body := enemy.get_node_or_null("Body") as Node3D
	if body == null:
		return
	var accent := StandardMaterial3D.new()
	accent.albedo_color = Color(0.13, 0.12, 0.14)
	accent.metallic = 0.4
	accent.roughness = 0.6
	Toon.stylize_material(accent, {"outline": 0.02, "rim": 0.25})
	# Les autres pièces existantes (yeux, bouclier, tube, mèche) passent aussi en rendu peint
	for c in body.get_children():
		if c is MeshInstance3D and c.name != "Mesh":
			Toon.stylize(c, {"outline": 0.015 if not c.name.begins_with("Eye") else 0.0, "rim": 0.3})
	match str(enemy.get("enemy_id")):
		"rouillard":
			_rouillard(body, body_mat, accent)
		"cracheur":
			_cracheur(body, body_mat, accent)
		"bastion":
			_bastion(body, body_mat, accent)
		"petard":
			_petard(body, body_mat, accent)


static func _part(parent: Node3D, mesh: Mesh, mat: Material, pos: Vector3, rot_deg := Vector3.ZERO, scale := Vector3.ONE) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat
	mi.position = pos
	mi.rotation_degrees = rot_deg
	mi.scale = scale
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON
	parent.add_child(mi)
	return mi


static func _cone(r: float, h: float) -> CylinderMesh:
	var m := CylinderMesh.new()
	m.top_radius = 0.0
	m.bottom_radius = r
	m.height = h
	m.radial_segments = 8
	return m


static func _box(size: Vector3) -> BoxMesh:
	var m := BoxMesh.new()
	m.size = size
	return m


static func _rouillard(body: Node3D, mat: Material, accent: Material) -> void:
	var torso := body.get_node("Mesh") as Node3D
	torso.rotation_degrees.x = -16.0      # voûté, penché vers l'avant (−Z)
	torso.position.z -= 0.08
	for side in [-1.0, 1.0]:
		var blade := PrismMesh.new()
		blade.size = Vector3(0.12, 0.9, 0.05)
		_part(body, blade, accent, Vector3(0.5 * side, 0.85, -0.45), Vector3(-75, 0, 8 * side))
		_part(body, _box(Vector3(0.18, 0.5, 0.18)), mat, Vector3(0.42 * side, 1.05, -0.2), Vector3(-40, 0, 12 * side))
	for i in 3:
		_part(body, _cone(0.09, 0.32), accent, Vector3(0.0, 1.25 - i * 0.22, 0.38), Vector3(70, 0, 0))


static func _cracheur(body: Node3D, mat: Material, accent: Material) -> void:
	var tank := body.get_node("Mesh") as Node3D
	tank.scale = Vector3(1.3, 0.85, 1.3)
	var ring := TorusMesh.new()
	ring.inner_radius = 0.12
	ring.outer_radius = 0.2
	_part(body, ring, accent, Vector3(0, 0.85, -0.66), Vector3(90, 0, 0))
	for i in 4:
		var a := TAU * i / 4.0 + PI / 4.0
		_part(body, _box(Vector3(0.1, 0.35, 0.1)), accent, Vector3(cos(a) * 0.38, 0.12, sin(a) * 0.38), Vector3(0, 0, 0))
	_part(body, _box(Vector3(0.9, 0.08, 0.9)), accent, Vector3(0, 0.75, 0), Vector3(0, 45, 0))


static func _bastion(body: Node3D, mat: Material, accent: Material) -> void:
	for side in [-1.0, 1.0]:
		_part(body, _box(Vector3(0.45, 0.35, 0.7)), accent, Vector3(0.78 * side, 1.65, 0.0), Vector3(0, 0, -12 * side))
	_part(body, _box(Vector3(0.62, 0.42, 0.6)), mat, Vector3(0, 1.98, -0.05))
	_part(body, _box(Vector3(0.66, 0.1, 0.2)), accent, Vector3(0, 1.98, -0.36))   # visière
	var shield := body.get_node_or_null("Shield") as Node3D
	if shield:
		_part(body, _box(Vector3(1.9, 0.12, 0.22)), accent, shield.position + Vector3(0, 0.78, 0))
		_part(body, _box(Vector3(1.9, 0.12, 0.22)), accent, shield.position + Vector3(0, -0.78, 0))
		for x in [-0.7, 0.0, 0.7]:
			var s := SphereMesh.new()
			s.radius = 0.07
			s.height = 0.14
			_part(body, s, accent, shield.position + Vector3(x, 0.0, -0.12))


static func _petard(body: Node3D, mat: Material, accent: Material) -> void:
	var band := TorusMesh.new()
	band.inner_radius = 0.38
	band.outer_radius = 0.47
	_part(body, band, accent, Vector3(0, 0.45, 0))
	for side in [-1.0, 1.0]:
		_part(body, _box(Vector3(0.12, 0.22, 0.16)), accent, Vector3(0.2 * side, 0.08, 0.0))
