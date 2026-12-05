extends "res://src/levels/arena/arena_cour.gd"
## Décor du hub « Parvis des Astres » (refonte du 2026-11-15, demande de Juan David : plus d'espace en briques).
## Référence qui fait foi : `design/art/PNG/hub_concept.png` — parvis gothique de nuit, dalles sombres et mouillées
## parcourues de fêlures froides, galeries à arcades, grand escalier vers un portail circulaire brisé, bannières
## rouge sombre, lanternes, coin d'entraînement sous un auvent (mannequins, cibles, râtelier), astrolabe et îles au loin.
## Réutilise le kit de la Cour des Astres Morts (colonnes, arcs, balustrades, bannières, candélabres, astrolabe,
## lointain) ; présentation seulement : les collisions de l'aire de jeu restent celles du hub (`hub.gd`), seuls les
## meubles des stations ont une boîte de collision pour qu'on ne les traverse pas.
## Aire de jeu : x ∈ [-15, 15], z ∈ [-10, 10] ; la caméra regarde le nord (le portail) au départ.

const PORTAL_SHADER := preload("res://assets/shaders/hub_portal.gdshader")
const SKY := preload("res://assets/shaders/arena_ciel.gdshader")
## Flux à graine fixe : le parvis a toujours les mêmes fêlures (hasard cosmétique, aucun effet sur une partie)
const GameRng := preload("res://src/core/game_rng.gd")

const HALF := Vector2(15.0, 10.0)   # demi-aire de jeu (x, z)
const SIDE_IN := 16.2               # nu des colonnes des galeries est et ouest
const SOUTH_IN := 11.6              # nu des colonnes de la galerie sud
const HUB_BAY := 4.5                # entraxe des colonnes
const HUB_COL_H := 5.2              # hauteur des colonnes (naissance des arcs)
const HUB_GF := 0.4                 # sol des galeries
const TERRACE := 2.0                # hauteur de la terrasse du portail
const STAIR_TOP := -14.2            # haut du grand escalier (z)
const PORTAL_Z := -19.0
## Rayon du portail circulaire : 3,5 m depuis l'avis extérieur du 2026-12-05 (5,4 avant : l'anneau bleu attirait
## l'œil avant les stations). Épaisseurs des claveaux et lumière réduites dans la même proportion.
const PORTAL_R := 3.5
const PORTAL_K := PORTAL_R / 5.4
## Couleur froide du portail et des fêlures (référence : lueur cyan pâle ; aucune couleur de combat dans le hub)
const COLD := Color(0.45, 0.85, 1.0)

var _wood: StandardMaterial3D
var _straw: StandardMaterial3D
var _slate: StandardMaterial3D
var _glow: StandardMaterial3D


## Environnement de nuit commun avec la Cour des Astres Morts (valeurs de `arena_look.gd`).
static func night_environment() -> Environment:
	var env := Environment.new()
	var sky_mat := ShaderMaterial.new()
	sky_mat.shader = SKY
	var s := Sky.new()
	s.sky_material = sky_mat
	s.process_mode = Sky.PROCESS_MODE_QUALITY
	env.sky = s
	env.background_mode = Environment.BG_SKY
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.5, 0.51, 0.57)
	env.ambient_light_energy = 0.6
	env.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_exposure = 1.05
	env.glow_enabled = true
	env.glow_intensity = 0.6
	env.glow_bloom = 0.0
	env.glow_hdr_threshold = 1.1
	env.fog_enabled = true
	env.fog_light_color = Color(0.19, 0.2, 0.24)
	env.fog_density = 0.008
	env.fog_sky_affect = 0.35
	env.fog_aerial_perspective = 0.4
	env.fog_height = -1.5
	env.fog_height_density = 0.12
	env.ssao_enabled = true
	env.ssao_intensity = 1.6
	env.adjustment_enabled = true
	env.adjustment_contrast = 1.06
	return env


## Construit tout le décor du hub. `materials` : null pour en créer (le hub n'a pas de relief qui les partage).
func build_hub(materials: ArenaMaterials = null) -> void:
	mats = materials if materials != null else ArenaMaterials.new()
	_stone_dark = mats.stone(Color(0.42, 0.41, 0.43), HUB_GF)
	# sol plus mouillé que celui de l'arène (référence : reflets des lanternes), centre sombre à l'échelle du hub
	mats.floor_mat.set_shader_parameter("wet_amount", 0.8)
	mats.floor_mat.set_shader_parameter("center_radius", 9.0)
	mats.floor_mat.set_shader_parameter("dust_edge", 13.0)
	_wood = StandardMaterial3D.new()
	_wood.albedo_color = Color(0.2, 0.13, 0.08)
	_wood.roughness = 0.9
	_straw = StandardMaterial3D.new()
	_straw.albedo_color = Color(0.5, 0.42, 0.28)
	_straw.roughness = 1.0
	_slate = StandardMaterial3D.new()
	_slate.albedo_color = Color(0.07, 0.075, 0.085)
	_slate.roughness = 0.55
	_glow = StandardMaterial3D.new()
	_glow.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_glow.albedo_color = COLD
	_glow.emission_enabled = true
	_glow.emission = COLD
	_glow.emission_energy_multiplier = 2.2
	# ordre : les lumières de bougie sont limitées (CANDLE_LIGHTS) ; les stations et la terrasse passent d'abord
	_ground()
	_terrace()
	_training_corner()
	_wardrobe()
	_records_stele()
	_workbench()
	for side: float in [-1.0, 1.0]:
		_side_gallery(side)
	_south_gallery()
	for c: float in [-1.0, 1.0]:
		_tower(Vector3(c * 27.0, 0.0, -30.0), 0.8)
	_far()
	StaticBatch.merge(self)
	_portal()
	_astrolabe()
	var astro := get_node("Astrolabe") as Node3D
	# 2026-12-05 (avis extérieur) : échelle 0,3 au lieu de 0,6, reculé et descendu ; sommet vers 16 m, sous le corps des
	# tours (17,6 m) : décor lointain, il ne concurrence plus les stations
	astro.position = Vector3(-19.0, 10.0, -46.0)
	astro.scale = Vector3.ONE * 0.3
	_flames_multimesh()
	_particles()


# --- Sol : dalles mouillées, cercle gravé, fêlures froides ------------------------------------------

func _ground() -> void:
	var g := Node3D.new()
	g.name = "Sol"
	add_child(g)
	_box(g, Vector3(90.0, 1.0, 76.0), Vector3(0, -0.5, -8.0), mats.floor_mat)
	# cercle gravé devant l'escalier (incrustation de bronze terni, au ras des dalles)
	for r: float in [2.1, 4.6, 5.2]:
		var ring := _mesh(g, ArenaMesh.ring(r, 0.09, 0.02, 0.0, TAU, 72), mats.bronze)
		ring.position = Vector3(0, 0.01, -3.0)
	for k in 8:
		var a := TAU * k / 8.0
		var tick := _box(g, Vector3(0.08, 0.02, 0.5), Vector3(cos(a) * 4.9, 0.01, -3.0 + sin(a) * 4.9), mats.bronze)
		tick.rotation.y = -a + PI * 0.5
	# fêlures froides qui partent du pied de l'escalier vers le parvis (hasard cosmétique, graine fixe)
	var rng := GameRng.new(20261115)
	var cracks := Node3D.new()
	cracks.name = "Felures"
	g.add_child(cracks)
	for start: Vector3 in [Vector3(-3.5, 0, -10.2), Vector3(2.5, 0, -10.2), Vector3(-6.0, 0, -9.8), Vector3(5.5, 0, -9.6),
			Vector3(8.0, 0, 2.0), Vector3(-7.5, 0, 6.0)]:
		_crack(cracks, start, rng, rng.int_range(7, 11))


## Fêlure lumineuse : ligne brisée posée sur le sol, quelques branches courtes.
func _crack(parent: Node3D, start: Vector3, rng: GameRng, steps: int) -> void:
	var p := start
	var heading := rng.range_f(0.0, TAU) if start.z > -9.0 else rng.range_f(PI * 0.3, PI * 0.7)
	var points := PackedVector3Array([p])
	for i in steps:
		heading += rng.range_f(-0.7, 0.7)
		p += Vector3(cos(heading), 0, sin(heading)) * rng.range_f(0.5, 1.2)
		points.append(p)
		if i > 1 and rng.float01() < 0.25:
			var b := heading + rng.range_f(0.8, 1.4) * (1.0 if rng.float01() < 0.5 else -1.0)
			_strip(parent, PackedVector3Array([p, p + Vector3(cos(b), 0, sin(b)) * rng.range_f(0.6, 1.3)]), 0.035)
	_strip(parent, points, 0.05)


func _strip(parent: Node3D, points: PackedVector3Array, width: float) -> void:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	st.set_normal(Vector3.UP)
	for i in points.size() - 1:
		var a := points[i]
		var b := points[i + 1]
		var side := (b - a).cross(Vector3.UP).normalized() * width * (1.0 - float(i) / points.size() * 0.6)
		var y := Vector3(0, 0.015, 0)
		for v: Vector3 in [a - side, a + side, b + side, a - side, b + side, b - side]:
			st.add_vertex(v + y)
	var mi := _mesh(parent, st.commit(), _glow)
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF


# --- Galeries à arcades ------------------------------------------------------------------------------

## Galerie est (side = 1) ou ouest (side = -1). Repère : X le long du mur, +Z vers l'extérieur.
func _side_gallery(side: float) -> void:
	var g := Node3D.new()
	g.name = "GalerieEst" if side > 0.0 else "GalerieOuest"
	add_child(g)
	g.rotation.y = PI * 0.5 * side
	_arcade(g, SIDE_IN, 4, 2 if side > 0.0 else 1)


func _south_gallery() -> void:
	var g := Node3D.new()
	g.name = "GalerieSud"
	add_child(g)
	g.rotation.y = 0.0
	_arcade(g, SOUTH_IN, 7, 0)
	# derrière la caméra au départ : pas d'ombre portée sur le parvis
	for mi in g.find_children("*", "MeshInstance3D", true, false):
		(mi as MeshInstance3D).cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF


## Arcade sur `bays` travées centrée sur X = 0, colonnes au nu `front` ; sol de galerie, mur du fond aveugle, galerie
## haute à balustrade et pinacles, bannières et festons en alternance, candélabres au fond.
func _arcade(g: Node3D, front: float, bays: int, phase: int) -> void:
	var length := bays * HUB_BAY
	var half := length * 0.5
	var depth := 5.5
	var arch_r := (HUB_BAY - 1.1) * 0.5
	var upper := HUB_GF + HUB_COL_H + arch_r + 1.4
	_box(g, Vector3(length + 3.0, HUB_GF, depth + 1.0), Vector3(0, HUB_GF * 0.5, front + depth * 0.5), mats.stone_mid)
	_box(g, Vector3(length + 3.0, upper + 6.0, 1.0), Vector3(0, (upper + 6.0) * 0.5, front + depth + 0.5), _stone_dark)
	for i in bays + 1:
		var x := -half + i * HUB_BAY
		_column(g, Vector3(x, HUB_GF, front + 0.5), HUB_COL_H, 1.1)
		_column(g, Vector3(x, HUB_GF, front + depth - 0.8), HUB_COL_H, 0.8)
	for i in bays:
		var x := -half + (i + 0.5) * HUB_BAY
		var arc := _mesh(g, ArenaMesh.arch(arch_r, arch_r + 0.45, 1.2, 14, 0.15), mats.stone_pale)
		arc.position = Vector3(x, HUB_GF + HUB_COL_H, front + 0.5)
		var back := _mesh(g, ArenaMesh.arch(arch_r + 0.2, arch_r + 0.55, 0.35, 12, 0.18), _stone_dark)
		back.position = Vector3(x, HUB_GF + HUB_COL_H - 0.8, front + depth - 0.05)
		_box(g, Vector3(HUB_BAY, upper - (HUB_GF + HUB_COL_H + arch_r) + 0.2, 1.0),
			Vector3(x, (upper + HUB_GF + HUB_COL_H + arch_r) * 0.5, front + 0.6), mats.stone_pale)
		match (i + phase) % 3:
			0:
				_banner(g, Vector3(x, upper - 0.5, front - 0.05), 1.8, 4.2)
			1:
				_swag(g, Vector3(x, HUB_GF + HUB_COL_H + 0.2, front - 0.05), HUB_BAY - 0.8, 1.2)
		if i % 2 == phase % 2:
			_candelabra(g, Vector3(x, HUB_GF, front + depth - 1.8), i % 4 == phase % 4)
	_box(g, Vector3(length + 2.0, 0.45, 2.2), Vector3(0, upper, front + 0.6), mats.stone_pale)
	_balustrade(g, Vector3(-half - 0.8, upper + 0.22, front), Vector3(half + 0.8, upper + 0.22, front), 0.95)
	for i in bays + 1:
		var x := -half + i * HUB_BAY
		_column(g, Vector3(x, upper + 0.22, front + 1.4), 3.8, 0.8)
		_pinnacle(g, Vector3(x, upper + 4.0, front + 1.4), 0.45, 2.0)
	for i in bays:
		var x := -half + (i + 0.5) * HUB_BAY
		var arc := _mesh(g, ArenaMesh.arch(arch_r - 0.3, arch_r + 0.1, 0.8, 12, 0.22), mats.stone_pale)
		arc.position = Vector3(x, upper + 4.0, front + 1.4)
	_box(g, Vector3(length + 2.0, 1.2, 1.3), Vector3(0, upper + 7.6, front + 1.4), mats.stone_pale)
	# piles d'angle massives aux deux bouts
	for s: float in [-1.0, 1.0]:
		_column(g, Vector3(s * (half + 1.6), 0.0, front + 1.0), upper + 1.0, 2.0)
		_pinnacle(g, Vector3(s * (half + 1.6), upper + 1.0, front + 1.0), 1.0, 4.0)


# --- Terrasse du portail : grand escalier, mur de soutènement, portail brisé ------------------------

func _terrace() -> void:
	var t := Node3D.new()
	t.name = "Terrasse"
	add_child(t)
	var stair_w := 10.6
	var front := -HALF.y - 0.7
	# terrasse : bloc central derrière l'escalier, deux ailes jusqu'au mur de soutènement
	_box(t, Vector3(stair_w, TERRACE, 16.0), Vector3(0, TERRACE * 0.5, STAIR_TOP - 8.0), mats.stone_mid)
	for s: float in [-1.0, 1.0]:
		var w := 22.0
		var cx := s * (stair_w * 0.5 + w * 0.5)
		_box(t, Vector3(w, TERRACE, 16.0 + (front - STAIR_TOP)), Vector3(cx, TERRACE * 0.5, (front + STAIR_TOP - 16.0) * 0.5), mats.stone_mid)
		# parement sombre du mur de soutènement et balustrade sur le bord
		_box(t, Vector3(w, TERRACE - 0.2, 0.3), Vector3(cx, (TERRACE - 0.2) * 0.5, front + 0.1), _stone_dark)
		_balustrade(t, Vector3(s * (stair_w * 0.5 + 0.4), TERRACE, front - 0.3), Vector3(s * 19.0, TERRACE, front - 0.3), 0.95)
		# rampes de l'escalier
		_balustrade(t, Vector3(s * (stair_w * 0.5 + 0.2), 0.0, front + 0.2), Vector3(s * (stair_w * 0.5 + 0.2), TERRACE, STAIR_TOP), 0.95)
		# piles d'arcade en ruine qui encadrent le portail, festons et lanternes
		var base := Vector3(s * 10.5, TERRACE, -17.0)
		for k: float in [-1.0, 1.0]:
			_column(t, base + Vector3(k * 2.4, 0, 0), 7.5, 1.3)
			_pinnacle(t, base + Vector3(k * 2.4, 7.5, 0), 0.5, 2.4)
		var arc := _mesh(t, ArenaMesh.arch(1.8, 2.5, 1.4, 14, 0.2), mats.stone_pale)
		arc.position = base + Vector3(0, 7.5, 0)
		_swag(t, base + Vector3(0, 7.2, 0.75), 3.8, 1.1)
		_banner(t, base + Vector3(s * -2.4, 7.0, 0.8), 1.4, 4.0)
		_candelabra(t, base + Vector3(s * -4.6, 0.0, 1.6), true)
		_lantern_post(t, Vector3(s * (stair_w * 0.5 + 0.6), 0.0, front + 0.9))
	# marches (rise 0,25 m) du parvis à la terrasse
	var steps := 8
	var tread := (front - STAIR_TOP) / steps
	for k in steps:
		var h := TERRACE * (k + 1) / steps
		_box(t, Vector3(stair_w, h, tread), Vector3(0, h * 0.5, front - (k + 0.5) * tread), mats.stone_pale)


## Portail circulaire brisé debout sur la terrasse : deux demi-anneaux de pierre écartés, filet de bronze, lisière
## froide lumineuse, voile qui tourne lentement (shader) et lumière froide. Hors fusion (voile transparent).
func _portal() -> void:
	var root := Node3D.new()
	root.name = "Portail"
	add_child(root)
	var centre := Vector3(0, TERRACE + PORTAL_R + 0.9, PORTAL_Z)
	root.position = centre
	# socle sous la brèche du bas
	_box(root, Vector3(3.6, 1.0, 2.4), Vector3(0, -PORTAL_R - 0.4, 0), mats.stone_pale)
	_box(root, Vector3(4.6, 0.4, 3.2), Vector3(0, -PORTAL_R - 0.75, 0), mats.stone_mid)
	# demi-anneaux : l'anneau d'ArenaMesh est dans le plan XZ, tourné de 90° autour de X il se dresse (angle a → (cos a, -sin a))
	# brèches : 50° en haut, 36° en bas ; chaque moitié s'écarte et penche vers l'extérieur comme deux pinces
	for half_spec: Array in [[deg_to_rad(108.0), deg_to_rad(245.0), -1.0], [deg_to_rad(-65.0), deg_to_rad(72.0), 1.0]]:
		var tilt := Node3D.new()
		root.add_child(tilt)
		tilt.rotation.z = -deg_to_rad(6.0) * float(half_spec[2])
		tilt.position = Vector3(0.6 * float(half_spec[2]), -0.3, 0)
		var piece := Node3D.new()
		tilt.add_child(piece)
		piece.rotation.x = PI * 0.5
		var a0 := float(half_spec[0])
		var a1 := float(half_spec[1])
		var top_end := a1 if float(half_spec[2]) < 0.0 else a0
		# claveaux séparés par un joint fin ; les trois derniers vers la brèche du haut se détachent peu à peu
		var count := 11
		var step := (a1 - a0) / count
		for i in count:
			var s0 := a0 + i * step + 0.012
			var s1 := a0 + (i + 1) * step - 0.012
			var mid := (s0 + s1) * 0.5
			var loose := clampf(3.0 - absf(mid - top_end) / step, 0.0, 3.0)   # 0 loin de la brèche, ~3 au bout
			_mesh(piece, ArenaMesh.ring(PORTAL_R + loose * 0.14 * PORTAL_K, (1.25 - loose * 0.08) * PORTAL_K, (1.5 - loose * 0.15) * PORTAL_K, s0, s1, 6), mats.stone_pale)
		_mesh(piece, ArenaMesh.ring(PORTAL_R - 0.55 * PORTAL_K, 0.1, 0.7 * PORTAL_K, a0, a1, 48), mats.bronze)
		var edge := _mesh(piece, ArenaMesh.ring(PORTAL_R - 0.66 * PORTAL_K, 0.06, 0.24 * PORTAL_K, a0 + 0.04, a1 - 0.04, 48), _glow)
		edge.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		# éclats de pierre qui flottent au-dessus de la brèche
		for k in 3:
			var a := top_end + (0.12 + 0.1 * k) * (1.0 if top_end == a1 else -1.0)
			var shard := _box(piece, Vector3.ONE * (0.7 - 0.16 * k) * PORTAL_K,
				Vector3(cos(a), 0, sin(a)) * (PORTAL_R + (0.3 + 0.2 * k) * PORTAL_K), mats.stone_pale)
			shard.rotation = Vector3(0.3 * k + 0.2, 0.5 * k, 0.25)
	var veil := MeshInstance3D.new()
	veil.name = "Voile"
	var quad := QuadMesh.new()
	quad.size = Vector2.ONE * (PORTAL_R - 0.66 * PORTAL_K) * 2.0
	veil.mesh = quad
	var vm := ShaderMaterial.new()
	vm.shader = PORTAL_SHADER
	vm.set_shader_parameter("core", Color(0.55, 0.85, 0.95))
	vm.set_shader_parameter("rim", Color(0.25, 0.55, 0.8))
	veil.material_override = vm
	veil.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	root.add_child(veil)
	var light := OmniLight3D.new()
	light.name = "LumierePortail"
	light.light_color = COLD
	light.light_energy = 1.4
	light.omni_range = 10.0
	light.omni_attenuation = 1.2
	light.shadow_enabled = false
	light.position = Vector3(0, -PORTAL_R * 0.4, 2.0)
	root.add_child(light)


# --- Coin d'entraînement (ouest, sous l'auvent) ---------------------------------------------------

func _training_corner() -> void:
	var t := Node3D.new()
	t.name = "Entrainement"
	add_child(t)
	# tapis rouge sombre sous le mannequin
	_box(t, Vector3(5.2, 0.03, 6.4), Vector3(-10.4, 0.015, -5.6), mats.cloth)
	# auvent : toile tendue du mur de la galerie aux poteaux avant, lambrequin festonné
	var canopy := ArenaMesh.cloth(_canopy_point, 6, 4)
	var c := _mesh(t, canopy, mats.cloth)
	c.position = Vector3(-16.4, 3.9, -6.4)
	for z: float in [-10.0, -6.4, -2.8]:
		var pole := CylinderMesh.new()
		pole.top_radius = 0.07
		pole.bottom_radius = 0.09
		pole.height = 2.85
		pole.radial_segments = 6
		pole.rings = 1
		var p := _mesh(t, pole, _wood)
		p.position = Vector3(-12.2, 1.425, z)
		_collider(t, Vector3(0.22, 2.85, 0.22), p.position)
	_box(t, Vector3(0.12, 0.12, 7.6), Vector3(-12.2, 2.8, -6.4), _wood)
	# mannequins de bois (décor), cibles sur chevalet, râtelier d'armes
	for z: float in [-9.0, -7.4]:
		_straw_dummy(t, Vector3(-14.0, 0.0, z))
	for p: Vector3 in [Vector3(-14.2, 0.0, -3.6), Vector3(-13.4, 0.0, -1.9)]:
		_target(t, p)
	_weapon_rack(t, Vector3(-14.7, 0.0, -5.2))
	_lectern(t, Vector3(-13.3, 0.0, -8.3))
	_lantern_hanging(t, Vector3(-12.2, 2.75, -10.0))
	_lantern_hanging(t, Vector3(-12.2, 2.75, -2.8))


func _canopy_point(u: float, v: float) -> Vector3:
	# u le long du mur (z), v du mur vers les poteaux (x) ; la toile s'affaisse entre les poteaux
	var sag := sin(u * PI * 2.0) * 0.12 + sin(v * PI) * 0.25
	return Vector3(v * 4.2, -v * 1.25 - sag, (u - 0.5) * 7.8)


func _straw_dummy(parent: Node3D, foot: Vector3) -> void:
	_collider(parent, Vector3(0.6, 2.0, 0.6), foot + Vector3(0, 1.0, 0))
	_box(parent, Vector3(0.7, 0.12, 0.7), foot + Vector3(0, 0.06, 0), _wood)
	_box(parent, Vector3(0.12, 1.5, 0.12), foot + Vector3(0, 0.8, 0), _wood)
	_box(parent, Vector3(0.12, 0.12, 1.2), foot + Vector3(0, 1.35, 0), _wood)
	_box(parent, Vector3(0.45, 0.65, 0.4), foot + Vector3(0, 1.25, 0), _straw)
	_box(parent, Vector3(0.32, 0.36, 0.32), foot + Vector3(0, 1.8, 0), _straw)
	_box(parent, Vector3(0.47, 0.06, 0.42), foot + Vector3(0, 1.1, 0), mats.iron)


## Cible de paille sur chevalet, tournée vers le parvis (+X).
func _target(parent: Node3D, foot: Vector3) -> void:
	_collider(parent, Vector3(0.9, 1.8, 1.1), foot + Vector3(-0.2, 0.9, 0))
	for dz: float in [-0.35, 0.35]:
		var leg := _box(parent, Vector3(0.08, 1.7, 0.08), foot + Vector3(-0.15, 0.8, dz), _wood)
		leg.rotation.z = -0.18
	var back_leg := _box(parent, Vector3(0.08, 1.6, 0.08), foot + Vector3(-0.55, 0.75, 0), _wood)
	back_leg.rotation.z = 0.35
	var centre := foot + Vector3(-0.05, 1.15, 0)
	for ring: Array in [[0.55, 0.12, _straw], [0.42, 0.13, mats.cloth], [0.3, 0.14, _straw], [0.14, 0.15, mats.cloth]]:
		var disc := CylinderMesh.new()
		disc.top_radius = float(ring[0])
		disc.bottom_radius = float(ring[0])
		disc.height = float(ring[1])
		disc.radial_segments = 16
		disc.rings = 1
		var d := _mesh(parent, disc, ring[2])
		d.position = centre
		d.rotation = Vector3(0, 0, PI * 0.5 - 0.18)


func _weapon_rack(parent: Node3D, foot: Vector3) -> void:
	_collider(parent, Vector3(0.6, 2.0, 2.3), foot + Vector3(0, 1.0, 0))
	_box(parent, Vector3(0.5, 0.1, 2.2), foot + Vector3(0, 0.3, 0), _wood)
	_box(parent, Vector3(0.5, 0.1, 2.2), foot + Vector3(0, 1.5, 0), _wood)
	for dz: float in [-1.0, 1.0]:
		_box(parent, Vector3(0.12, 1.7, 0.12), foot + Vector3(0, 0.85, dz), _wood)
	for k in 5:
		var z := -0.8 + k * 0.4
		var shaft := _box(parent, Vector3(0.05, 2.4, 0.05), foot + Vector3(0.15, 1.2, z), _wood)
		shaft.rotation.z = 0.12
		var tip := CylinderMesh.new()
		tip.top_radius = 0.0
		tip.bottom_radius = 0.06
		tip.height = 0.3 if k % 2 == 0 else 0.5
		tip.radial_segments = 4
		tip.rings = 1
		var tm := _mesh(parent, tip, mats.iron)
		tm.position = foot + Vector3(0.15 - 0.15, 2.5, z)


## Lutrin du guide de combat : pied, pupitre incliné, livre ouvert, bougie.
func _lectern(parent: Node3D, foot: Vector3) -> void:
	_collider(parent, Vector3(0.8, 1.2, 0.8), foot + Vector3(0, 0.6, 0))
	_box(parent, Vector3(0.6, 0.1, 0.6), foot + Vector3(0, 0.05, 0), _wood)
	_box(parent, Vector3(0.14, 1.1, 0.14), foot + Vector3(0, 0.6, 0), _wood)
	var desk := _box(parent, Vector3(0.6, 0.06, 0.8), foot + Vector3(0.05, 1.18, 0), _wood)
	desk.rotation.z = 0.35
	for dz: float in [-0.18, 0.18]:
		var page := _box(parent, Vector3(0.42, 0.02, 0.34), foot + Vector3(0.06, 1.23, dz), mats.wax)
		page.rotation = Vector3(0.08 * signf(dz), 0, 0.35)
	_candle(parent, foot + Vector3(-0.2, 1.22, 0.42))


# --- Meubles des stations (vestiaire, records, établi) --------------------------------------------

func _wardrobe() -> void:
	var w := Node3D.new()
	w.name = "Vestiaire"
	add_child(w)
	var at := Vector3(-14.1, 0, 3.0)
	_collider(w, Vector3(1.0, 2.8, 2.0), at + Vector3(0, 1.4, 0))
	_box(w, Vector3(1.0, 2.7, 1.9), at + Vector3(0, 1.35, 0), _wood)
	_box(w, Vector3(1.15, 0.18, 2.1), at + Vector3(0, 2.78, 0), _wood)
	for dz: float in [-0.47, 0.47]:
		_box(w, Vector3(0.05, 2.3, 0.86), at + Vector3(0.52, 1.35, dz), _wood)
		for y: float in [0.6, 2.1]:
			_box(w, Vector3(0.06, 0.08, 0.18), at + Vector3(0.56, y, dz - signf(dz) * 0.38), mats.iron)
	# support d'armure à côté
	var stand := at + Vector3(0.9, 0, 1.9)
	_box(w, Vector3(0.6, 0.1, 0.6), stand + Vector3(0, 0.05, 0), _wood)
	_box(w, Vector3(0.1, 1.5, 0.1), stand + Vector3(0, 0.8, 0), _wood)
	_box(w, Vector3(0.5, 0.65, 0.34), stand + Vector3(0, 1.3, 0), mats.iron)
	_box(w, Vector3(0.7, 0.16, 0.38), stand + Vector3(0, 1.62, 0), mats.iron)


func _records_stele() -> void:
	var r := Node3D.new()
	r.name = "Records"
	add_child(r)
	var at := Vector3(14.1, 0, 3.0)
	_collider(r, Vector3(0.9, 3.0, 2.4), at + Vector3(0, 1.5, 0))
	_box(r, Vector3(0.9, 0.4, 2.4), at + Vector3(0, 0.2, 0), mats.stone_mid)
	_box(r, Vector3(0.45, 2.6, 2.0), at + Vector3(0, 1.7, 0), mats.stone_pale)
	_box(r, Vector3(0.06, 2.1, 1.6), at + Vector3(-0.24, 1.7, 0), _slate)
	# lignes gravées dorées (le tableau des scores)
	for k in 7:
		var width := 1.3 - 0.12 * float(k % 3)
		_box(r, Vector3(0.02, 0.05, width), at + Vector3(-0.28, 2.5 - k * 0.24, 0), mats.bronze)
	_pinnacle(r, at + Vector3(0, 3.0, 0), 0.6, 1.0)
	for dz: float in [-1.6, 1.6]:
		_candelabra(r, at + Vector3(0.2, 0.0, dz), dz > 0.0)


func _workbench() -> void:
	var b := Node3D.new()
	b.name = "Etabli"
	add_child(b)
	var at := Vector3(13.9, 0, -6.0)
	_collider(b, Vector3(1.2, 1.0, 2.6), at + Vector3(0, 0.5, 0))
	_box(b, Vector3(1.1, 0.12, 2.5), at + Vector3(0, 0.95, 0), _wood)
	for c: Vector2 in [Vector2(-0.45, -1.1), Vector2(0.45, -1.1), Vector2(-0.45, 1.1), Vector2(0.45, 1.1)]:
		_box(b, Vector3(0.1, 0.9, 0.1), at + Vector3(c.x, 0.45, c.y), _wood)
	_box(b, Vector3(0.9, 0.08, 2.3), at + Vector3(0, 0.25, 0), _wood)
	# outils : enclume, marteau, pinces, coffret
	_box(b, Vector3(0.35, 0.22, 0.6), at + Vector3(0, 1.12, -0.6), mats.iron)
	_box(b, Vector3(0.2, 0.12, 0.85), at + Vector3(0, 1.28, -0.6), mats.iron)
	var handle := _box(b, Vector3(0.05, 0.05, 0.5), at + Vector3(-0.2, 1.04, 0.3), _wood)
	handle.rotation.y = 0.4
	_box(b, Vector3(0.12, 0.1, 0.2), at + Vector3(-0.1, 1.06, 0.53), mats.iron)
	_box(b, Vector3(0.5, 0.3, 0.45), at + Vector3(0.1, 1.16, 0.8), _wood)
	_candle(b, at + Vector3(-0.35, 1.01, 1.05))
	# meule à aiguiser à côté
	var wheel := CylinderMesh.new()
	wheel.top_radius = 0.42
	wheel.bottom_radius = 0.42
	wheel.height = 0.14
	wheel.radial_segments = 16
	wheel.rings = 1
	var wm := _mesh(b, wheel, mats.stone_mid)
	wm.position = at + Vector3(0.3, 0.75, -2.0)
	wm.rotation.x = PI * 0.5
	_box(b, Vector3(0.6, 0.5, 0.3), at + Vector3(0.3, 0.25, -2.0), _wood)
	_lantern_post(b, at + Vector3(0.6, 0, 1.9))


# --- Lanternes, bougies -------------------------------------------------------------------------

## Lanterne de fer sur poteau, lumière chaude (dans la limite des lumières de bougie).
func _lantern_post(parent: Node3D, foot: Vector3) -> void:
	_collider(parent, Vector3(0.3, 2.0, 0.3), foot + Vector3(0, 1.0, 0))
	_box(parent, Vector3(0.3, 0.1, 0.3), foot + Vector3(0, 0.05, 0), mats.iron)
	_box(parent, Vector3(0.08, 1.6, 0.08), foot + Vector3(0, 0.85, 0), mats.iron)
	_lantern_hanging(parent, foot + Vector3(0, 1.95, 0))


func _lantern_hanging(parent: Node3D, top: Vector3) -> void:
	_box(parent, Vector3(0.32, 0.05, 0.32), top + Vector3(0, -0.05, 0), mats.iron)
	_box(parent, Vector3(0.24, 0.32, 0.24), top + Vector3(0, -0.26, 0), mats.wax)
	_box(parent, Vector3(0.3, 0.04, 0.3), top + Vector3(0, -0.44, 0), mats.iron)
	_flames.append(_local_to_root(parent, top + Vector3(0, -0.24, 0)))
	if _lights < CANDLE_LIGHTS:
		_lights += 1
		var l := OmniLight3D.new()
		l.name = "Lanterne%d" % _lights
		l.light_color = Color(1.0, 0.66, 0.38)
		l.light_energy = 1.5
		l.omni_range = 6.5
		l.omni_attenuation = 1.4
		l.shadow_enabled = false
		l.light_specular = 0.5
		parent.add_child(l)
		l.position = top + Vector3(0, -0.3, 0)


func _candle(parent: Node3D, foot: Vector3) -> void:
	var c := CylinderMesh.new()
	c.top_radius = 0.035
	c.bottom_radius = 0.035
	c.height = 0.2
	c.radial_segments = 6
	c.rings = 1
	var cm := _mesh(parent, c, mats.wax)
	cm.position = foot + Vector3(0, 0.1, 0)
	_flames.append(_local_to_root(parent, foot + Vector3(0, 0.3, 0)))


## Boîte de collision seule (meubles des stations) : on ne traverse pas une armoire.
func _collider(parent: Node3D, size: Vector3, pos: Vector3) -> void:
	var body := StaticBody3D.new()
	body.name = "Collision"
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	cs.shape = shape
	body.add_child(cs)
	parent.add_child(body)
	body.position = pos


# --- Particules à l'échelle du hub ----------------------------------------------------------------

func _particles() -> void:
	var dust := _particle_system(70, 14.0, Vector3(18, 4, 14), Vector3(0, 3, -2), 0.05,
		Color(0.75, 0.8, 0.9, 0.35), Vector3(0.08, 0.02, -0.05))
	dust.name = "Poussiere"
	var mist := _particle_system(14, 20.0, Vector3(30, 1.5, 8), Vector3(0, 1.2, -30), 12.0,
		Color(0.55, 0.6, 0.72, 0.10), Vector3(0.4, 0.05, 0))
	mist.name = "Brume"
	var motes := _particle_system(24, 5.0, Vector3(3.5, 3.5, 0.6), Vector3(0, TERRACE + PORTAL_R + 0.9, PORTAL_Z + 0.4),
		0.06, Color(COLD, 0.7), Vector3(0, 0.15, 0.1))
	motes.name = "EclatsPortail"
	var embers := _particle_system(20, 6.0, Vector3(18, 1, 14), Vector3(0, 2.5, 0), 0.04,
		Color(1.0, 0.7, 0.45, 0.5), Vector3(0, 0.25, 0))
	embers.name = "Escarbilles"
	embers.emission_shape = CPUParticles3D.EMISSION_SHAPE_POINTS
	var pts := PackedVector3Array()
	for p in _flames:
		pts.append(p)
	embers.emission_points = pts
	embers.position = Vector3.ZERO
