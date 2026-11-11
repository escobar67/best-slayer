extends RefCounted
## Trace d'épée du Fantassin (bible §5) : croissant d'énergie turquoise au cœur blanc, plus intense sur le bord
## d'attaque, qui s'efface en tournant dans le sens du coup. Présentation seulement.

const ENERGY := Color(0.25, 0.95, 0.85)

static var _mat_cache: StandardMaterial3D


## parent : nœud monde ; origin : centre du coup ; dir : direction horizontale ; half_angle_deg : ouverture ;
## side : sens du balayage (+1 droite→gauche, −1 gauche→droite) ; tilt_deg : inclinaison (coup vertical du finisher).
static func spawn(parent: Node, origin: Vector3, dir: Vector3, radius: float, half_angle_deg: float, side: float,
		tilt_deg := 0.0, width := 0.55, life := 0.2, color := ENERGY) -> void:
	var mi := MeshInstance3D.new()
	mi.mesh = _arc_mesh(radius, deg_to_rad(half_angle_deg), width, side, color)
	var mat := _material().duplicate() as StandardMaterial3D
	mi.material_override = mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mi)
	mi.global_position = origin
	var yaw := atan2(-dir.x, -dir.z)
	mi.global_rotation = Vector3(0.0, yaw, 0.0)
	mi.rotate_object_local(Vector3.FORWARD, deg_to_rad(tilt_deg))
	var tw := mi.create_tween().set_parallel()
	tw.tween_property(mat, "albedo_color:a", 0.0, life).set_ease(Tween.EASE_IN)
	tw.tween_property(mi, "scale", Vector3(1.12, 1.0, 1.12), life).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	tw.chain().tween_callback(mi.queue_free)


static func _material() -> StandardMaterial3D:
	if _mat_cache == null:
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
		m.cull_mode = BaseMaterial3D.CULL_DISABLED
		m.vertex_color_use_as_albedo = true
		m.no_depth_test = false
		m.albedo_color = Color(1, 1, 1, 1)
		_mat_cache = m
	return _mat_cache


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
			col.append([d * maxf(radius - w * float(r[0]), 0.1), Color(c, float(r[1]) * fade)])
		grid.append(col)
	for i in n:
		for r in rows.size() - 1:
			var q := [grid[i][r], grid[i + 1][r], grid[i + 1][r + 1], grid[i][r + 1]]
			for k in [0, 1, 2, 0, 2, 3]:
				st.set_color(q[k][1])
				st.add_vertex(q[k][0])
	return st.commit()
