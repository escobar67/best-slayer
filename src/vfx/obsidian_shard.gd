extends RefCounted
## Éclat d'obsidienne de Sévère : un fragment fin, à facettes, arraché d'un bloc, pointe vers −Z.
## Deux surfaces : la pierre (verre noir brillant) et une fissure de magma qui court le long de l'arête.
## Maillage procédural et déterministe (même `variant` → même éclat). Présentation seulement.
##
## Exemple :
##   piece.mesh = ObsidianShard.build(0, {"length": 0.46, "width": 0.07, "thickness": 0.026})

const STONE := Color(0.045, 0.035, 0.05)
const CRACK := Color(1.0, 0.62, 0.22)
const EMBER := Color(0.55, 0.12, 0.03)
const SEGMENTS := 9

## Maillage d'un éclat. `shape` : length, width, thickness, curve (cambrure latérale), jag (irrégularité du bord).
static func build(variant: int, shape: Dictionary) -> ArrayMesh:
	var length := float(shape.get("length", 0.46))
	var width := float(shape.get("width", 0.07))
	var thick := float(shape.get("thickness", 0.026))
	var curve := float(shape.get("curve", 0.045))
	var jag := float(shape.get("jag", 0.35))
	var left := PackedVector3Array()
	var right := PackedVector3Array()
	var top := PackedVector3Array()
	var bottom := PackedVector3Array()
	for i in SEGMENTS + 1:
		var t := float(i) / float(SEGMENTS)  # 0 = cassure (arrière), 1 = pointe
		var z := length * (0.5 - t)
		var spine := curve * (1.0 - pow(2.0 * t - 1.0, 2.0))
		# largeur : cassure franche à l'arrière, ventre au premier tiers, pointe effilée
		var w := width * (0.55 + 0.45 * sin(minf(t / 0.32, 1.0) * PI * 0.5)) * pow(1.0 - t, 0.85)
		var wl := w * (1.0 + jag * (_h(variant, i, 0) - 0.5))
		var wr := w * (1.0 + jag * (_h(variant, i, 1) - 0.5))
		var ridge_x := spine + (wr - wl) * 0.25
		var h := thick * pow(1.0 - t, 0.6)
		left.append(Vector3(spine - wl, 0.0, z))
		right.append(Vector3(spine + wr, 0.0, z))
		top.append(Vector3(ridge_x, h, z))
		bottom.append(Vector3(ridge_x, -h * 0.7, z))
	var mesh := ArrayMesh.new()
	_add_stone(mesh, left, right, top, bottom)
	_add_crack(mesh, variant, top, length)
	return mesh


static func _add_stone(mesh: ArrayMesh, left: PackedVector3Array, right: PackedVector3Array,
		top: PackedVector3Array, bottom: PackedVector3Array) -> void:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	st.set_smooth_group(-1)  # facettes nettes : la lumière accroche chaque plan taillé
	for i in SEGMENTS:
		var j := i + 1
		_quad(st, left[i], top[i], top[j], left[j])
		_quad(st, top[i], right[i], right[j], top[j])
		_quad(st, right[i], bottom[i], bottom[j], right[j])
		_quad(st, bottom[i], left[i], left[j], bottom[j])
	# cassure arrière : face éclatée légèrement en retrait
	var back := (left[0] + right[0] + top[0] + bottom[0]) * 0.25 + Vector3(0.0, 0.0, 0.012)
	for pair: Array in [[top[0], left[0]], [right[0], top[0]], [bottom[0], right[0]], [left[0], bottom[0]]]:
		_tri(st, pair[0], pair[1], back)
	st.generate_normals()
	var material := StandardMaterial3D.new()
	material.albedo_color = STONE
	material.metallic = 0.0
	material.roughness = 0.18
	material.metallic_specular = 0.35
	# braise prise dans le verre : l'éclat reste lisible sur un sol sombre, sans flamme autour
	material.emission_enabled = true
	material.emission = EMBER
	material.emission_energy_multiplier = 0.12
	st.set_material(material)
	st.commit(mesh)


## Fissure de magma : ruban fin posé sur l'arête, en zigzag, plus vive vers le cœur de l'éclat.
static func _add_crack(mesh: ArrayMesh, variant: int, top: PackedVector3Array, length: float) -> void:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var half := 0.007 * length / 0.46
	var last := SEGMENTS - 1  # la pointe reste noire
	for i in last:
		var a := top[i] + Vector3((_h(variant, i, 2) - 0.5) * 0.012, 0.0015, 0.0)
		var b := top[i + 1] + Vector3((_h(variant, i + 1, 2) - 0.5) * 0.012, 0.0015, 0.0)
		_quad(st, a - Vector3(half, 0, 0), a + Vector3(half, 0, 0), b + Vector3(half, 0, 0), b - Vector3(half, 0, 0))
	st.generate_normals()
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_color = CRACK
	material.cull_mode = BaseMaterial3D.CULL_DISABLED
	material.emission_enabled = true
	material.emission = CRACK
	material.emission_energy_multiplier = 2.5
	st.set_material(material)
	st.commit(mesh)


static func _quad(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, d: Vector3) -> void:
	_tri(st, a, b, c)
	_tri(st, a, c, d)


static func _tri(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3) -> void:
	st.add_vertex(a)
	st.add_vertex(b)
	st.add_vertex(c)


## Bruit déterministe dans [0, 1[.
static func _h(variant: int, i: int, k: int) -> float:
	var x := sin(float(variant * 131 + i * 17 + k * 59) * 12.9898) * 43758.5453
	return x - floorf(x)
