extends RefCounted
## Zones au sol des attaques de boss (refonte 2026-11-18, GDD Boss scriptés § Les boss).
## Deux parties : la géométrie pure, qui décide si un héros est touché (testée en unitaire, déterministe), et les
## marques plates dessinées au sol pendant la préparation (visuel local, ADR-0005 : elles ne décident rien).
## Convention d'angle : un angle `a` (radians) vaut la direction (cos a, 0, sin a).

const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")

const MARK_HEIGHT := 0.06


## Vrai si `p` est dans la couronne [r_in, r_out] autour de `center` (hauteur ignorée).
static func in_annulus(p: Vector3, center: Vector3, r_in: float, r_out: float) -> bool:
	var d := Vector2(p.x - center.x, p.z - center.z).length()
	return d >= r_in and d <= r_out


## Vrai si `p` est dans le couloir qui part de `origin` vers `dir` (longueur, demi-largeur).
static func in_corridor(p: Vector3, origin: Vector3, dir: Vector3, length: float, half_width: float) -> bool:
	var d := Vector2(dir.x, dir.z).normalized()
	var rel := Vector2(p.x - origin.x, p.z - origin.z)
	var along := rel.dot(d)
	return along >= 0.0 and along <= length and absf(rel.dot(Vector2(-d.y, d.x))) <= half_width


## Vrai si `p` est dans le secteur de disque [a0, a0 + width] (radians) entre r_in et r_out.
static func in_sector(p: Vector3, center: Vector3, a0: float, width: float, r_out: float, r_in := 0.0) -> bool:
	var rel := Vector2(p.x - center.x, p.z - center.z)
	var d := rel.length()
	if d < r_in or d > r_out:
		return false
	return d < 0.001 or fposmod(rel.angle() - a0, TAU) <= width


## `count` directions réparties en étoile à partir de l'angle `start`.
static func star_dirs(start: float, count: int) -> Array[Vector3]:
	var out: Array[Vector3] = []
	for i in count:
		var a := start + TAU * float(i) / float(count)
		out.append(Vector3(cos(a), 0.0, sin(a)))
	return out


## Direction d'un balayage : part de `start`, tourne de `arc_deg` vers `side` (+1 ou -1) quand t va de 0 à 1.
static func sweep_dir(start: Vector3, arc_deg: float, side: float, t: float) -> Vector3:
	return start.rotated(Vector3.UP, deg_to_rad(arc_deg) * side * clampf(t, 0.0, 1.0)).normalized()


## Côté (+1 ou -1) vers lequel tourner depuis `forward` pour balayer vers `to_target`.
static func sweep_side(forward: Vector3, to_target: Vector3) -> float:
	return 1.0 if forward.cross(to_target).y >= 0.0 else -1.0


## Indices des secteurs allumés en premier : un sur deux (cadran de l'Astrarique).
static func dial_first(sectors: int) -> Array[int]:
	var out: Array[int] = []
	for i in range(0, sectors, 2):
		out.append(i)
	return out


## Position d'un orbe sur un anneau en rotation : `index` parmi `count`, moins les trous (les `gaps` premiers indices).
static func orbit_point(center: Vector3, radius: float, index: int, count: int, angle: float) -> Vector3:
	var a := angle + TAU * float(index) / float(count)
	return center + Vector3(cos(a), 0.0, sin(a)) * radius


## Rebond d'une direction sur les bords d'une arène carrée de demi-côté `edge` : renvoie la direction corrigée.
static func bounce(pos: Vector3, dir: Vector3, edge: float) -> Vector3:
	var out := dir
	if (pos.x > edge and out.x > 0.0) or (pos.x < -edge and out.x < 0.0):
		out.x = -out.x
	if (pos.z > edge and out.z > 0.0) or (pos.z < -edge and out.z < 0.0):
		out.z = -out.z
	return out


## Nombre de gros orbes recrachés pour `puddles` flaques ravalées (au moins `least`, au plus `most`).
static func gulp_orbs(puddles: int, per_orb: int, least: int, most: int) -> int:
	return clampi(ceili(float(puddles) / float(maxi(per_orb, 1))), least, most)


## Triangles (à plat, y = 0) d'un secteur de couronne : sert aux marques et se teste sans scène.
static func sector_triangles(a0: float, width: float, r_in: float, r_out: float, steps := 24) -> PackedVector3Array:
	var out := PackedVector3Array()
	for i in steps:
		var b0 := a0 + width * float(i) / float(steps)
		var b1 := a0 + width * float(i + 1) / float(steps)
		var i0 := Vector3(cos(b0), 0.0, sin(b0)) * r_in
		var i1 := Vector3(cos(b1), 0.0, sin(b1)) * r_in
		var o0 := Vector3(cos(b0), 0.0, sin(b0)) * r_out
		var o1 := Vector3(cos(b1), 0.0, sin(b1)) * r_out
		out.append_array([i0, o1, o0, i0, i1, o1])
	return out


# --- Marques au sol (visuel local) ------------------------------------------------------------------

static func _mark(parent: Node, mesh: Mesh, at: Vector3, mat: Material) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.mesh = mesh
	node.material_override = mat
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(node)
	node.global_position = Vector3(at.x, MARK_HEIGHT, at.z)
	# Rideau de lumière sur le pourtour (refonte AAA du 2026-12-08) : la zone se lit en volume depuis la caméra
	TelegraphDecal.attach_curtain(node)
	return node


## Secteur de couronne plat (disque : a0 = 0, width = TAU, r_in = 0 ; couronne : r_in > 0).
static func mark_sector(parent: Node, center: Vector3, a0: float, width: float, r_in: float, r_out: float,
		color: Color) -> MeshInstance3D:
	var mesh := ArrayMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = sector_triangles(a0, width, r_in, r_out, maxi(6, int(36.0 * width / TAU)))
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return _mark(parent, mesh, center, TelegraphDecal.sector(color, r_in, r_out, a0, width))


## Couloir plat partant de `origin` vers `dir`.
static func mark_corridor(parent: Node, origin: Vector3, dir: Vector3, length: float, width: float,
		color: Color) -> MeshInstance3D:
	var box := BoxMesh.new()
	box.size = Vector3(width, 0.02, length)
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	var node := _mark(parent, box, origin + flat * length * 0.5, TelegraphDecal.corridor(color, length, width))
	node.rotation.y = atan2(-flat.x, -flat.z)
	return node


## Avance la jauge de timing d'une marque : 0 au début de la préparation, 1 quand le coup tombe (zone active).
## La marque se remplit de son origine vers son bord (TelegraphDecal, audit visuel du 2026-12-03).
static func set_progress(mark: MeshInstance3D, t: float) -> void:
	if is_instance_valid(mark):
		TelegraphDecal.set_progress(mark.material_override, t)


## Change l'opacité d'ensemble d'une marque (0,3 = référence), sans toucher à sa jauge.
static func set_alpha(mark: MeshInstance3D, alpha: float) -> void:
	if is_instance_valid(mark):
		TelegraphDecal.set_opacity(mark.material_override, alpha)


## Libère une liste de marques et la vide. Une marque dont le coup est tombé (jauge presque pleine) flambe puis se
## consume avant de disparaître ; une attaque interrompue efface ses marques tout de suite (TelegraphDecal.burn_out).
static func free_marks(marks: Array) -> void:
	for mark: Variant in marks:
		if is_instance_valid(mark):
			TelegraphDecal.burn_out(mark as Node3D)
	marks.clear()


## Accessoire de monde d'une attaque : la scène `props.<name>` des données si elle existe, sinon `fallback`.
static func prop(boss_cfg: Dictionary, prop_name: String, fallback: Callable) -> Node3D:
	var path := str((boss_cfg.get("props", {}) as Dictionary).get(prop_name, ""))
	if path != "" and ResourceLoader.exists(path):
		var scene := load(path) as PackedScene
		if scene != null:
			return scene.instantiate() as Node3D
	return fallback.call() as Node3D


## Primitive de repli colorée (boîte ou sphère), utilisée tant qu'un accessoire n'a pas son modèle.
static func primitive(mesh: Mesh, color: Color, emission := 0.0) -> MeshInstance3D:
	var node := MeshInstance3D.new()
	node.mesh = mesh
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	if emission > 0.0:
		mat.emission_enabled = true
		mat.emission = color
		mat.emission_energy_multiplier = emission
	node.material_override = mat
	return node
