extends RefCounted
## Trace d'épée du Fantassin : croissant d'énergie bleue au fil blanc, strié, plus intense sur le bord d'attaque,
## dont la queue se dissout par lambeaux (`assets/shaders/slash_arc.gdshader`). Présentation seulement.

const ENERGY := Color(0.22, 0.72, 1.0)
const SHADER := preload("res://assets/shaders/slash_arc.gdshader")

## Hauteur de l'aileron vertical, en proportion de la largeur de la trace
const FIN_HEIGHT := 0.62

static var _count := 0
## Maillages déjà construits, par paramètres (audit du 2026-11-13) : le croissant (~700 sommets en GDScript) était
## reconstruit à chaque coup d'épée ; les paramètres ne prennent que quelques valeurs (portée, angle, côté).
static var _meshes := {}
const _MESH_CACHE_MAX := 48


## parent : nœud monde ; origin : centre du coup ; dir : direction horizontale ; half_angle_deg : ouverture ;
## side : sens du balayage (+1 droite→gauche, −1 gauche→droite) ; tilt_deg : inclinaison (coup vertical du finisher).
static func spawn(parent: Node, origin: Vector3, dir: Vector3, radius: float, half_angle_deg: float, side: float,
		tilt_deg := 0.0, width := 0.55, life := 0.2, color := ENERGY) -> void:
	var mi := MeshInstance3D.new()
	mi.mesh = _cached_arc(radius, half_angle_deg, width, side, color)
	_count += 1
	var mat := ShaderMaterial.new()
	mat.shader = SHADER
	mat.set_shader_parameter("color", color)
	mat.set_shader_parameter("seed", float(_count % 17) * 3.7)  # variété sans flux de hasard (ADR-0007)
	mi.material_override = mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mi)
	mi.global_position = origin
	var yaw := atan2(-dir.x, -dir.z)
	mi.global_rotation = Vector3(0.0, yaw, 0.0)
	mi.rotate_object_local(Vector3.FORWARD, deg_to_rad(tilt_deg))
	var tw := mi.create_tween().set_parallel()
	tw.tween_method(func(value: float) -> void: mat.set_shader_parameter("life", value), 0.0, 1.0, life)
	tw.tween_property(mi, "scale", Vector3(1.12, 1.0, 1.12), life).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	tw.chain().tween_callback(mi.queue_free)


## Maillage du croissant pour ces paramètres, construit une fois (valeurs arrondies au centième).
static func _cached_arc(radius: float, half_angle_deg: float, width: float, side: float, color: Color) -> ArrayMesh:
	var key := "%.2f|%.1f|%.2f|%d|%s" % [radius, half_angle_deg, width, signi(roundi(side)), color.to_html()]
	if not _meshes.has(key):
		if _meshes.size() >= _MESH_CACHE_MAX:
			_meshes.clear()   # garde-fou : une portée qui varie sans cesse (forge, objets) ne fait pas grossir le cache
		_meshes[key] = _arc_mesh(radius, deg_to_rad(half_angle_deg), width, side, color)
	return _meshes[key]


## Croissant dans le plan XZ, centré sur −Z. Le bord d'attaque (côté d'arrivée du coup) est épais et brillant,
## la queue s'amincit et devient transparente.
static func _arc_mesh(radius: float, half: float, width: float, side: float, color := ENERGY) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var n := 24
	var core := Color(1, 1, 1).lerp(color, 0.3)
	# Trois rangées : bord extérieur net et brillant, cœur, intérieur qui s'efface
	var rows := [[0.0, 0.0, color], [0.08, 1.0, core], [0.2, 0.93, color],
			[0.45, 0.70, color], [1.0, 0.0, color]]
	var grid: Array = []
	for i in n + 1:
		var t := float(i) / n                       # 0 = queue, 1 = bord d'attaque
		var a := lerpf(half, -half, t) * side
		var d := Vector3(-sin(a), 0.0, -cos(a))
		var w := width * (0.3 + 0.7 * t)
		var fade := 0.24 + 0.76 * t * t
		var col: Array = []
		for r in rows:
			var c: Color = r[2]
			col.append([d * maxf(radius - w * float(r[0]), 0.1), Color(c, float(r[1]) * fade), Vector2(t, float(r[0]))])
		grid.append(col)
	for i in n:
		for r in rows.size() - 1:
			var q := [grid[i][r], grid[i + 1][r], grid[i + 1][r + 1], grid[i][r + 1]]
			for k in [0, 1, 2, 0, 2, 3]:
				st.set_color(q[k][1])
				st.set_uv(q[k][2])
				st.add_vertex(q[k][0])
		# Aileron : voile d'énergie dressé sur le bord extérieur, qui s'efface vers le haut. Vue de dos et en
		# plongée, la trace à plat seule se réduit à un trait ; l'aileron lui donne du volume sous tous les angles.
		var fin: Array = []
		for j in [i, i + 1]:
			var base: Vector3 = grid[j][0][0]
			var t := float(j) / n
			var rise := Vector3.UP * FIN_HEIGHT * width * (0.25 + 0.75 * t)
			fin.append([base - rise * 0.35, Vector2(t, 0.05)])
			fin.append([base + rise, Vector2(t, 1.0)])
		for k in [0, 1, 3, 0, 3, 2]:
			st.set_color(color)
			st.set_uv(fin[k][1])
			st.add_vertex(fin[k][0])
	return st.commit()
