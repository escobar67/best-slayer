extends SceneTree
## Génère les maquettes GLB du roster à partir des planches de concept.

var palette: Dictionary

func _initialize() -> void:
	for id in ["breche", "severe", "demain_9"]:
		var model := _hero(id)
		root.add_child(model)
		_add_reference_clips(model)
		var error := _write_glb(model, "res://assets/models/characters/chr_%s_prototype.glb" % id)
		if error == OK:
			error = _export_equipment(model, id)
		model.free()
		if error != OK:
			push_error("Export GLB : %s (%d)" % [id, error])
			quit(error)
			return
		print("GLB exporté : ", id)
	quit()


func _write_glb(model: Node3D, path: String) -> Error:
	var document := GLTFDocument.new()
	var state := GLTFState.new()
	var error := document.append_from_scene(model, state)
	return document.write_to_filesystem(state, path) if error == OK else error


func _export_equipment(model: Node3D, id: String) -> Error:
	var equipment := Node3D.new()
	equipment.name = "Equipment"
	root.add_child(equipment)
	var file_name: String
	match id:
		"breche":
			file_name = "remparts_breche"
			for label in ["RempartL", "RempartR"]:
				var wall := model.get_node(label).duplicate() as Node3D
				wall.position.y = 0.63
				wall.position.z = 0.0
				_attach_equipment(equipment, wall)
		"severe":
			file_name = "croissant_severe"
			var crescent := model.get_node("Croissant").duplicate() as Node3D
			crescent.position = Vector3(0, 0.35, 0)
			_attach_equipment(equipment, crescent)
		"demain_9":
			file_name = "sneakers_demain_9"
			for side in ["LegL", "LegR"]:
				var leg := model.get_node(side)
				for shoe_part in leg.get_children():
					var label := str(shoe_part.name)
					if label not in ["Foot", "Sole", "HeelCore"] and not label.begins_with("Lace"):
						continue
					var detail := shoe_part.duplicate() as Node3D
					detail.position += Vector3(leg.position.x, 0.99, 0)
					_attach_equipment(equipment, detail)
		_:
			equipment.free()
			return ERR_INVALID_PARAMETER
	var error := _write_glb(equipment, "res://assets/models/weapons/wpn_%s_prototype.glb" % file_name)
	equipment.free()
	return error


func _attach_equipment(parent: Node3D, part: Node3D) -> void:
	parent.add_child(part, true)
	part.owner = parent
	for node in part.find_children("*", "Node3D", true, false):
		node.owner = parent


func _add_reference_clips(model: Node3D) -> void:
	var player := AnimationPlayer.new()
	player.name = "ReferenceClips"
	model.add_child(player)
	player.owner = model
	var library := AnimationLibrary.new()
	for pose in ["A_pose", "T_pose"]:
		var clip := Animation.new()
		clip.length = 0.25
		var angle := PI * 0.5 if pose == "T_pose" else deg_to_rad(50.0)
		for i in 2:
			var track := clip.add_track(Animation.TYPE_ROTATION_3D)
			clip.track_set_path(track, NodePath("Torso/ArmL" if i == 0 else "Torso/ArmR"))
			var q := Quaternion(Vector3.FORWARD, angle if i == 0 else -angle)
			clip.rotation_track_insert_key(track, 0.0, q)
			clip.rotation_track_insert_key(track, 0.25, q)
		library.add_animation(pose, clip)
	player.add_animation_library("", library)


func _hero(id: String) -> Node3D:
	var breche := id == "breche"
	var severe := id == "severe"
	var suit := Color("#203c50") if breche else (Color("#591d2c") if severe else Color("#25232d"))
	var accent := Color("#d0ba95") if breche else (Color("#9c3442") if severe else Color("#b8c54e"))
	var skin := Color("#946b52") if breche else (Color("#8d6154") if severe else Color("#c39673"))
	palette = {
		"suit": _material(suit), "accent": _material(accent), "ivory": _material(Color("#ddd0b3")),
		"skin": _material(skin), "dark": _material(Color("#252532")),
		"metal": _material(Color("#796045"), 0.45),
		"power": _material(Color("#a055ef") if not severe else Color("#ff562d"), 0.0, true),
		"film": _material(Color("#666ea9"), 0.35),
		"seam": _material(suit.lightened(0.17)),
		"trim": _material(accent.darkened(0.28)),
		"silver": _material(Color("#8d9ca9"), 0.3),
	}
	if not breche and not severe:
		var film: StandardMaterial3D = palette["film"]
		film.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		film.albedo_color = Color(0.44, 0.46, 0.67, 0.65)
	var model := _pivot(null, "HeroModel", Vector3.ZERO)
	var shoulder := 0.37 if breche else (0.26 if severe else 0.23)
	var hip := 0.23 if breche else 0.16
	var height := 1.84 if breche else 1.95
	var torso := _pivot(model, "Torso", Vector3(0, 1.02, 0))
	_ellipsoid(torso, "Jacket", Vector3(0, 0.30, 0), Vector3(shoulder, 0.36, 0.22 if breche else 0.16), "suit")
	_block(torso, "Belt", Vector3(0, 0.05, 0), Vector3(hip * 2.1, 0.11, 0.33), "metal")
	_block(torso, "Buckle", Vector3(0, 0.05, -0.18), Vector3(0.11, 0.08, 0.04), "ivory")
	if breche or severe:
		_ellipsoid(torso, "CeramicCollar", Vector3(0, 0.53, 0.01), Vector3(shoulder * 0.64, 0.077, 0.17), "ivory")
		var plate := PackedVector2Array([Vector2(-0.91, 0.11), Vector2(-0.75, 0.43),
			Vector2(-0.43, 0.50), Vector2(0.34, 0.48), Vector2(0.86, 0.33),
			Vector2(0.78, 0.04), Vector2(0.30, -0.07), Vector2(-0.51, -0.06)])
		var breast := _plate(torso, "Breastplate", plate, Vector3(0, 0.21, -0.19), 0.08, "ivory")
		breast.scale = Vector3(shoulder, 0.59 if breche else 0.44, 1)
		for sign in [-1.0, 1.0]:
			_ellipsoid(torso, "Pauldron", Vector3(sign * shoulder * 0.9, 0.46, 0.015), Vector3(0.16, 0.095, 0.147),
					"ivory" if breche else "accent")
	else:
		_plate(torso, "ChartreusePanel", PackedVector2Array([Vector2(-0.14, -0.20), Vector2(0.04, -0.17),
				Vector2(0.15, 0.19), Vector2(0.06, 0.25), Vector2(-0.03, 0.11)]),
				Vector3(0, 0.31, -0.16), 0.035, "accent")
		_ellipsoid(torso, "FlightCollar", Vector3(0, 0.57, 0.02), Vector3(0.135, 0.063, 0.139), "accent")
	var head := _pivot(torso, "Head", Vector3(0, height - 1.02 - 0.13, 0))
	_ellipsoid(head, "Face", Vector3.ZERO, Vector3(0.128, 0.165, 0.115), "skin")
	_ellipsoid(head, "Nose", Vector3(0, -0.016, -0.108), Vector3(0.033, 0.034, 0.042), "skin")
	for sign_value in [-1.0, 1.0]:
		var sign: float = sign_value
		_ellipsoid(head, "Eye", Vector3(sign * 0.046, 0.028, -0.112), Vector3(0.022, 0.012, 0.008), "dark")
		var brow := _block(head, "Brow", Vector3(sign * 0.046, 0.048, -0.113), Vector3(0.042, 0.013, 0.015), "dark")
		brow.rotation.z = sign * 0.15
	_ellipsoid(head, "Chin", Vector3(0.0, -0.087, -0.027), Vector3(0.096, 0.065, 0.079), "skin")
	_block(head, "Mouth", Vector3(0, -0.061, -0.104), Vector3(0.063, 0.009, 0.013), "dark")
	if not severe:
		_ellipsoid(head, "Hair", Vector3(0, 0.085, 0.035), Vector3(0.137, 0.105, 0.125), "ivory" if breche else "dark")
		if not breche:
			for lock in 4:
				var fringe := _ellipsoid(head, "SweptFringe", Vector3(-0.075 + lock * 0.038, 0.10 + lock * 0.006, -0.087),
						Vector3(0.071, 0.028, 0.072), "dark")
				fringe.rotation.z = 0.48

	for i in 2:
		var sign := -1.0 if i == 0 else 1.0
		var side := "L" if i == 0 else "R"
		var arm := _pivot(torso, "Arm" + side, Vector3(sign * shoulder, 0.48, 0))
		_ellipsoid(arm, "Upper", Vector3(0, -0.12, 0), Vector3(0.11 if breche else 0.082, 0.17, 0.095), "accent" if breche or i == 0 else "suit")
		_ellipsoid(arm, "Forearm", Vector3(0, -0.33, 0), Vector3(0.075, 0.15, 0.08), "suit" if not severe else "skin")
		_ellipsoid(arm, "Hand", Vector3(0, -0.48, 0), Vector3(0.062, 0.087, 0.061), "skin" if breche or severe else "dark")
		_ellipsoid(arm, "Cuff", Vector3(0, -0.426, 0), Vector3(0.078, 0.04, 0.086), "metal" if breche or severe else "accent")
		var leg := _pivot(model, "Leg" + side, Vector3(sign * hip, 0.99, 0))
		_ellipsoid(leg, "Thigh", Vector3(0, -0.22, 0), Vector3(0.13 if breche else 0.102, 0.27, 0.12), "suit")
		_ellipsoid(leg, "Shin", Vector3(0, -0.63, 0), Vector3(0.104 if breche else 0.082, 0.21, 0.09), "ivory" if breche or severe else "dark")
		_ellipsoid(leg, "Foot", Vector3(0, -0.89, -0.065), Vector3(0.112 if breche else 0.092, 0.088, 0.16), "ivory" if breche else "dark")
		_ellipsoid(leg, "Knee", Vector3(0, -0.45, -0.062), Vector3(0.09, 0.095, 0.07), "ivory" if breche or severe else "trim")
		if not breche and not severe:
			_ellipsoid(leg, "Sole", Vector3(0, -0.949, -0.078), Vector3(0.103, 0.037, 0.179), "ivory")
			_block(leg, "HeelCore", Vector3(0, -0.935, 0.10), Vector3(0.105, 0.024, 0.016), "power")
			_plate(leg, "ShinFin", PackedVector2Array([Vector2(-0.032, -0.17), Vector2(0.045, -0.10),
					Vector2(0.083, 0.16), Vector2(-0.041, 0.075)]),
					Vector3(sign * 0.05, -0.67, -0.062), 0.039, "film")
			for row in 3:
				_block(leg, "Lace", Vector3(0, -0.844, -0.12 + row * 0.032), Vector3(0.10, 0.012, 0.014), "accent")
	if breche:
		_rempart(model, "RempartL", -1.0)
		_rempart(model, "RempartR", 1.0)
	elif severe:
		for i in 5:
			var fold := _plate(torso, "Mantle", PackedVector2Array([Vector2(-0.11, 0.42), Vector2(0.14, 0.48),
					Vector2(0.10, -0.16), Vector2(0.27, -0.84), Vector2(-0.08, -0.78), Vector2(-0.19, -0.26)]),
					Vector3(-0.18 + i * 0.085, 0.0, 0.20 + sin(i * 2.0) * 0.045), 0.042,
					"accent" if i % 2 == 0 else "suit")
			fold.rotation.z = -0.09 - float(i) * 0.026
		var sash := _plate(torso, "OxbloodDrape", PackedVector2Array([Vector2(-0.26, 0.47), Vector2(-0.13, 0.51),
				Vector2(0.15, 0.13), Vector2(0.18, -0.37), Vector2(0.04, -0.35), Vector2(-0.06, 0.15)]),
				Vector3(0, 0, -0.24), 0.028, "accent")
		sash.rotation.z = -0.14
		for i in 2:
			var horn := _block(torso, "ObsidianSpire", Vector3(-0.28 - i * 0.13, 0.71 + i * 0.10, 0.05), Vector3(0.052, 0.41, 0.06), "dark")
			horn.rotation.z = 0.34 + i * 0.19
		var crescent := _pivot(model, "Croissant", Vector3(0.57, 1.18, -0.22))
		for i in 3:
			var angle := TAU * i / 3.0
			var at := Vector3(cos(angle) * 0.27, sin(angle) * 0.27, 0)
			var shard := _plate(crescent, "Fragment", PackedVector2Array([Vector2(-0.15, -0.05), Vector2(-0.085, 0.077),
					Vector2(0.045, 0.102), Vector2(0.16, 0.01), Vector2(0.03, 0.035), Vector2(-0.06, -0.008)]),
					at, 0.085, "dark")
			shard.rotation.z = angle + PI * 0.5
			_block(shard, "Braise", Vector3(0.02, 0.060, -0.047), Vector3(0.13, 0.011, 0.012), "power").rotation.z = -0.15
	else:
		var rain := _plate(torso, "IridescentFlap", PackedVector2Array([Vector2(-0.11, 0.17), Vector2(0.11, 0.15),
				Vector2(0.06, -0.09), Vector2(-0.06, -0.49), Vector2(-0.22, -0.30)]),
				Vector3(-0.23, -0.15, 0.19), 0.025, "film")
		rain.rotation.z = -0.45
		rain.rotation.x = -0.22
	return model


func _rempart(model: Node3D, label: String, sign: float) -> void:
	var arch := _pivot(model, label, Vector3(sign * 0.69, 1.31, 0.18))
	for i in 8:
		var a := lerpf(-1.31, 1.31, float(i) / 8.0) + 0.012
		var b := lerpf(-1.31, 1.31, float(i + 1) / 8.0) - 0.012
		var profile := PackedVector2Array()
		for point in [Vector2(a, 0.44), Vector2(b, 0.44), Vector2(b, 0.24), Vector2(a, 0.24)]:
			profile.append(Vector2(sign * (cos(point.x) * point.y - 0.12), sin(point.x) * 0.58))
		_plate(arch, "IvoryVoussoir", profile, Vector3.ZERO, 0.18, "ivory")
		_plate(arch, "PetrolEdge", profile, Vector3(0, 0, 0.067), 0.048, "suit")
	var gem := PackedVector2Array([Vector2(-0.043, 0.105), Vector2(0.043, 0.105), Vector2(0.075, 0.058),
			Vector2(0.075, -0.058), Vector2(0.043, -0.105), Vector2(-0.043, -0.105),
			Vector2(-0.075, -0.058), Vector2(-0.075, 0.058)])
	for side in [-1.0, 1.0]:
		var bezel := _plate(arch, "ImperialBezel", gem, Vector3(sign * 0.23, 0, side * 0.102), 0.053, "metal")
		bezel.scale = Vector3(1.27, 1.25, 1)
		_plate(arch, "Gem", gem, Vector3(sign * 0.23, 0, side * 0.134), 0.043, "power")


func _material(color: Color, metal := 0.0, emit := false) -> StandardMaterial3D:
	var material := StandardMaterial3D.new()
	material.albedo_color = color
	material.metallic = metal
	material.roughness = 0.7
	if emit:
		material.emission_enabled = true
		material.emission = color
		material.emission_energy_multiplier = 0.74
	return material


func _pivot(parent: Node3D, label: String, at: Vector3) -> Node3D:
	var node := Node3D.new()
	node.name = label
	node.position = at
	if parent:
		parent.add_child(node, true)
		node.owner = parent if parent.owner == null else parent.owner
	return node


func _block(parent: Node3D, label: String, at: Vector3, size: Vector3, material: String) -> MeshInstance3D:
	var mesh := BoxMesh.new()
	mesh.size = size
	return _part(parent, label, at, mesh, material)


func _plate(parent: Node3D, label: String, profile: PackedVector2Array, at: Vector3,
		thickness: float, material: String) -> MeshInstance3D:
	var surface := SurfaceTool.new()
	surface.begin(Mesh.PRIMITIVE_TRIANGLES)
	var triangles := Geometry2D.triangulate_polygon(profile)
	var depth := thickness * 0.5
	for i in range(0, triangles.size(), 3):
		for j in [2, 1, 0]:
			var p := profile[triangles[i + j]]
			surface.add_vertex(Vector3(p.x, p.y, -depth))
		for j in [0, 1, 2]:
			var p := profile[triangles[i + j]]
			surface.add_vertex(Vector3(p.x, p.y, depth))
	for i in profile.size():
		var a := profile[i]
		var b := profile[(i + 1) % profile.size()]
		for v in [Vector3(a.x, a.y, -depth), Vector3(b.x, b.y, -depth), Vector3(b.x, b.y, depth),
				Vector3(a.x, a.y, -depth), Vector3(b.x, b.y, depth), Vector3(a.x, a.y, depth)]:
			surface.add_vertex(v)
	surface.generate_normals()
	var mat: StandardMaterial3D = palette[material]
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	surface.set_material(mat)
	return _part(parent, label, at, surface.commit(), material)


func _ellipsoid(parent: Node3D, label: String, at: Vector3, radius: Vector3, material: String) -> MeshInstance3D:
	var mesh := SphereMesh.new()
	mesh.radius = 1.0
	mesh.height = 2.0
	mesh.radial_segments = 12
	mesh.rings = 6
	var part := _part(parent, label, at, mesh, material)
	part.scale = radius
	return part


func _part(parent: Node3D, label: String, at: Vector3, mesh: Mesh, material: String) -> MeshInstance3D:
	var part := MeshInstance3D.new()
	part.name = label
	part.position = at
	if mesh is PrimitiveMesh:
		mesh.material = palette[material]
	part.mesh = mesh
	parent.add_child(part, true)
	part.owner = parent if parent.owner == null else parent.owner
	return part
