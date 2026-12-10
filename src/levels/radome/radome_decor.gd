extends Node3D
## Décor détaillé du Radôme 12 (phase 3, 2026-11-26) d'après la planche validée design/art/PNG/arene_radome_12_jour.png :
## dôme géodésique blanc usé avec une brèche (panneaux arrachés, charpente et étages visibles, bâche), base en béton à
## galerie, porche « 12 » à porte grillagée, annexes (mât d'antennes, parabole, fûts), sol de toundra enneigée, rochers,
## montagnes au loin. Remplace les volumes gris du blocage. PRÉSENTATION SEULEMENT : aucune collision ici (les
## collisions restent dans `radome_terrain.gd`), aucun hasard de partie (hachage déterministe des positions).
## Maillages regroupés par matériau pour tenir le budget d'appels de dessin (ADR-0012).
##
## Exemple : `var d := RadomeDecor.new(); d.setup(layout, cfg); add_child(d)`

const RadomeLayout := preload("res://src/levels/radome/radome_layout.gd")
const PANEL_SHADER := preload("res://assets/shaders/radome/radome_panel.gdshader")
const CONCRETE_SHADER := preload("res://assets/shaders/radome/radome_concrete.gdshader")
const TUNDRA_SHADER := preload("res://assets/shaders/radome/radome_tundra.gdshader")
const ROCK_SHADER := preload("res://assets/shaders/radome/radome_rock.gdshader")
const HAZARD_SHADER := preload("res://assets/shaders/radome/radome_hazard.gdshader")
const SNOW_SHADER := preload("res://assets/shaders/radome/radome_snow.gdshader")

var layout: Dictionary
## Réglages du décor détaillé (arena_radome.json > decor_detail).
var cfg: Dictionary
## Une SurfaceTool par matériau, fusionnées en un maillage chacune à la fin.
var _tools := {}
var _mats := {}


## Prépare le décor (`layout` = RadomeLayout.build, `p_cfg` = arena_radome.json > decor_detail) puis le construit.
func setup(p_layout: Dictionary, p_cfg: Dictionary) -> void:
	layout = p_layout
	cfg = p_cfg
	if cfg.has("annexes"):
		# Annexes de la planche (de part et d'autre du dôme, au bord de la piste) : sans collision, le blocage n'en dépend pas
		layout = layout.duplicate()
		layout["annexes"] = cfg["annexes"]
	name = "DecorDetail"
	_make_materials()
	_build_dome()
	if not _build_annex_modules():
		_build_annexes()
	_build_gate()
	if not _build_nature_modules():
		_build_rocks()
	if not _build_mountain_module():
		_build_mountains()
	_build_floodlights()
	_flush()
	_build_ground()
	_build_dome_light()


# --- Matériaux -------------------------------------------------------------------------------------------------

func _make_materials() -> void:
	var dome := dome_spec()
	var panel := ShaderMaterial.new()
	panel.shader = PANEL_SHADER
	panel.set_shader_parameter("base_y", 0.0)
	panel.set_shader_parameter("top_y", float(dome.get("center_y", 8.0)) + float(dome.get("radius", 23.0)))
	_mats["panel"] = textured(panel, "panel", 3.5)
	var concrete := ShaderMaterial.new()
	concrete.shader = CONCRETE_SHADER
	_mats["concrete"] = textured(concrete, "concrete", 3.0)
	_mats["steel"] = rusted_steel()                                    # charpente rouillée (planche : orangée)
	_mats["interior"] = _std(Color(0.3, 0.29, 0.27), 0.95, 0.0)      # intérieur du dôme, dans l'ombre
	_mats["rail"] = _std(Color(0.62, 0.5, 0.18), 0.7, 0.3)           # garde-corps jaune usé (petite surface)
	var tarp := _std(Color(0.5, 0.47, 0.39), 0.95, 0.0)
	tarp.cull_mode = BaseMaterial3D.CULL_DISABLED
	_mats["tarp"] = tarp
	_mats["dark"] = _std(Color(0.05, 0.05, 0.055), 0.6, 0.5)          # grilles, fenêtres, ouvertures
	var hazard := ShaderMaterial.new()
	hazard.shader = HAZARD_SHADER
	_mats["hazard"] = hazard
	var rock := ShaderMaterial.new()
	rock.shader = ROCK_SHADER
	rock.set_shader_parameter("snow_slope", 0.97)   # neige sur les seuls dessus plats des rochers
	rock.set_shader_parameter("moss_amount", float(cfg.get("rock_moss", 0.85)))
	rock.set_shader_parameter("frost_amount", float(cfg.get("rock_frost", 0.5)))
	_mats["rock"] = textured(rock, "rock", 2.5)
	var mountain := ShaderMaterial.new()
	mountain.shader = ROCK_SHADER
	mountain.set_shader_parameter("snow_line", float(cfg.get("snow_line", 55.0)))
	mountain.set_shader_parameter("snow_slope", float(cfg.get("snow_slope", 0.8)))
	mountain.set_shader_parameter("scale", 12.0)
	_mats["mountain"] = textured(mountain, "rock", 60.0, 0.6)
	_mats["barrel"] = _std(Color(0.28, 0.3, 0.26), 0.7, 0.4)
	var grass := _std(Color(1, 1, 1), 0.95, 0.0)
	grass.vertex_color_use_as_albedo = true   # couleur par touffe (MultiMesh)
	grass.cull_mode = BaseMaterial3D.CULL_DISABLED
	_mats["grass"] = grass
	var snow_mat := ShaderMaterial.new()
	snow_mat.shader = SNOW_SHADER
	_mats["snow"] = snow_mat   # neige tassée, salie, bord déchiqueté
	var lamp := _std(Color(1.0, 0.92, 0.75), 0.5, 0.0)
	lamp.emission_enabled = true
	lamp.emission = Color(1.0, 0.86, 0.62)
	lamp.emission_energy_multiplier = 2.2
	_mats["lamp"] = lamp
	_mats["dish"] = _std(Color(0.78, 0.78, 0.76), 0.6, 0.2)


const TEX_DIR := "res://assets/textures/radome/"


## Branche le jeu de textures cuit dans Blender (`tools/blender/radome/textures.py`) sur un matériau du décor :
## albédo, normale, rugosité, taille de tuile `tile` (m). Sans les fichiers, le rendu procédural d'avant reste.
##   RadomeDecor.textured(mat, "concrete", 3.0)
static func textured(mat: ShaderMaterial, tex: String, tile: float, depth := 1.0) -> ShaderMaterial:
	var base := TEX_DIR + tex
	if not ResourceLoader.exists(base + "_albedo.png"):
		return mat
	mat.set_shader_parameter("use_tex", true)
	mat.set_shader_parameter("tex_albedo", load(base + "_albedo.png"))
	mat.set_shader_parameter("tex_normal", load(base + "_normal.png"))
	mat.set_shader_parameter("tex_rough", load(base + "_rough.png"))
	mat.set_shader_parameter("tile", tile)
	mat.set_shader_parameter("normal_depth", depth)
	return mat


## Acier rouillé texturé (triplanaire du monde) pour la charpente et les conduites.
static func rusted_steel() -> StandardMaterial3D:
	var m := _std(Color(1, 1, 1), 1.0, 0.3)
	if ResourceLoader.exists(TEX_DIR + "rust_albedo.png"):
		m.albedo_texture = load(TEX_DIR + "rust_albedo.png")
		m.roughness_texture = load(TEX_DIR + "rust_rough.png")
		m.normal_enabled = true
		m.normal_texture = load(TEX_DIR + "rust_normal.png")
		m.uv1_triplanar = true
		m.uv1_world_triplanar = true
		m.uv1_scale = Vector3.ONE / 1.5
	else:
		m.albedo_color = Color(0.36, 0.22, 0.13)
	return m


static func _std(c: Color, rough: float, metal: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = rough
	m.metallic = metal
	m.vertex_color_use_as_albedo = false
	return m


func _st(mat: String) -> SurfaceTool:
	if not _tools.has(mat):
		var st := SurfaceTool.new()
		st.begin(Mesh.PRIMITIVE_TRIANGLES)
		_tools[mat] = st
	return _tools[mat]


## Fusionne chaque SurfaceTool en un MeshInstance3D (un appel de dessin par matériau).
func _flush() -> void:
	for mat: String in _tools:
		var st: SurfaceTool = _tools[mat]
		st.generate_normals()
		var mi := MeshInstance3D.new()
		mi.name = "Decor_" + mat
		mi.mesh = st.commit()
		mi.material_override = _mats[mat]
		if mat == "mountain":
			mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(mi)
	_tools.clear()


# --- Primitives --------------------------------------------------------------------------------------------------

## Triangle avec UV barycentriques (bords des panneaux) et couleur de sommet `c`.
static func _tri(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, col := Color.WHITE) -> void:
	st.set_color(col)
	st.set_uv(Vector2(1, 0))
	st.add_vertex(a)
	st.set_uv(Vector2(0, 1))
	st.add_vertex(b)
	st.set_uv(Vector2(0, 0))
	st.add_vertex(c)


static func _quad(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, d: Vector3, col := Color.WHITE) -> void:
	_tri(st, a, b, c, col)
	_tri(st, a, c, d, col)


## Boîte orientée : centre, demi-tailles, base (axes). Faces tournées vers l'extérieur.
static func _box(st: SurfaceTool, center: Vector3, half: Vector3, basis := Basis.IDENTITY, col := Color.WHITE) -> void:
	var x := basis.x * half.x
	var y := basis.y * half.y
	var z := basis.z * half.z
	var p := [center - x - y - z, center + x - y - z, center + x + y - z, center - x + y - z,
		center - x - y + z, center + x - y + z, center + x + y + z, center - x + y + z]
	_quad(st, p[4], p[5], p[6], p[7], col)   # +z
	_quad(st, p[1], p[0], p[3], p[2], col)   # -z
	_quad(st, p[5], p[1], p[2], p[6], col)   # +x
	_quad(st, p[0], p[4], p[7], p[3], col)   # -x
	_quad(st, p[3], p[7], p[6], p[2], col)   # +y
	_quad(st, p[0], p[1], p[5], p[4], col)   # -y


## Poutre de section carrée `w` entre deux points.
static func _beam(st: SurfaceTool, a: Vector3, b: Vector3, w: float, col := Color.WHITE) -> void:
	var dir := b - a
	var length := dir.length()
	if length < 0.001:
		return
	var z := dir / length
	var up := Vector3.UP if absf(z.dot(Vector3.UP)) < 0.95 else Vector3.RIGHT
	var x := up.cross(z).normalized()
	var y := z.cross(x)
	_box(st, (a + b) * 0.5, Vector3(w * 0.5, w * 0.5, length * 0.5), Basis(x, y, z), col)


## Cylindre (ou anneau si `inner` > 0) vertical, `seg` côtés.
static func _cylinder(st: SurfaceTool, center: Vector3, radius: float, height: float, seg: int, col := Color.WHITE,
		caps := true) -> void:
	for i in seg:
		var a0 := TAU * i / seg
		var a1 := TAU * (i + 1) / seg
		var p0 := center + Vector3(cos(a0) * radius, 0, sin(a0) * radius)
		var p1 := center + Vector3(cos(a1) * radius, 0, sin(a1) * radius)
		var h := Vector3(0, height, 0)
		_quad(st, p1, p0, p0 + h, p1 + h, col)
		if caps:
			_tri(st, center + h, p1 + h, p0 + h, col)


static func _hash(v: float) -> float:
	return fposmod(sin(v * 12.9898) * 43758.5453, 1.0)


# --- Dôme -------------------------------------------------------------------------------------------------------

## Sommets et faces d'un icosaèdre subdivisé (`freq` segments par arête), projetés sur la sphère unité.
static func geodesic(freq: int) -> Dictionary:
	var t := (1.0 + sqrt(5.0)) / 2.0
	var v := [Vector3(-1, t, 0), Vector3(1, t, 0), Vector3(-1, -t, 0), Vector3(1, -t, 0), Vector3(0, -1, t),
		Vector3(0, 1, t), Vector3(0, -1, -t), Vector3(0, 1, -t), Vector3(t, 0, -1), Vector3(t, 0, 1),
		Vector3(-t, 0, -1), Vector3(-t, 0, 1)]
	var f := [[0, 11, 5], [0, 5, 1], [0, 1, 7], [0, 7, 10], [0, 10, 11], [1, 5, 9], [5, 11, 4], [11, 10, 2],
		[10, 7, 6], [7, 1, 8], [3, 9, 4], [3, 4, 2], [3, 2, 6], [3, 6, 8], [3, 8, 9], [4, 9, 5], [2, 4, 11],
		[6, 2, 10], [8, 6, 7], [9, 8, 1]]
	var tris: Array = []
	for face: Array in f:
		var a: Vector3 = v[face[0]]
		var b: Vector3 = v[face[1]]
		var c: Vector3 = v[face[2]]
		var grid := {}
		for i in freq + 1:
			for j in freq + 1 - i:
				grid[Vector2i(i, j)] = (a + (b - a) * (float(i) / freq) + (c - a) * (float(j) / freq)).normalized()
		for i in freq:
			for j in freq - i:
				tris.append([grid[Vector2i(i, j)], grid[Vector2i(i + 1, j)], grid[Vector2i(i, j + 1)]])
				if j < freq - i - 1:
					tris.append([grid[Vector2i(i + 1, j)], grid[Vector2i(i + 1, j + 1)], grid[Vector2i(i, j + 1)]])
	return {"tris": tris}


## Vrai si le panneau de direction `n` (unité) est arraché : dans la brèche (azimut et hauteur de
## `decor_detail > breach`), avec un bord irrégulier par hachage déterministe.
## Marge (degrés) entre un panneau manquant et le bord de la brèche ; négatif hors de la brèche.
func breach_margin(n: Vector3) -> float:
	var br: Dictionary = cfg.get("breach", {})
	if br.is_empty() or not is_missing(n):
		return -1.0
	var az := rad_to_deg(atan2(n.z, n.x))
	var da := absf(wrapf(az - float(br.get("azimuth", -20.0)), -180.0, 180.0))
	var el := rad_to_deg(asin(clampf(n.y, -1.0, 1.0)))
	var reach := float(br.get("half_width", 40.0)) * (1.0 - 0.35 * (el - float(br.get("min_el", -5.0))) / maxf(float(br.get("max_el", 55.0)) - float(br.get("min_el", -5.0)), 1.0)) \
			* (0.9 + 0.2 * _hash(n.x * 31.0 + n.y * 17.0 + n.z * 7.0))
	return minf(minf(reach - da, el - float(br.get("min_el", -5.0))), float(br.get("max_el", 55.0)) - el)


func is_missing(n: Vector3) -> bool:
	var br: Dictionary = cfg.get("breach", {})
	if br.is_empty():
		return false
	var az := rad_to_deg(atan2(n.z, n.x))
	var da := absf(wrapf(az - float(br.get("azimuth", -20.0)), -180.0, 180.0))
	var el := rad_to_deg(asin(clampf(n.y, -1.0, 1.0)))
	var reach := float(br.get("half_width", 40.0)) * (1.0 - 0.35 * (el - float(br.get("min_el", -5.0))) / maxf(float(br.get("max_el", 55.0)) - float(br.get("min_el", -5.0)), 1.0)) \
			* (0.9 + 0.2 * _hash(n.x * 31.0 + n.y * 17.0 + n.z * 7.0))
	return da < reach and el > float(br.get("min_el", -5.0)) and el < float(br.get("max_el", 55.0))


## Dôme du décor détaillé : `decor_detail > dome` (taille de la planche : Ø ≈ piste, h ≈ 0,74 × Ø), sinon celui du blocage.
func dome_spec() -> Dictionary:
	var d: Dictionary = (layout["dome"] as Dictionary).duplicate()
	d.merge(cfg.get("dome", {}), true)
	return d


func _build_dome() -> void:
	var dome := dome_spec()
	if dome.is_empty():
		return
	var radius := float(dome.get("radius", 23.0))
	var center := Vector3(0, float(dome.get("center_y", 8.0)), float(dome.get("center_z", -55.0)))
	var geo := geodesic(int(cfg.get("dome_frequency", 5)))
	var inset := float(cfg.get("panel_gap", 0.1))
	var panels := _st("panel")
	var steel := _st("steel")
	var interior := _st("interior")
	var edges := {}
	var cut := -center.y / radius + 0.02   # sous le sol : rien
	for t: Array in geo["tris"]:
		var a: Vector3 = t[0]
		var b: Vector3 = t[1]
		var c: Vector3 = t[2]
		var mid := (a + b + c) / 3.0
		if mid.y < cut:
			continue
		var pa := center + a * radius
		var pb := center + b * radius
		var pc := center + c * radius
		for e: Array in [[pa, pb], [pb, pc], [pc, pa]]:
			var key := _edge_key(e[0], e[1])
			edges[key] = e
		var n := mid.normalized()
		if is_missing(n):
			# Bord de la brèche : un panneau sur deux reste accroché, plié vers l'extérieur et vers le bas (planche :
			# tôles arrachées qui pendent). Rotation autour de son arête la plus haute.
			var m := breach_margin(n)
			var el_deg := rad_to_deg(asin(clampf(n.y, -1.0, 1.0)))
			var top := float((cfg.get("breach", {}) as Dictionary).get("max_el", 50.0)) - 12.0
			if m < float(cfg.get("torn_margin_deg", 7.0)) and el_deg < top and _hash(mid.x * 13.1 + mid.z * 7.7) < 0.6:
				_torn_panel(panels, center + a * radius, center + b * radius, center + c * radius, n)
			continue
		var cm := (pa + pb + pc) / 3.0
		var k := 1.0 - inset * 3.0 / maxf((pa - cm).length(), 0.1)
		var shade := Color(_hash(cm.x * 0.37 + cm.y * 1.3 + cm.z * 0.71), 0, 0)
		# Panneau en plaque épaisse (rendu « AAA », 2026-11-27) : face extérieure décollée de `panel_thickness`, chants
		# biseautés qui accrochent la lumière ; léger voilage aléatoire (panneaux pas tous dans le même plan).
		var thick := float(cfg.get("panel_thickness", 0.0))
		var b0 := cm + (pa - cm) * k
		var b1 := cm + (pb - cm) * k
		var b2 := cm + (pc - cm) * k
		if thick <= 0.0:
			_tri(panels, b0, b1, b2, shade)
		else:
			var lift := n * (thick + 0.05 * _hash(cm.x * 2.1 + cm.z * 1.7))
			var kt := 1.0 - (inset * 3.0 + thick * 1.2) / maxf((pa - cm).length(), 0.1)
			var t0 := cm + (pa - cm) * kt + lift
			var t1 := cm + (pb - cm) * kt + lift
			var t2 := cm + (pc - cm) * kt + lift
			_tri(panels, t0, t1, t2, shade)
			_quad(panels, b0, b1, t1, t0, shade)
			_quad(panels, b1, b2, t2, t1, shade)
			_quad(panels, b2, b0, t0, t2, shade)
	# Charpente : une poutre par arête (visible dans la brèche, liseré sombre entre les panneaux)
	var strut := float(cfg.get("strut", 0.32))
	for key: String in edges:
		var e: Array = edges[key]
		_beam(steel, e[0], e[1], strut)
	# Pas de coque intérieure (retirée le 2026-11-27) : elle bouchait la brèche et cachait étages et radar. Le dôme est
	# fermé hors brèche et ses panneaux sont dessinés des deux côtés : on ne voit jamais le ciel par l'intérieur.
	if not _build_breach_module(center):
		_build_dome_floors(center, radius)
	_build_tarp(center, radius)
	_build_dome_base(center, radius)


## Panneau arraché : tourne autour de son arête la plus haute, vers l'extérieur (14 à 36°), plié en son milieu.
func _torn_panel(st: SurfaceTool, pa: Vector3, pb: Vector3, pc: Vector3, n: Vector3) -> void:
	var pts := [pa, pb, pc]
	pts.sort_custom(func(u: Vector3, v: Vector3) -> bool: return u.y > v.y)
	var h0: Vector3 = pts[0]
	var h1: Vector3 = pts[1]
	var low: Vector3 = pts[2]
	var axis := (h1 - h0).normalized()
	var ang := deg_to_rad(14.0 + 22.0 * _hash(low.x * 3.1 + low.z * 1.3))
	var pivot := (h0 + h1) * 0.5
	var rot := Basis(axis, ang)
	if (rot * (low - pivot)).dot(n) < (low - pivot).dot(n):
		rot = Basis(axis, -ang)   # toujours vers l'extérieur du dôme
	var bent := pivot + rot * (low - pivot)
	var shade := Color(_hash(low.x * 0.37 + low.z * 0.71), 0, 0)
	var mid := (h0 + h1) * 0.5 + (bent - pivot) * 0.45 + n * 0.25   # pli au milieu de la tôle
	_tri(st, h0, h1, mid, shade)
	_tri(st, h0, mid, bent, shade)
	_tri(st, h1, bent, mid, shade)


static func _edge_key(a: Vector3, b: Vector3) -> String:
	var p := a.snapped(Vector3.ONE * 0.01)
	var q := b.snapped(Vector3.ONE * 0.01)
	return str(p) + str(q) if str(p) < str(q) else str(q) + str(p)


## Étages et échafaudage visibles par la brèche (planche : passerelles et poteaux à l'intérieur).
func _build_dome_floors(center: Vector3, radius: float) -> void:
	var br: Dictionary = cfg.get("breach", {})
	var az := deg_to_rad(float(br.get("azimuth", -20.0)))
	var steel := _st("steel")
	var rail := _st("rail")
	for level: float in [9.0, 16.0, 23.0]:
		var y := level
		var r := sqrt(maxf(radius * radius - pow(y - center.y, 2.0), 1.0)) - 3.0
		# Passerelle en arc face à la brèche
		var arc := 10
		for i in arc:
			var a0 := az + deg_to_rad(-45.0 + 90.0 * i / arc)
			var a1 := az + deg_to_rad(-45.0 + 90.0 * (i + 1) / arc)
			var o0 := center + Vector3(cos(a0) * r, y - center.y, sin(a0) * r)
			var o1 := center + Vector3(cos(a1) * r, y - center.y, sin(a1) * r)
			var i0 := center + Vector3(cos(a0) * (r - 3.0), y - center.y, sin(a0) * (r - 3.0))
			var i1 := center + Vector3(cos(a1) * (r - 3.0), y - center.y, sin(a1) * (r - 3.0))
			_box(steel, (o0 + o1 + i0 + i1) * 0.25, Vector3((o1 - o0).length() * 0.5 + 0.05, 0.15, 1.5),
				Basis.looking_at((i0 - o0).normalized(), Vector3.UP).orthonormalized())
			_beam(rail, o0 + Vector3.UP * 1.1, o1 + Vector3.UP * 1.1, 0.07)
			_beam(steel, o0, Vector3(o0.x, 0.0, o0.z), 0.25)
			if i % 2 == 0:
				_beam(rail, o0, o0 + Vector3.UP * 1.1, 0.06)


## Bâche claire accrochée au bas de la brèche (planche : toile qui pend sur la charpente), ondulée.
func _build_tarp(center: Vector3, radius: float) -> void:
	var br: Dictionary = cfg.get("breach", {})
	if br.is_empty():
		return
	var st := _st("tarp")
	var az := deg_to_rad(float(br.get("azimuth", -20.0)) - 8.0)
	var top_el := deg_to_rad(float(br.get("min_el", 4.0)) + 7.0)   # drapée sur le bas de la brèche
	var cols := 8
	var rows := 6
	var width := deg_to_rad(11.0)
	var pts := []
	for j in rows + 1:
		var row := []
		for i in cols + 1:
			var a := az - width * 0.5 + width * i / cols
			var drop := float(j) / rows
			var el := top_el - drop * deg_to_rad(16.0)
			var r := radius + 0.25 + 0.9 * sin(float(i) * 1.7 + float(j) * 0.8) * drop + drop * 1.6
			var p := center + Vector3(cos(a) * cos(el), sin(el), sin(a) * cos(el)) * r
			p.y -= drop * drop * 1.5 * (0.6 + 0.4 * sin(float(i) * 0.9))
			row.append(p)
		pts.append(row)
	for j in rows:
		for i in cols:
			if j == rows - 1 and (i * 7) % 3 == 0:
				continue   # bas déchiré
			_quad(st, pts[j][i], pts[j][i + 1], pts[j + 1][i + 1], pts[j + 1][i])


## Base du dôme : anneau de bâtiments bas en béton (planche : soubassement continu à galerie et garde-corps jaune,
## portes, bouches, conduites, lampes), percé au sud par le porche « 12 ».
func _build_dome_base(center: Vector3, radius: float) -> void:
	var c := _st("concrete")
	var rail := _st("rail")
	var dark := _st("dark")
	var steel := _st("steel")
	var ground_r := sqrt(maxf(radius * radius - center.y * center.y, 1.0))
	var h := float(cfg.get("base_height", 7.0))
	var depth := float(cfg.get("base_depth", 4.0))
	var seg := 56
	var floor_c := Vector3(center.x, 0.0, center.z)
	var r0 := ground_r - 1.0
	var r1 := ground_r + depth
	if _build_socle_modules(floor_c, r1, h):
		_build_porch(floor_c, r1, h)
		return
	for i in seg:
		var a0 := TAU * i / seg
		var a1 := TAU * (i + 1) / seg
		var am := (a0 + a1) * 0.5
		var d := Vector3(cos(am), 0, sin(am))
		var basis := Basis(Vector3.UP, -am + PI * 0.5)
		var w := (r1 + 0.1) * TAU / seg * 0.5 + 0.05
		var tone := Color.WHITE * (0.88 + 0.12 * _hash(i * 0.73))
		_box(c, floor_c + d * ((r0 + r1) * 0.5) + Vector3(0, h * 0.5, 0), Vector3(w, h * 0.5, (r1 - r0) * 0.5), basis, tone)
		# corniche, garde-corps de la galerie
		_box(c, floor_c + d * (r1 + 0.15) + Vector3(0, h - 0.2, 0), Vector3(w, 0.2, 0.3), basis, tone * 0.9)
		var p0 := floor_c + Vector3(cos(a0), 0, sin(a0)) * (r1 - 0.3) + Vector3(0, h, 0)
		var p1 := floor_c + Vector3(cos(a1), 0, sin(a1)) * (r1 - 0.3) + Vector3(0, h, 0)
		_beam(rail, p0 + Vector3.UP * 1.05, p1 + Vector3.UP * 1.05, 0.07)
		_beam(rail, p0 + Vector3.UP * 0.5, p1 + Vector3.UP * 0.5, 0.05)
		_beam(rail, p0, p0 + Vector3.UP * 1.05, 0.06)
		# façade : une travée sur deux a une porte ou une grille, conduite horizontale, lampe de temps en temps
		var face := floor_c + d * (r1 + 0.04)
		var kind := i % 4
		if kind == 1:
			_box(dark, face + Vector3(0, 1.4, 0), Vector3(1.1, 1.4, 0.05), basis)
			_box(_st("hazard"), face + Vector3(0, 2.95, 0.02 * 0), Vector3(1.3, 0.12, 0.06), basis)
		elif kind == 3:
			_box(steel, face + Vector3(0, 3.6, 0), Vector3(1.2, 0.8, 0.06), basis)
			for k in 4:
				_box(dark, face + basis * Vector3(0, 3.2 + k * 0.22, 0.04), Vector3(1.1, 0.05, 0.03), basis)
		_beam(steel, face + basis * Vector3(-w, 5.4, 0.25), face + basis * Vector3(w, 5.4, 0.25), 0.22)
		if i % 7 == 0:
			_lamp_mesh(face + Vector3(0, 4.6, 0) + d * 0.2)
	_build_porch(floor_c, r1, h)


# --- Porche, annexes, portail -----------------------------------------------------------------------------------

const SOCLE_MODULES := ["res://assets/models/environment/radome/env_radome_socle_a.glb",
	"res://assets/models/environment/radome/env_radome_socle_b.glb"]
## Matériau du jeu pour chaque matériau des modules Blender (tools/blender/radome/build_socle.py).
const MODULE_MATS := {"beton": "concrete", "acier": "steel", "garde_corps": "rail", "sombre": "dark", "lampe": "lamp",
	"signal": "hazard", "fut": "barrel", "parabole": "dish", "roche": "rock", "herbe": "grass", "neige": "snow"}
const MODELS := "res://assets/models/environment/radome/"
## Taille de référence des annexes modélisées (tools/blender/radome/build_annexe.py) : le jeu étire à la taille des données.
const ANNEX_NOMINAL := [Vector3(14.0, 7.0, 10.0), Vector3(12.0, 6.0, 10.0)]
const ANNEX_FILES := ["env_radome_annexe_gauche.glb", "env_radome_annexe_droite.glb"]


## Maillages d'un GLB de module par nom de matériau (nœud « <préfixe><matériau> »), avec leur transformation.
static func module_meshes(path: String) -> Dictionary:
	var out := {}
	if not ResourceLoader.exists(path):
		return out
	var inst := (load(path) as PackedScene).instantiate()
	for mi: MeshInstance3D in inst.find_children("*", "MeshInstance3D", true, false):
		out[str(mi.name)] = {"mesh": mi.mesh, "xf": mi.transform}
	inst.free()
	return out


## Pose un module (chaque maillage avec le matériau du jeu de son matériau Blender) à `xf`.
func _place_module(path: String, prefix: String, xf: Transform3D, node_name: String) -> bool:
	var meshes := module_meshes(path)
	if meshes.is_empty():
		return false
	var root := Node3D.new()
	root.name = node_name
	root.transform = xf
	add_child(root)
	for key: String in meshes:
		var mi := MeshInstance3D.new()
		mi.name = key
		mi.mesh = meshes[key]["mesh"]
		mi.transform = meshes[key]["xf"]
		mi.material_override = _mats.get(MODULE_MATS.get(key.trim_prefix(prefix), "concrete"), _mats["concrete"])
		root.add_child(mi)
	return true


## Annexes modélisées (séance 3) : même place et même orientation que le blocage, étirées à la taille des données.
func _build_annex_modules() -> bool:
	var r := float(layout["play_radius"])
	var index := 0
	for a: Dictionary in layout["annexes"]:
		if index >= ANNEX_FILES.size():
			break
		var s: Array = a.get("size", [12.0, 6.0, 10.0])
		var size := Vector3(float(s[0]), float(s[1]), float(s[2]))
		var ang := float(a.get("angle", 0.0))
		var d := RadomeLayout.dir(ang) * float(a.get("distance", r + 10.0))
		# façade (+Z du module) tournée vers le centre de la piste, comme sur la planche (elle regardait dehors)
		var basis := Basis(Vector3.UP, -deg_to_rad(ang) - PI * 0.5).scaled_local(size / (ANNEX_NOMINAL[index] as Vector3))
		if not _place_module(MODELS + ANNEX_FILES[index], "annexe_", Transform3D(basis, Vector3(d.x, 0, d.y)),
				"Annexe%d" % index):
			return false
		var face := basis * Vector3(0, 0, (ANNEX_NOMINAL[index] as Vector3).z * 0.5 + 0.6)
		var light := OmniLight3D.new()
		light.position = Vector3(d.x, 3.0, d.y) + face
		light.light_color = Color(1.0, 0.86, 0.62)
		light.light_energy = 0.8
		light.omni_range = 6.0
		add_child(light)
		index += 1
	return index > 0


## Intérieur de la brèche modélisé (séance 3) : antenne radar, étages, escaliers, tourné vers l'azimut de la brèche.
func _build_breach_module(center: Vector3) -> bool:
	var br: Dictionary = cfg.get("breach", {})
	if br.is_empty():
		return false
	var az := deg_to_rad(float(br.get("azimuth", 0.0)))
	var d := Vector3(cos(az), 0, sin(az))
	var basis := Basis(Vector3.UP.cross(d).normalized(), Vector3.UP, d)
	return _place_module(MODELS + "env_radome_breche.glb", "breche_", Transform3D(basis, Vector3(center.x, 0, center.z)),
		"Breche")


## Fond de montagnes modélisé (séance 3) : anneau de relief à crêtes d'érosion.
func _build_mountain_module() -> bool:
	var meshes := module_meshes(MODELS + "env_radome_montagnes.glb")
	if not meshes.has("montagnes"):
		return false
	var mi := MeshInstance3D.new()
	mi.name = "Montagnes"
	mi.mesh = meshes["montagnes"]["mesh"]
	mi.material_override = _mats["mountain"]
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var sc: Array = cfg.get("mountain_scale", [1.25, 0.55])
	mi.scale = Vector3(float(sc[0]), float(sc[1]), float(sc[0]))
	add_child(mi)
	return true


## Rochers, touffes d'herbe et plaques de neige semés hors de la piste (séance 3), par hachage déterministe :
## plus denses au pied du muret et au sud (premier plan de la caméra), jamais sur le dôme ni les annexes.
## Un MultiMesh par modèle. `decor_detail > nature` : {rocks, tufts, snow, outer}.
func _build_nature_modules() -> bool:
	var meshes := module_meshes(MODELS + "env_radome_nature.glb")
	if meshes.is_empty():
		return false
	var nat: Dictionary = cfg.get("nature", {})
	var wall := float(layout["play_radius"]) + 1.4
	var outer := float(nat.get("outer", 80.0))
	var dome := dome_spec()
	var dome_c := Vector2(0.0, float(dome.get("center_z", -55.0)))
	var dome_keep := sqrt(maxf(pow(float(dome.get("radius", 23.0)), 2.0) - pow(float(dome.get("center_y", 8.0)), 2.0), 1.0)) \
		+ float(cfg.get("base_depth", 4.0)) + 1.5
	var groups := {"rocher_": int(nat.get("rocks", 70)), "touffe_": int(nat.get("tufts", 700)), "neige_": int(nat.get("snow", 120))}
	var boulders := int(nat.get("boulders", 0))   # gros blocs du premier plan (planche), au pied du muret sud
	var seed := 0
	for prefix: String in groups:
		var names: Array = meshes.keys().filter(func(k: String) -> bool: return k.begins_with(prefix))
		names.sort()
		if names.is_empty():
			continue
		var per: Dictionary = {}
		for nm: String in names:
			per[nm] = []
		var count: int = groups[prefix]
		var placed := 0
		var tries := 0
		while placed < count and tries < count * 6:
			tries += 1
			seed += 1
			var h1 := _hash(seed * 1.17 + prefix.length())
			var h2 := _hash(seed * 2.31 + 0.5)
			var h3 := _hash(seed * 3.77 + 0.25)
			# la moitié au pied du muret, le reste plus loin ; biais vers le sud (premier plan)
			var dist := wall + (2.5 * h2 if h3 < 0.5 else 2.5 + (outer - wall) * h2 * h2)
			var ang := TAU * h1
			if h3 > 0.75:
				ang = deg_to_rad(20.0 + 140.0 * h1)
			var p := Vector2(cos(ang) * dist, sin(ang) * dist)
			if p.distance_to(dome_c) < dome_keep or _near_annex(p):
				continue
			var nm: String = names[int(_hash(seed * 5.3) * names.size()) % names.size()]
			if prefix == "rocher_" and placed < boulders:
				# premier plan : arc sud du muret, blocs plus gros, à moitié enterrés
				ang = deg_to_rad(55.0 + 70.0 * h1)
				dist = wall + 1.0 + 4.0 * h2
				p = Vector2(cos(ang) * dist, sin(ang) * dist)
				if _near_annex(p):
					continue
			var scale := 0.6 + 1.6 * pow(_hash(seed * 7.1), 2.0)
			if prefix == "rocher_" and placed < boulders:
				scale = 1.6 + 1.4 * _hash(seed * 7.1)
			if prefix == "touffe_":
				scale = 0.45 + 0.5 * _hash(seed * 7.1)
			elif prefix == "neige_":
				scale = 0.3 + 0.45 * _hash(seed * 7.1)
			var basis := Basis(Vector3.UP, TAU * _hash(seed * 9.7)).scaled(Vector3.ONE * scale)
			(per[nm] as Array).append(Transform3D(basis, Vector3(p.x, 0.0, p.y)))
			placed += 1
		for nm: String in per:
			var xfs: Array = per[nm]
			if xfs.is_empty():
				continue
			var mm := MultiMesh.new()
			mm.transform_format = MultiMesh.TRANSFORM_3D
			mm.use_colors = prefix == "touffe_"
			mm.mesh = meshes[nm]["mesh"]
			mm.instance_count = xfs.size()
			for k in xfs.size():
				mm.set_instance_transform(k, (xfs[k] as Transform3D) * (meshes[nm]["xf"] as Transform3D))
				if mm.use_colors:
					# herbe : de la paille claire à l'olive sombre, d'une touffe à l'autre
					var t := _hash(k * 3.3 + nm.length())
					mm.set_instance_color(k, Color(0.38, 0.37, 0.33).lerp(Color(0.5, 0.49, 0.44), t).lerp(Color(0.31, 0.32, 0.29), _hash(k * 1.9) * 0.5))
			var mmi := MultiMeshInstance3D.new()
			mmi.name = "Nature_" + nm
			mmi.multimesh = mm
			mmi.material_override = _mats[{"rocher_": "rock", "touffe_": "grass", "neige_": "snow"}[prefix]]
			if prefix != "rocher_":
				mmi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			add_child(mmi)
	return true


func _near_annex(p: Vector2) -> bool:
	var r := float(layout["play_radius"])
	for a: Dictionary in layout["annexes"]:
		var d := RadomeLayout.dir(float(a.get("angle", 0.0))) * float(a.get("distance", r + 10.0))
		var s: Array = a.get("size", [12.0, 6.0, 10.0])
		if p.distance_to(d) < maxf(float(s[0]), float(s[2])) * 0.75 + 2.0:
			return true
	return false
const SOCLE_WIDTH := 6.0
const SOCLE_HEIGHT := 7.0


## Anneau de soubassement en modules modélisés dans Blender (séance 2 du chantier, 2026-11-26) : chaque pan est
## tourné vers l'extérieur, étiré pour fermer l'anneau, variante A (porte) ou B (grilles) par hachage ; le pan du
## porche (sud) est laissé vide. Un MultiMesh par variante et par matériau. Faux si les GLB manquent (repli en boîtes).
func _build_socle_modules(floor_c: Vector3, ring_r: float, h: float) -> bool:
	var variants: Array = []
	for path: String in SOCLE_MODULES:
		if not ResourceLoader.exists(path):
			return false
		var inst := (load(path) as PackedScene).instantiate()
		var meshes := {}
		for mi: MeshInstance3D in inst.find_children("*", "MeshInstance3D", true, false):
			var key := mi.name.trim_prefix("socle_")
			meshes[key] = {"mesh": mi.mesh, "xf": mi.transform}
		inst.free()
		variants.append(meshes)
	var n := maxi(int(round(TAU * ring_r / SOCLE_WIDTH)), 8)
	var sx := TAU * ring_r / n / SOCLE_WIDTH
	var sy := h / SOCLE_HEIGHT
	var per_variant: Array = [[], []]
	for i in n:
		var a := TAU * (i + 0.5) / n
		if absf(wrapf(rad_to_deg(a) - 90.0, -180.0, 180.0)) < 9.0:
			continue   # place du porche
		var d := Vector3(cos(a), 0, sin(a))
		var basis := Basis(d.cross(Vector3.UP).normalized() * -1.0, Vector3.UP, d).scaled_local(Vector3(sx, sy, 1.0))
		per_variant[0 if _hash(i * 1.37) < 0.4 else 1].append(Transform3D(basis, floor_c + d * ring_r))
	for v in variants.size():
		var xfs: Array = per_variant[v]
		if xfs.is_empty():
			continue
		for key: String in variants[v]:
			var mm := MultiMesh.new()
			mm.transform_format = MultiMesh.TRANSFORM_3D
			mm.mesh = variants[v][key]["mesh"]
			mm.instance_count = xfs.size()
			for k in xfs.size():
				mm.set_instance_transform(k, (xfs[k] as Transform3D) * (variants[v][key]["xf"] as Transform3D))
			var mmi := MultiMeshInstance3D.new()
			mmi.name = "Socle_%d_%s" % [v, key]
			mmi.multimesh = mm
			mmi.material_override = _mats.get(MODULE_MATS.get(key, "concrete"), _mats["concrete"])
			add_child(mmi)
	return true


## Porche « 12 » au sud de l'anneau de base, face à la piste : avancée en béton, grande porte grillagée, cadre jaune et
## noir, numéro peint, lampe au-dessus de la porte.
func _build_porch(floor_c: Vector3, ring_r: float, h: float) -> void:
	var c := _st("concrete")
	var dark := _st("dark")
	var steel := _st("steel")
	var hazard := _st("hazard")
	var front := floor_c.z + ring_r + 0.4   # au ras de la piste (planche), jamais au-dessus du muret
	var body := Vector3(16.0, h + 0.6, 3.0)
	_box(c, Vector3(floor_c.x, body.y * 0.5, front - body.z * 0.5), body * 0.5)
	_box(c, Vector3(floor_c.x, body.y + 0.25, front - body.z * 0.5 + 0.3), Vector3(body.x * 0.5 + 0.3, 0.25, body.z * 0.5 + 0.3),
		Basis.IDENTITY, Color(0.8, 0.8, 0.8))
	var door := Vector2(7.0, 4.6)
	_box(dark, Vector3(floor_c.x, door.y * 0.5, front - 0.05), Vector3(door.x * 0.5, door.y * 0.5, 0.08))
	for i in 18:
		var x := floor_c.x - door.x * 0.5 + door.x * (i + 0.5) / 18.0
		_box(steel, Vector3(x, door.y * 0.5, front + 0.05), Vector3(0.05, door.y * 0.5, 0.05))
	for k in 6:
		_box(steel, Vector3(floor_c.x, door.y * (k + 0.5) / 6.0, front + 0.08), Vector3(door.x * 0.5, 0.04, 0.04))
	for side: float in [-1.0, 1.0]:
		_box(hazard, Vector3(floor_c.x + side * (door.x * 0.5 + 0.35), door.y * 0.5, front + 0.1), Vector3(0.3, door.y * 0.5, 0.12))
	_box(hazard, Vector3(floor_c.x, door.y + 0.2, front + 0.1), Vector3(door.x * 0.5 + 0.65, 0.2, 0.12))
	# seuil strié devant la porte
	_box(hazard, Vector3(floor_c.x, 0.03, front + 0.4), Vector3(door.x * 0.5, 0.03, 0.35))
	var label := Label3D.new()
	label.name = "Numero12"
	label.text = "12"
	label.font_size = 300
	label.outline_size = 0
	label.pixel_size = 0.01
	label.modulate = Color(0.8, 0.79, 0.74, 0.9)
	label.shaded = true
	label.position = Vector3(floor_c.x + door.x * 0.5 + 2.6, 3.1, front + 0.03)
	add_child(label)
	_lamp(Vector3(floor_c.x, door.y + 0.8, front))


func _build_annexes() -> void:
	var r := float(layout["play_radius"])
	var c := _st("concrete")
	var dark := _st("dark")
	var steel := _st("steel")
	var index := 0
	for a: Dictionary in layout["annexes"]:
		var s: Array = a.get("size", [12.0, 6.0, 10.0])
		var size := Vector3(float(s[0]), float(s[1]), float(s[2]))
		var ang := float(a.get("angle", 0.0))
		var d := RadomeLayout.dir(ang) * float(a.get("distance", r + 10.0))
		var basis := Basis(Vector3.UP, -deg_to_rad(ang) + PI * 0.5)
		var o := Vector3(d.x, 0, d.y)
		_box(c, o + Vector3(0, size.y * 0.5, 0), size * 0.5, basis)
		# Acrotère, bouches d'aération, porte, fenêtres, échelle
		_box(c, o + Vector3(0, size.y + 0.3, 0), Vector3(size.x * 0.5 + 0.15, 0.3, size.z * 0.5 + 0.15), basis,
			Color(0.82, 0.82, 0.82))
		_box(c, o + basis * Vector3(size.x * 0.2, size.y + 0.9, -size.z * 0.15), Vector3(1.4, 0.6, 1.0), basis)
		_box(steel, o + basis * Vector3(-size.x * 0.25, size.y + 0.7, size.z * 0.1), Vector3(0.6, 0.5, 0.6), basis)
		var face := basis * Vector3(0, 0, size.z * 0.5 + 0.06)
		_box(dark, o + face + basis * Vector3(-size.x * 0.2, 1.3, 0), Vector3(1.0, 1.3, 0.05), basis)
		_box(steel, o + face + basis * Vector3(size.x * 0.22, 1.6, 0), Vector3(1.6, 1.0, 0.05), basis)
		for k in 3:
			_box(dark, o + face + basis * Vector3(-size.x * 0.4 + k * 1.4, size.y * 0.7, 0), Vector3(0.45, 0.35, 0.04), basis)
		var lx := o + face + basis * Vector3(size.x * 0.45, 0, 0.3)
		for side: float in [-0.3, 0.3]:
			_beam(_st("rail"), lx + basis * Vector3(side, 0, 0), lx + basis * Vector3(side, size.y + 1.0, 0), 0.06)
		for k in int(size.y / 0.4):
			_beam(_st("rail"), lx + basis * Vector3(-0.3, 0.3 + k * 0.4, 0), lx + basis * Vector3(0.3, 0.3 + k * 0.4, 0), 0.04)
		# conduites horizontales le long de la façade, climatiseurs et garde-corps sur le toit (planche)
		_beam(steel, o + face + basis * Vector3(-size.x * 0.5, size.y * 0.55, 0.35), o + face + basis * Vector3(size.x * 0.5, size.y * 0.55, 0.35), 0.22)
		_beam(steel, o + face + basis * Vector3(-size.x * 0.5, size.y * 0.47, 0.35), o + face + basis * Vector3(size.x * 0.1, size.y * 0.47, 0.35), 0.14)
		for k in 3:
			_box(steel, o + basis * Vector3(-size.x * 0.3 + k * size.x * 0.25, size.y + 0.75, -size.z * 0.3), Vector3(0.9, 0.45, 0.7), basis)
		for side: float in [-1.0, 1.0]:
			var e0 := o + basis * Vector3(-size.x * 0.5, size.y + 1.6, side * size.z * 0.5)
			var e1 := o + basis * Vector3(size.x * 0.5, size.y + 1.6, side * size.z * 0.5)
			_beam(_st("rail"), e0, e1, 0.06)
		_box(_st("hazard"), o + face + basis * Vector3(-size.x * 0.2, 2.75, 0.02), Vector3(1.2, 0.1, 0.05), basis)
		if index == 0:
			_build_mast(o + basis * Vector3(-size.x * 0.3, size.y, 0), basis)
		else:
			_build_barrels(o + face + basis * Vector3(-size.x * 0.1, 0, 1.4), basis)
		_lamp(o + face + basis * Vector3(-size.x * 0.2, 2.9, 0.2))
		index += 1


## Mât d'antennes en treillis et parabole (planche : annexe de gauche).
func _build_mast(base: Vector3, basis: Basis) -> void:
	var steel := _st("steel")
	var h := float(cfg.get("mast_height", 14.0))
	var w := 0.7
	var corners := [Vector3(-w, 0, -w), Vector3(w, 0, -w), Vector3(w, 0, w), Vector3(-w, 0, w)]
	for i in 4:
		var a: Vector3 = corners[i]
		var b: Vector3 = corners[(i + 1) % 4]
		_beam(steel, base + a, base + a * 0.35 + Vector3.UP * h, 0.1)
		for k in 6:
			var y0 := h * k / 6.0
			var y1 := h * (k + 1) / 6.0
			var s0 := 1.0 - 0.65 * y0 / h
			var s1 := 1.0 - 0.65 * y1 / h
			_beam(steel, base + a * s0 + Vector3.UP * y0, base + b * s1 + Vector3.UP * y1, 0.05)
	_beam(steel, base + Vector3.UP * h, base + Vector3.UP * (h + 3.0), 0.08)
	_beam(steel, base + Vector3(0, h - 1.0, 0), base + basis * Vector3(1.2, h - 1.0, 0), 0.05)
	# Parabole : calotte tournée vers le ciel du sud
	var dish := _st("dish")
	var dc := base + basis * Vector3(3.0, 1.6, 2.0)
	var axis := (basis * Vector3(0.0, 0.8, 1.0)).normalized()
	var x := axis.cross(Vector3.UP).normalized()
	var y := axis.cross(x)
	var seg := 16
	var rr := 1.4
	for i in seg:
		var a0 := TAU * i / seg
		var a1 := TAU * (i + 1) / seg
		var p0 := dc + (x * cos(a0) + y * sin(a0)) * rr
		var p1 := dc + (x * cos(a1) + y * sin(a1)) * rr
		_tri(dish, dc - axis * 0.5, p0, p1)
		_tri(dish, dc - axis * 0.5, p1, p0)
	_beam(steel, dc - axis * 0.5, dc - axis * 0.5 - Vector3.UP * 1.6, 0.12)


func _build_barrels(at: Vector3, basis: Basis) -> void:
	var st := _st("barrel")
	for i in 6:
		var p := at + basis * Vector3((i % 3) * 0.75, 0, (i / 3) * 0.75)
		_cylinder(st, p, 0.3, 0.9, 10)
	_box(_st("steel"), at + basis * Vector3(2.8, 0.5, 0.2), Vector3(0.6, 0.5, 0.6), basis)


func _build_gate() -> void:
	var gate: Dictionary = layout["gate"]
	if gate.is_empty():
		return
	var r := float(layout["play_radius"])
	var d := RadomeLayout.dir(float(gate.get("angle", 90.0)))
	var width := float(gate.get("width", 8.0))
	var height := float(gate.get("height", 5.0))
	var tangent := Vector2(-d.y, d.x)
	for side: float in [-1.0, 1.0]:
		var p := d * (r + 2.5) + tangent * side * (width * 0.5 + 0.6)
		_box(_st("concrete"), Vector3(p.x, height * 0.35, p.y), Vector3(0.6, height * 0.35, 0.6))
		_box(_st("hazard"), Vector3(p.x, height * 0.7 + 0.4, p.y), Vector3(0.45, 0.4, 0.45))


## Projecteurs du bord de piste (audit AAA 2026-12-09, constat 6) : mâts posés derrière le muret aux angles de
## `floodlights.angles` (degrés, 0 = est, 90 = sud ; entre les portes), tête émissive tournée vers la piste et lumière
## « Projecteur<n> » sans ombre au-dessus du bord. Énergie, couleur et portée : `arena_radome.json > look_aaa >
## accent_*` (posées par radome_look.gd). Hors collision : mâts dans les SurfaceTool du décor (aucun appel de dessin en
## plus), lumières seules ajoutées.
func _build_floodlights() -> void:
	var fl: Dictionary = cfg.get("floodlights", {})
	if fl.is_empty():
		return
	var r := float(layout["play_radius"])
	var h := float(fl.get("height", 4.2))
	var out := float(fl.get("offset", 1.2))
	var n := 0
	for a: Variant in fl.get("angles", []):
		var d := RadomeLayout.dir(float(a))
		var foot := Vector3(d.x, 0.0, d.y) * (r + out)
		_box(_st("steel"), foot + Vector3(0, h * 0.5, 0), Vector3(0.09, h * 0.5, 0.09))
		_box(_st("concrete"), foot + Vector3(0, 0.2, 0), Vector3(0.35, 0.2, 0.35))
		var head := foot + Vector3(0, h, 0) - Vector3(d.x, 0, d.y) * 0.35
		var basis := Basis(Vector3.UP, atan2(d.x, d.y))
		_box(_st("steel"), head + Vector3(0, 0.05, 0), Vector3(0.5, 0.18, 0.2), basis)
		_box(_st("lamp"), head - Vector3(0, 0.15, 0) - Vector3(d.x, 0, d.y) * 0.05, Vector3(0.42, 0.04, 0.16), basis)
		n += 1
		var l := OmniLight3D.new()
		l.name = "Projecteur%d" % n
		l.light_color = Color(1.0, 0.9, 0.75)
		l.light_energy = 2.0
		l.omni_range = 10.0
		l.omni_attenuation = float(fl.get("attenuation", 1.0))
		l.light_specular = float(fl.get("specular", 0.2))
		l.shadow_enabled = false
		add_child(l)
		l.position = foot + Vector3(0, h - float(fl.get("light_drop", 0.6)), 0) - Vector3(d.x, 0, d.y) * float(fl.get("light_inward", 1.6))


## Applique murale sans lumière dynamique (budget) : boîtier émissif seulement.
func _lamp_mesh(at: Vector3) -> void:
	_box(_st("lamp"), at, Vector3(0.3, 0.07, 0.14))


func _lamp(at: Vector3) -> void:
	var light := OmniLight3D.new()
	light.position = at + Vector3(0, 0, 0.6)
	light.light_color = Color(1.0, 0.86, 0.62)
	light.light_energy = 0.9
	light.omni_range = 6.0
	light.shadow_enabled = false
	add_child(light)
	var bulb := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = Vector3(0.6, 0.12, 0.25)
	bulb.mesh = box
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(1.0, 0.92, 0.75)
	m.emission_enabled = true
	m.emission = Color(1.0, 0.88, 0.65)
	m.emission_energy_multiplier = 2.5
	bulb.material_override = m
	bulb.position = at + Vector3(0, 0, 0.15)
	add_child(bulb)


# --- Sol, rochers, montagnes ------------------------------------------------------------------------------------

func _build_ground() -> void:
	var tundra := MeshInstance3D.new()
	tundra.name = "Tundra"
	var plane := PlaneMesh.new()
	plane.size = Vector2(900, 900)
	tundra.mesh = plane
	var m := ShaderMaterial.new()
	m.shader = TUNDRA_SHADER
	tundra.material_override = textured(m, "tundra", 7.0)
	tundra.position = Vector3(0, -0.01, 0)
	add_child(tundra)
	# Lac au nord-ouest (planche : eau froide entre les montagnes)
	var lake := MeshInstance3D.new()
	lake.name = "Lake"
	var lp := PlaneMesh.new()
	lp.size = Vector2(260, 120)
	lake.mesh = lp
	lake.material_override = _std(Color(0.42, 0.5, 0.58), 0.08, 0.0)
	lake.position = Vector3(-180, 0.02, -200)
	lake.rotation.y = 0.4
	add_child(lake)


## Rochers hors de la piste : surtout au sud (premier plan de la caméra) ; positions par hachage, jamais sur la piste.
func _build_rocks() -> void:
	var st := _st("rock")
	var r := float(layout["play_radius"])
	var count := int(cfg.get("rocks", 40))
	var base := geodesic(1)
	for i in count:
		var ang := deg_to_rad(40.0 + 100.0 * _hash(i * 1.31)) if i % 3 != 0 else TAU * _hash(i * 2.7)
		var dist := r + 3.0 + 22.0 * _hash(i * 3.17)
		var center := Vector3(cos(ang) * dist, 0, sin(ang) * dist)
		if Vector2(center.x, center.z - float(dome_spec().get("center_z", -55.0))).length() < float(dome_spec().get("radius", 23.0)) + 8.0:
			continue
		var size := 0.5 + 1.8 * pow(_hash(i * 5.03), 2.0)
		var squash := Vector3(1.0 + 0.6 * _hash(i * 0.7), 0.55 + 0.3 * _hash(i * 1.9), 1.0 + 0.5 * _hash(i * 2.3)) * size
		for t: Array in base["tris"]:
			var pts := []
			for v: Vector3 in t:
				var bump := 0.8 + 0.4 * _hash(v.x * 13.0 + v.y * 7.0 + v.z * 3.0 + i)
				pts.append(center + Vector3(v.x * squash.x, maxf(v.y, -0.2) * squash.y, v.z * squash.z) * bump)
			_tri(st, pts[0], pts[1], pts[2])


## Chaîne de montagnes enneigées en anneau lointain (planche : sommets blancs, vallée, lac) : grille polaire déformée
## (crêtes par somme de sinus et pics par hachage), plus haute au fond qu'au premier plan.
func _build_mountains() -> void:
	var st := _st("mountain")
	var cols := int(cfg.get("mountain_peaks", 48)) * 4
	var rows := 10
	var inner := float(cfg.get("mountain_inner", 320.0))
	var depth := 380.0
	var grid := []
	for j in rows + 1:
		var row := []
		var v := float(j) / rows
		for i in cols + 1:
			var a := TAU * i / cols
			var ridge := 0.55 + 0.25 * sin(a * 3.0 + 1.3) + 0.2 * sin(a * 7.0 + 0.4) + 0.15 * sin(a * 17.0)
			var peak := pow(_hash(floor(float(i) / 4.0) * 1.7 + 0.3), 2.0)
			var hgt := (55.0 + 110.0 * ridge + 90.0 * peak) * pow(sin(v * PI), 0.8) * (0.85 + 0.3 * _hash(i * 0.37 + j * 3.1))
			var rr := inner + depth * v + 25.0 * sin(a * 5.0 + v * 3.0)
			row.append(Vector3(cos(a) * rr, hgt - 2.0, sin(a) * rr))
		grid.append(row)
	for j in rows:
		for i in cols:
			_quad(st, grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i])


## Lumière chaude à l'intérieur du dôme, derrière la brèche (planche : étages éclairés).
func _build_dome_light() -> void:
	var dome := dome_spec()
	var br: Dictionary = cfg.get("breach", {})
	if br.is_empty():
		return
	var az := deg_to_rad(float(br.get("azimuth", 0.0)))
	var r := float(dome.get("radius", 23.0)) * 0.55
	var light := OmniLight3D.new()
	light.name = "DomeInterior"
	light.position = Vector3(cos(az) * r, 12.0, float(dome.get("center_z", -55.0)) + sin(az) * r)
	light.light_color = Color(1.0, 0.82, 0.6)
	light.light_energy = 4.0
	light.omni_range = 30.0
	light.shadow_enabled = false
	add_child(light)
	# projecteurs de chantier sur les étages (planche : intérieur éclairé, chaud), visibles par la brèche
	for k in 3:
		var spot := OmniLight3D.new()
		spot.name = "DomeWorkLamp%d" % k
		var aa := az + deg_to_rad(-25.0 + 25.0 * k)
		var rr := float(dome.get("radius", 23.0)) * 0.7
		spot.position = Vector3(cos(aa) * rr, 9.5 + 7.0 * k, float(dome.get("center_z", -55.0)) + sin(aa) * rr)
		spot.light_color = Color(1.0, 0.8, 0.55)
		spot.light_energy = 2.5
		spot.omni_range = 12.0
		spot.shadow_enabled = false
		add_child(spot)
