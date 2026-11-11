extends RefCounted
## Lame du Fantassin, en coordonnées locales de son attache de main droite (+Y vers la pointe).

const PROFILE := [
	Vector3(-0.076, 0.08, 0.081),
	Vector3(-0.091, 0.36, 0.087),
	Vector3(-0.115, 0.60, 0.098),
	Vector3(-0.124, 0.81, 0.101),
	Vector3(-0.077, 0.98, 0.056),
	Vector3(-0.041, 1.17, -0.041),
]
const CRACK := [
	Vector2(-0.012, 0.18), Vector2(0.017, 0.28), Vector2(-0.023, 0.38),
	Vector2(0.018, 0.48), Vector2(0.003, 0.56), Vector2(0.039, 0.63),
	Vector2(-0.026, 0.76), Vector2(-0.011, 0.85), Vector2(-0.048, 1.04),
]


static func build(hilt: ArrayMesh) -> ArrayMesh:
	var result := ArrayMesh.new()
	var faces := SurfaceTool.new()
	faces.begin(Mesh.PRIMITIVE_TRIANGLES)
	for side in [-1.0, 1.0]:
		for i in PROFILE.size() - 1:
			var a: Vector3 = PROFILE[i]
			var b: Vector3 = PROFILE[i + 1]
			var patina := Color(0.23, 0.25, 0.27) if i < 2 else Color(0.065, 0.23, 0.27)
			var edge := patina.lightened(0.12)
			var center_a := Vector3(a.x * 0.14, a.y, side * _depth(a.y))
			var center_b := Vector3(b.x * 0.14, b.y, side * _depth(b.y))
			_quad(faces, Vector3(a.x, a.y, 0), center_a, center_b, Vector3(b.x, b.y, 0), patina, side > 0)
			_quad(faces, center_a, Vector3(a.z, a.y, 0), Vector3(b.z, b.y, 0), center_b, edge, side > 0)
	faces.generate_normals()
	faces.set_material(_material(Color.WHITE, false))
	faces.commit(result)

	var fissures := SurfaceTool.new()
	fissures.begin(Mesh.PRIMITIVE_TRIANGLES)
	for side in [-1.0, 1.0]:
		for i in CRACK.size() - 1:
			_line(fissures, CRACK[i], CRACK[i + 1], side, 0.007 if i < 6 else 0.004)
		_line(fissures, CRACK[2], Vector2(-0.067, 0.46), side, 0.003)
		_line(fissures, CRACK[5], Vector2(0.072, 0.72), side, 0.003)
		_line(fissures, CRACK[6], Vector2(-0.075, 0.84), side, 0.002)
	fissures.set_material(_material(Color(0.12, 0.95, 0.89), true))
	fissures.commit(result)

	# Les deux dernières surfaces du modèle animé portent la garde, le pommeau et la poignée.
	for i in range(2, hilt.get_surface_count()):
		result.add_surface_from_arrays(hilt.surface_get_primitive_type(i), hilt.surface_get_arrays(i))
		result.surface_set_material(result.get_surface_count() - 1, hilt.surface_get_material(i))
	return result


static func _depth(y: float) -> float:
	return 0.028 * clampf((1.17 - y) / 0.19, 0.0, 1.0)


static func _line(st: SurfaceTool, a: Vector2, b: Vector2, side: float, width: float) -> void:
	var offset := (b - a).orthogonal().normalized() * width * 0.5
	for i in 6:
		var start := a.lerp(b, float(i) / 6.0)
		var end := a.lerp(b, float(i + 1) / 6.0)
		_quad(st, _fissure_point(start + offset, side), _fissure_point(start - offset, side),
				_fissure_point(end - offset, side), _fissure_point(end + offset, side), Color.WHITE)


static func _fissure_point(p: Vector2, side: float) -> Vector3:
	for i in PROFILE.size() - 1:
		var a: Vector3 = PROFILE[i]
		var b: Vector3 = PROFILE[i + 1]
		if p.y <= b.y:
			var t := inverse_lerp(a.y, b.y, p.y)
			var row := a.lerp(b, t)
			var ridge := row.x * 0.14
			var edge := row.x if p.x < ridge else row.z
			var depth := lerpf(_depth(a.y), _depth(b.y), t)
			depth *= 1.0 - clampf(inverse_lerp(ridge, edge, p.x), 0.0, 1.0)
			return Vector3(p.x, p.y, side * (depth + 0.0018))
	return Vector3(p.x, p.y, 0)


static func _quad(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, d: Vector3, color: Color,
		reverse := false) -> void:
	for point: Vector3 in ([a, c, b, a, d, c] if reverse else [a, b, c, a, c, d]):
		st.set_color(color)
		st.add_vertex(point)


static func _material(color: Color, luminous: bool) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.vertex_color_use_as_albedo = not luminous
	mat.roughness = 0.48
	mat.metallic = 0.32
	if luminous:
		mat.emission_enabled = true
		mat.emission = color
		mat.emission_energy_multiplier = 1.9
	return mat
