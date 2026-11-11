extends Node3D
## Décor de la Cour des Astres Morts. Les collisions appartiennent à la scène de jeu.

const STONE := preload("res://assets/shaders/fonderie_stone.gdshader")

var _stone: Material
var _shadow := StandardMaterial3D.new()
var _cloth := StandardMaterial3D.new()
var _basalt := StandardMaterial3D.new()


func _ready() -> void:
	var masonry := ShaderMaterial.new()
	masonry.shader = STONE
	masonry.set_shader_parameter("block_a", Color(0.42, 0.39, 0.38))
	masonry.set_shader_parameter("block_b", Color(0.63, 0.57, 0.51))
	masonry.set_shader_parameter("moss_amount", 0.04)
	_stone = masonry
	_shadow.albedo_color = Color(0.25, 0.22, 0.23)
	_shadow.roughness = 0.95
	_basalt.albedo_color = Color(0.32, 0.32, 0.37)
	_basalt.roughness = 0.9
	_cloth.albedo_color = Color(0.23, 0.065, 0.076)
	_cloth.roughness = 1.0
	_cloth.cull_mode = BaseMaterial3D.CULL_DISABLED
	_build_arcades()
	_build_armillary()
	_build_horizon()
	for path in ["../Geometry/PlinthA/Mesh", "../Geometry/PlinthB/Mesh"]:
		var plinth := get_node(path) as MeshInstance3D
		plinth.material_override = _shadow


func _build_arcades() -> void:
	for side in [-1.0, 1.0]:
		var gallery := Node3D.new()
		add_child(gallery)
		gallery.position.x = side * 25.0
		gallery.rotation.y = PI * 0.5
		_box(gallery, Vector3(48, 0.85, 3.0), Vector3(0, 0.42, 0), _shadow)
		for i in range(-3, 4):
			_column(gallery, Vector3(i * 8.0, 0, 0), 8.0 + float(i % 2))
		for i in range(-3, 3):
			var center := i * 8.0 + 4.0
			_arc(gallery, Vector3(center, 7.6, 0), Vector2(4.0, 3.65),
					0.0, PI, Vector2(0.72, 1.3), 15, _stone)
			_arc(gallery, Vector3(center, 7.6, 0.0), Vector2(4.06, 3.78),
					0.0, PI, Vector2(0.24, 1.6), 15, _stone)
			if (i + 3) % 2 == 0:
				_banner(gallery, Vector3(center, 8.2, -side * 0.74), 6.7, 2.3)
		for x in [-20.0, -12.0, 12.0, 20.0]:
			_box(gallery, Vector3(3.5, 0.62, 1.05), Vector3(x, 11.5, 0.0), _stone)
	var terrace := Node3D.new()
	add_child(terrace)
	terrace.position.z = -24.8
	_box(terrace, Vector3(49, 0.65, 1.2), Vector3(0, 0.3, 0), _shadow)
	_box(terrace, Vector3(49, 0.18, 0.65), Vector3(0, 1.28, 0), _stone)
	for i in range(-23, 24):
		_box(terrace, Vector3(0.18, 0.65, 0.28), Vector3(i, 0.88, 0), _stone)
	for x in [-22.0, -16.0, 16.0, 22.0]:
		_column(terrace, Vector3(x, 0, 0), 7.6 + absf(x) * 0.08)
	for x in [-19.0, 19.0]:
		_arc(terrace, Vector3(x, 8.9, 0), Vector2(3.0, 2.6),
				0.0, PI, Vector2(0.69, 1.5), 14, _stone)
		_banner(terrace, Vector3(x, 9.0, 0.85), 5.9, 1.8)


func _column(parent: Node3D, foot: Vector3, height: float) -> void:
	_box(parent, Vector3(1.8, 0.46, 1.65), foot + Vector3.UP * 0.23, _stone)
	_box(parent, Vector3(1.13, height - 0.65, 1.22), foot + Vector3.UP * (height * 0.5), _stone)
	for offset in [-0.42, 0.42]:
		var shaft := CylinderMesh.new()
		shaft.top_radius = 0.14
		shaft.bottom_radius = 0.22
		shaft.height = height - 0.75
		shaft.radial_segments = 8
		_mesh(parent, shaft, foot + Vector3(offset, height * 0.5, 0.60), _stone)
	_box(parent, Vector3(1.62, 0.45, 1.53), foot + Vector3.UP * (height - 0.25), _stone)


func _build_armillary() -> void:
	var instrument := Node3D.new()
	add_child(instrument)
	instrument.position = Vector3(0, 12.0, -33.0)
	for i in 3:
		var orbit := Node3D.new()
		instrument.add_child(orbit)
		orbit.rotation_degrees = [Vector3(49, -17, 14), Vector3(-36, 24, -21), Vector3(64, 22, 7)][i]
		var radius := [15.0, 11.7, 8.6][i] as float
		var start := 0.5 + float(i) * 1.7
		_arc(orbit, Vector3.ZERO, Vector2(radius, radius), start, start + TAU - 0.42,
				Vector2(0.82, 1.1), 50, _stone)
		_arc(orbit, Vector3.ZERO, Vector2(radius - 0.67, radius - 0.67), start, start + TAU - 0.52,
				Vector2(0.19, 0.32), 44, _shadow)
	var moon := Node3D.new()
	instrument.add_child(moon)
	moon.rotation_degrees = Vector3(11, -14, -32)
	_mesh(moon, _moon_shard(), Vector3.ZERO, _basalt)


func _moon_shard() -> ArrayMesh:
	var surface := SurfaceTool.new()
	surface.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 12:
		var a := _shard_section(float(i) / 12.0)
		var b := _shard_section(float(i + 1) / 12.0)
		for j in 4:
			var k := (j + 1) % 4
			for vertex in [a[j], a[k], b[j], a[k], b[k], b[j]]:
				surface.add_vertex(vertex)
	surface.generate_normals()
	return surface.commit()


func _shard_section(t: float) -> PackedVector3Array:
	var angle := lerpf(-1.26, 1.26, t)
	var taper := maxf(0.025, sin(PI * t))
	var outer := cos(angle) * 3.1 - 1.65
	var y := sin(angle) * 3.25
	var inner := outer - taper * (1.35 + 0.22 * sin(t * 52.0))
	return PackedVector3Array([Vector3(outer, y, 0), Vector3(inner, y, taper * 0.62),
			Vector3(inner - 0.28 * taper, y, 0), Vector3(inner, y, -taper * 0.57)])


func _build_horizon() -> void:
	var distant := StandardMaterial3D.new()
	distant.albedo_color = Color(0.075, 0.081, 0.12)
	distant.roughness = 1.0
	for side in [-1.0, 1.0]:
		for i in 6:
			var x: float = side * (23.0 + float(i) * 5.2)
			var z := -57.0 - float(i % 3) * 4.0
			var h := 8.0 + float((i * 5) % 11)
			_box(self, Vector3(2.8, h, 3.7), Vector3(x, h * 0.5 - 3.0, z), distant)
			_box(self, Vector3(1.2, 2.8, 2.4), Vector3(x + 0.45, h - 1.9, z), distant)


func _arc(parent: Node3D, center: Vector3, radii: Vector2, start: float, stop: float,
		section: Vector2, count: int, material: Material) -> void:
	var unit := BoxMesh.new()
	unit.size = Vector3.ONE
	for i in count:
		var a := lerpf(start, stop, float(i) / count)
		var b := lerpf(start, stop, float(i + 1) / count)
		var p := Vector3(radii.x * cos(a), radii.y * sin(a), 0)
		var q := Vector3(radii.x * cos(b), radii.y * sin(b), 0)
		var tangent := q - p
		var block := _mesh(parent, unit, center + (p + q) * 0.5, material)
		block.rotation.z = atan2(tangent.y, tangent.x)
		block.scale = Vector3(tangent.length() + 0.045, section.x, section.y)


func _banner(parent: Node3D, center: Vector3, width: float, drop: float) -> void:
	var cloth := SurfaceTool.new()
	cloth.begin(Mesh.PRIMITIVE_TRIANGLES)
	for row in 4:
		for col in 16:
			var a := _cloth_point(float(col) / 16, float(row) / 4, width, drop)
			var b := _cloth_point(float(col + 1) / 16, float(row) / 4, width, drop)
			var c := _cloth_point(float(col) / 16, float(row + 1) / 4, width, drop)
			var d := _cloth_point(float(col + 1) / 16, float(row + 1) / 4, width, drop)
			for vertex in [a, c, b, b, c, d]:
				cloth.add_vertex(vertex)
	cloth.generate_normals()
	_mesh(parent, cloth.commit(), center, _cloth)


func _cloth_point(u: float, v: float, width: float, drop: float) -> Vector3:
	return Vector3((u - 0.5) * width, -sin(u * PI) * drop - v * 1.12,
			sin(u * TAU * 3.0 + v) * 0.17)


func _box(parent: Node3D, size: Vector3, at: Vector3, material: Material) -> void:
	var box := BoxMesh.new()
	box.size = size
	_mesh(parent, box, at, material)


func _mesh(parent: Node3D, mesh: Mesh, at: Vector3, material: Material) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = material
	node.position = at
	parent.add_child(node)
	return node
