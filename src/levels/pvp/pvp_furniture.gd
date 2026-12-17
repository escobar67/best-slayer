extends RefCounted
## Matières et formes d'équipe du mobilier du Débordement (lot 4, 2026-12-16).
## - `material(key, cfg)` : matière PBR d'une famille (`arena_debordement.json > layout > materials` : fer, plaque,
##   pierre) : textures CC0 de `assets/textures/pbr/` lues en triplanaire, désaturées, teintées (shader pvp_mobilier).
## - `emblem(ally, color, size, cfg)` : plaque d'équipe en volume. La FORME porte l'équipe (écusson = la mienne,
##   losange = l'adverse, mêmes tracés que le HUD : `pvp_forge_draw.gd`), la couleur la renforce (daltonisme, DA § 4).
##
## Exemple :
##   var fer := PvpFurniture.material("fer", layout.get("materials", {}))
##   var plaque := PvpFurniture.emblem(true, Color("#BCD0E6"), 1.5, layout)

const SHADER := preload("res://assets/shaders/pvp_mobilier.gdshader")
const PBR := "res://assets/textures/pbr/"
## Dossier de textures par défaut de chaque famille.
const DEFAULT_TEX := {"fer": "porte_fer_forge", "plaque": "metal_plaques_rouille", "pierre": "sol_dalles_chateau"}


## Matière PBR de la famille `key` (réglages `cfg[key]` ; clés commençant par « _ » et `tex` exclues des uniformes).
static func material(key: String, cfg: Dictionary) -> ShaderMaterial:
	var p: Dictionary = cfg.get(key, {})
	var m := ShaderMaterial.new()
	m.shader = SHADER
	m.resource_name = key
	var dir := PBR + str(p.get("tex", DEFAULT_TEX.get(key, "porte_fer_forge"))) + "/"
	for tex: String in ["albedo", "normal", "rough"]:
		if ResourceLoader.exists(dir + tex + ".jpg"):
			m.set_shader_parameter(tex + "_tex", load(dir + tex + ".jpg"))
	# la teinte porte la valeur moyenne, la texture l'écart autour : gris moyen mesuré sur l'albédo (réglage `lum_mid`
	# possible). Sans lui, un fer forgé très sombre sortait noir (2026-12-17).
	var albedo: Variant = m.get_shader_parameter("albedo_tex")
	if albedo is Texture2D:
		m.set_shader_parameter("lum_mid", mean_luminance(albedo as Texture2D))
	for param: String in p:
		if param.begins_with("_") or param == "tex":
			continue
		var v: Variant = p[param]
		m.set_shader_parameter(param, Color(str(v)) if v is String else v)
	return m


static var _mid_cache := {}


## Luminance moyenne LINÉAIRE de `tex` (couleurs sRGB décodées, comme le shader les lit), sur une vignette 16 × 16.
## Exemple : `mean_luminance(load("res://assets/textures/pbr/porte_fer_forge/albedo.jpg"))` → ≈ 0,12.
static func mean_luminance(tex: Texture2D) -> float:
	var key := tex.resource_path if tex.resource_path != "" else str(tex.get_instance_id())
	if _mid_cache.has(key):
		return float(_mid_cache[key])
	var img := tex.get_image()
	if img == null:
		return 0.4
	if img.is_compressed():
		img.decompress()
	img.convert(Image.FORMAT_RGB8)
	img.resize(16, 16, Image.INTERPOLATE_BILINEAR)
	var total := 0.0
	for y in 16:
		for x in 16:
			var c := img.get_pixel(x, y).srgb_to_linear()
			total += c.r * 0.299 + c.g * 0.587 + c.b * 0.114
	var mid := maxf(total / 256.0, 0.02)
	_mid_cache[key] = mid
	return mid


## Tracé de la forme d'équipe dans un carré de côté 1 centré sur l'origine, y vers le haut : écusson (`ally`) ou
## losange. Mêmes proportions que le HUD (`PvpForgeDraw.shield_points`, `lozenge_points`). Pure.
static func shape_points(ally: bool) -> PackedVector2Array:
	if ally:
		return PackedVector2Array([Vector2(-0.42, 0.44), Vector2(0.42, 0.44), Vector2(0.42, 0.0), Vector2(0.28, -0.28),
			Vector2(0.0, -0.48), Vector2(-0.28, -0.28), Vector2(-0.42, 0.0)])
	return PackedVector2Array([Vector2(0.0, 0.5), Vector2(0.5, 0.0), Vector2(0.0, -0.5), Vector2(-0.5, 0.0)])


## Prisme droit : le polygone `pts` (plan XY, sens quelconque) extrudé de `depth` m le long de Z, centré en Z.
static func extrude(pts: PackedVector2Array, depth: float) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var poly := pts
	if Geometry2D.is_polygon_clockwise(poly):
		poly = poly.duplicate()
		poly.reverse()
	var tris := Geometry2D.triangulate_polygon(poly)
	var h := depth * 0.5
	for face: float in [1.0, -1.0]:
		st.set_normal(Vector3(0, 0, face))
		for i in range(0, tris.size(), 3):
			var order: Array = [0, 2, 1] if face > 0.0 else [0, 1, 2]
			for k: int in order:
				var p := poly[tris[i + k]]
				st.add_vertex(Vector3(p.x, p.y, h * face))
	for i in poly.size():
		var a := poly[i]
		var b := poly[(i + 1) % poly.size()]
		var n2 := Vector2(b.y - a.y, a.x - b.x).normalized()
		st.set_normal(Vector3(n2.x, n2.y, 0.0))
		for v: Vector3 in [Vector3(a.x, a.y, h), Vector3(a.x, a.y, -h), Vector3(b.x, b.y, -h),
				Vector3(a.x, a.y, h), Vector3(b.x, b.y, -h), Vector3(b.x, b.y, h)]:
			st.add_vertex(v)
	return st.commit()


## Plaque d'équipe de `size` m, face vers +Z et −Z : cadre de fer, face à la couleur `color` (grain de métal, lueur
## douce `emblem.glow`), marque sombre au centre (pal de l'écusson, cœur du losange). Méta « ally » sur le nœud.
static func emblem(ally: bool, color: Color, size: float, layout: Dictionary) -> Node3D:
	var cfg: Dictionary = layout.get("emblem", {})
	var mats: Dictionary = layout.get("materials", {})
	var root := Node3D.new()
	root.name = "Embleme"
	root.set_meta("ally", ally)
	var pts := shape_points(ally)
	var scaled := func(k: float) -> PackedVector2Array:
		var out := PackedVector2Array()
		for p in pts:
			out.append(p * size * k)
		return out
	var frame := MeshInstance3D.new()
	frame.name = "Cadre"
	frame.mesh = extrude(scaled.call(1.0), 0.14)
	frame.material_override = material("fer", mats)
	root.add_child(frame)
	var face_mat := material("plaque", mats)
	face_mat.set_shader_parameter("tint", color.darkened(float(cfg.get("face_darken", 0.45))))
	face_mat.set_shader_parameter("saturation", 0.6)
	face_mat.set_shader_parameter("glow_color", color)
	face_mat.set_shader_parameter("glow", float(cfg.get("glow", 0.5)))
	var face := MeshInstance3D.new()
	face.name = "Face"
	face.mesh = extrude(scaled.call(0.8), 0.2)
	face.material_override = face_mat
	root.add_child(face)
	var mark := MeshInstance3D.new()
	mark.name = "Marque"
	if ally:
		var bm := BoxMesh.new()
		bm.size = Vector3(size * 0.1, size * 0.62, 0.26)
		mark.mesh = bm
		mark.position.y = -size * 0.02
	else:
		var inner := PackedVector2Array()
		for p in pts:
			inner.append(p * size * 0.34)
		mark.mesh = extrude(inner, 0.26)
	mark.material_override = frame.material_override
	root.add_child(mark)
	return root
