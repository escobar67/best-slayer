extends RefCounted
## Matières et formes d'équipe du mobilier du Débordement (lot 4, 2026-12-16).
## - `material(key, cfg)` : matière PBR d'une famille (`arena_debordement.json > layout > materials` : fer, plaque,
##   pierre) : textures CC0 de `assets/textures/pbr/` lues en triplanaire, désaturées, teintées (shader pvp_mobilier).
## - `emblem(ally, color, size, cfg)` : bannière d'équipe en tissu. La FORME porte l'équipe (écusson = la mienne,
##   losange = l'adverse, mêmes tracés que le HUD : `pvp_forge_draw.gd`), la couleur la renforce (daltonisme, DA § 4).
##
## Exemple :
##   var fer := PvpFurniture.material("fer", layout.get("materials", {}))
##   var banniere := PvpFurniture.emblem(true, Color("#BCD0E6"), 1.2, layout)

const SHADER := preload("res://assets/shaders/pvp_mobilier.gdshader")
const PBR := "res://assets/textures/pbr/"
const BANNER_SHADER := preload("res://assets/shaders/pvp_banniere.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")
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


## Bannière d'équipe de `size` m de large (juge extérieur du 2026-12-18 : du tissu au lieu des plaques de fer losanges) :
## hampe de fer en haut, drap de laine sombre teint à la couleur `color`, forme d'équipe brodée (écusson = la mienne,
## losange = l'adverse, `shape_points`), queue d'aronde lestée de deux poids de fer. Le haut de la hampe est à
## l'origine, le drap pend vers −Y dans le plan XY (face vers ±Z). Réglages : `layout.emblem` (`banner_aspect`,
## `cloth_darken`, `glow`, `sway`). Méta « ally » sur le nœud « Embleme ».
## Exemple : `PvpFurniture.emblem(true, Color("#BCD0E6"), 1.2, layout)` → drap de 1,2 × 2,2 m.
static func emblem(ally: bool, color: Color, size: float, layout: Dictionary) -> Node3D:
	var cfg: Dictionary = layout.get("emblem", {})
	var mats: Dictionary = layout.get("materials", {})
	var aspect := float(cfg.get("banner_aspect", 1.8))
	var w := size
	var h := size * aspect
	var root := Node3D.new()
	root.name = "Embleme"
	root.set_meta("ally", ally)
	var iron := material("fer", mats)
	var rod := MeshInstance3D.new()
	rod.name = "Hampe"
	var cm := CylinderMesh.new()
	cm.top_radius = 0.035
	cm.bottom_radius = 0.035
	cm.height = w + 0.24
	cm.radial_segments = 8
	rod.mesh = cm
	rod.rotation.z = PI * 0.5
	rod.material_override = iron
	root.add_child(rod)
	var cloth := MeshInstance3D.new()
	cloth.name = "Drap"
	var pm := PlaneMesh.new()
	pm.orientation = PlaneMesh.FACE_Z
	pm.size = Vector2(w, h)
	pm.subdivide_width = 6
	pm.subdivide_depth = 18
	cloth.mesh = pm
	cloth.position.y = -h * 0.5 - 0.03
	var m := ShaderMaterial.new()
	m.shader = BANNER_SHADER
	m.set_shader_parameter("ally", ally)
	# drap : la couleur d'équipe éteinte (grande surface désaturée, DA § 3) ; broderie : la couleur franche
	# `emblem.cloth` / `emblem.charge` (ally, enemy) fixent la paire du drap et de la broderie ; sinon dérivées de `color`
	var side := "ally" if ally else "enemy"
	var dark := float(cfg.get("cloth_darken", 0.45))
	var cloth_c: Dictionary = cfg.get("cloth", {})
	var charge_c: Dictionary = cfg.get("charge", {})
	m.set_shader_parameter("cloth_tint", Color(str(cloth_c[side])) if cloth_c.has(side)
		else color.darkened(dark).lerp(Color(0.1, 0.105, 0.12), 0.35))
	m.set_shader_parameter("charge_color", Color(str(charge_c[side])) if charge_c.has(side) else color)
	m.set_shader_parameter("charge_glow", float(cfg.get("glow", 0.35)))
	m.set_shader_parameter("aspect", aspect)
	m.set_shader_parameter("noise_tex", NOISE_TEX)
	# laine scannée CC0 (`emblem.cloth_tex`), environ `cloth_tile_m` m par motif
	var cdir := PBR + str(cfg.get("cloth_tex", "tissu_laine_caban")) + "/"
	for pair: Array in [["albedo_tex", "albedo"], ["cloth_normal", "normal"], ["cloth_rough", "rough"]]:
		if ResourceLoader.exists(cdir + str(pair[1]) + ".jpg"):
			m.set_shader_parameter(pair[0], load(cdir + str(pair[1]) + ".jpg"))
	var ctex: Variant = m.get_shader_parameter("albedo_tex")
	if ctex is Texture2D:
		m.set_shader_parameter("cloth_mean", mean_luminance(ctex as Texture2D))
	var tile := maxf(float(cfg.get("cloth_tile_m", 0.6)), 0.05)
	m.set_shader_parameter("cloth_tile", Vector2(w / tile, h / tile))
	m.set_shader_parameter("sway_amp", float(cfg.get("sway", 0.07)) * size)
	m.set_shader_parameter("pleat_depth", float(cfg.get("pleat", 0.05)) * size)
	m.set_shader_parameter("charge_size", float(cfg.get("charge_size", 0.78)))
	# phase tirée de la taille et de la forme : deux bannières voisines ne battent pas ensemble (sans hasard)
	m.set_shader_parameter("phase", fposmod(size * 7.3 + (1.7 if ally else 0.0), TAU))
	cloth.material_override = m
	root.add_child(cloth)
	# poids de fer aux deux pointes de la queue d'aronde : le drap pend droit, il ne flotte pas comme un drapeau
	for sx: float in [-1.0, 1.0]:
		var wt := MeshInstance3D.new()
		wt.name = "Poids"
		var wm := CylinderMesh.new()
		wm.top_radius = 0.03
		wm.bottom_radius = 0.06 * size
		wm.height = 0.14 * size
		wm.radial_segments = 6
		wt.mesh = wm
		wt.position = Vector3(sx * w * 0.42, -h - 0.03 - wm.height * 0.5, 0.0)
		wt.material_override = iron
		root.add_child(wt)
	return root
