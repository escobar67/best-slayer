@tool
extends Node3D
## Habillage de « La Fonderie » d'après le moodboard « Arène industrielle » (moodboard/arene-industrielle.png).
## Tout est en périphérie, au-delà du muret : arcades gothiques en ogive, renforts d'acier en treillis,
## presses hydrauliques, citernes, tuyaux à colliers, néons blancs, vapeur près des murs, château au loin.
## Dans la cour : seulement des grilles affleurantes le long des murs et l'habillage des deux socles.
## Présentation seulement : AUCUNE collision ici (la jouabilité est dans le nœud Geometry de la scène).
## @tool : le décor est visible dans l'éditeur ; il est reconstruit à chaque chargement et n'est pas enregistré.

const GRATE_SHADER := preload("res://assets/shaders/fonderie_grate.gdshader")
const STONE_SHADER := preload("res://assets/shaders/fonderie_stone.gdshader")
const StoneRelief := preload("res://src/levels/arena/stone_relief.gd")
const GameData := preload("res://src/core/game_data.gd")
## Vacillement des flammes (même loi que les braseros de la Cour, audit AAA 2026-12-09, constat 6)
const ArenaCour := preload("res://src/levels/arena/arena_cour.gd")
## Porte de forge par où entre le Contremaître (apparition C2, 2026-12-10)
const ForgeDoor := preload("res://src/levels/forge_door.gd")
## Feu en volume des braseros et éclats incandescents (refonte du décor, 2026-12-10)
const FxMeshes := preload("res://src/vfx/aaa/fx_meshes.gd")
const FonderieIslands := preload("res://src/levels/fonderie/fonderie_islands.gd")
const FIRE_SHADER := preload("res://assets/shaders/fx_fire_volume.gdshader")
const FIRE_NOISE := preload("res://assets/vfx/textures/fx_noise.png")
## Métal en fusion du haut-fourneau (gueule et coulée, 2026-12-14)
const MOLTEN_SHADER := preload("res://assets/shaders/fonderie_molten.gdshader")
const FLARE_TEX := preload("res://assets/vfx/textures/fx_flare.png")

## Demi-côté de la cour jouable (face intérieure du muret) — doit suivre FonderieTest.HALF.
@export var half := 24.0:
	set(v):
		half = v
		_rebuild()
## Travées par côté.
@export var bays := 6:
	set(v):
		bays = maxi(v, 2)
		_rebuild()
## Socles à habiller (équerres rouillées, marche basse, rendu « peint »).
@export var plinths: Array[NodePath] = []
## Vapeur animée (désactivable pour les captures et les machines modestes).
@export var steam := true:
	set(v):
		steam = v
		_rebuild()

const PIER := 1.5            # largeur d'un pilier
const PIER_DEPTH := 1.8
const PIER_Z := 1.6          # axe des piliers, compté depuis la face intérieure du muret
const SPRING := 6.0          # naissance de l'ogive
const WALL_TOP := 12.5
const ALCOVE := 6.5          # fond des alcôves

var stone: ShaderMaterial          # grand appareil (double face : sert aussi aux ogives)
var stone_dark: StandardMaterial3D
var rust: StandardMaterial3D
var steel: StandardMaterial3D
var neon: StandardMaterial3D
var grate: ShaderMaterial
var far: StandardMaterial3D
var _root: Node3D
var _ready_done := false
## Feux de forge du bord de piste (hors de « Generated » : leurs flammes vacillent, elles ne sont pas fusionnées)
var _forges_root: Node3D
var _forge_lights: Array[OmniLight3D] = []
var _forge_flames: Array[Node3D] = []
## Lueur du haut-fourneau (respire avec le four) et amplitude du battement
var _focal_light: OmniLight3D
var _focal_breathe := 0.0
## Gueule et coulée du haut-fourneau (hors de « Generated », non fusionnées)
var _molten_root: Node3D
var _time := 0.0
## Côté en cours de construction (le haut-fourneau remplace le contenu d'une alcôve d'un seul côté)
var _cur_side := 0


func _ready() -> void:
	set_process(false)   # rallumé par _forges() en jeu s'il y a des feux
	_ready_done = true
	_rebuild()


func _rebuild() -> void:
	if not _ready_done:
		return
	if is_instance_valid(_root):
		_root.queue_free()
	if is_instance_valid(_forges_root):
		_forges_root.queue_free()
	if is_instance_valid(_molten_root):
		_molten_root.queue_free()
	_forge_lights.clear()
	_forge_flames.clear()
	_root = Node3D.new()
	_root.name = "Generated"
	add_child(_root)
	_make_materials()
	for side in 4:
		_side(side)
	for c: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
		_corner(Vector3(c.x, 0.0, c.y))
	_castle()
	_dress_plinths()
	_forges()


func _make_materials() -> void:
	stone = ShaderMaterial.new()
	stone.shader = STONE_SHADER
	# Relief des blocs (rendu AAA du 2026-12-06) : biseaux, grain, taches (arena_fonderie.json > relief > stone)
	StoneRelief.apply(stone, _relief("stone"))
	# Pierre scannée sur les blocs (CC0, 2026-12-18 : « matériaux téléchargés pour une meilleure qualité »)
	var scan: Dictionary = _relief("stone").get("scan", {})
	if not scan.is_empty():
		var sdir := str(scan.get("dir", ""))
		for pair: Array in [["scan_albedo", "albedo"], ["scan_normal", "normal"], ["scan_rough", "rough"], ["scan_ao", "ao"]]:
			if ResourceLoader.exists(sdir + str(pair[1]) + ".jpg"):
				stone.set_shader_parameter(pair[0], load(sdir + str(pair[1]) + ".jpg"))
		# scan_full = 1 : la maçonnerie scannée remplace les blocs procéduraux (teinte scan_tint, rendu réaliste)
		for k: String in ["scan_amount", "scan_tile_m", "scan_mean", "scan_normal_strength", "scan_full",
				"scan_saturation", "scan_contrast", "scan_ao_strength", "streak_amount", "streak_top_m", "streak_len_m",
				"streak_cell_m", "damp_amount", "damp_height_m"]:
			if scan.has(k):
				stone.set_shader_parameter(k, float(scan[k]))
		for c: String in ["scan_tint", "damp_tint"]:
			if scan.has(c):
				stone.set_shader_parameter(c, Color(str(scan[c])))
	# Fond et voûte des alcôves (rendu AAA du 2026-12-07) : pierre gris-bleu sombre, plus un aplat presque noir, pour que
	# la lumière des néons y dessine les presses et les citernes comme sur le moodboard (arena_fonderie.json > alcoves)
	var alc := _alcoves()
	stone_dark = _painted(Color(str(alc.get("back_color", "#0A0B0E"))), 0.0, float(alc.get("back_roughness", 1.0)), 0.0)
	# vraie maçonnerie scannée au fond et sous la voûte (2026-12-18 : plus d'aplat sombre derrière les machines)
	_scanned(stone_dark, "dark")
	# Rouille brune patinée, pas rouge (rendu AAA du 2026-12-06, écart 4 : le rouge est réservé au corps à corps, bible § 4 ;
	# avec les noirs francs de l’étalonnage, l’ancien brun-rouge virait au rouge danger sur les treillis et les socles).
	rust = _painted(Color(0.145, 0.118, 0.098), 0.45, 0.78, 0.06)
	_scanned(rust, "rust")
	# fer noirci (DA § 4 : rugosité 0,7-0,85, sans liseré : à 0,5 et avec rim, les longues poutres fines faisaient des
	# barres pâles en bord d'écran)
	steel = _painted(Color(0.17, 0.18, 0.195), 0.4, 0.74, 0.0)
	_scanned(steel, "steel")
	far = _painted(Color(0.13, 0.15, 0.19), 0.0, 1.0, 0.0)
	_scanned(far, "far")
	# Néon (rendu AAA du 2026-12-07) : un matériau « sans ombrage » ignore l'émission (le tube restait un trait blanc à
	# 0,93, sous le seuil de lueur) ; ombré, albédo noir et émission seule, il dépasse le seuil et rayonne.
	neon = StandardMaterial3D.new()
	neon.albedo_color = Color.BLACK
	neon.roughness = 1.0
	neon.disable_receive_shadows = true
	neon.emission_enabled = true
	# Couleur des lampes (DA globale du 2026-12-14, § 6 : plus de barres blanches pures « façon bureau ») : cuivre
	# ambré de la paire chaude de la Fonderie (`alcoves > neon_color`).
	neon.emission = Color(str(alc.get("neon_color", "#E6F5FF")))
	neon.emission_energy_multiplier = float(alc.get("neon_emission", 3.5))
	grate = ShaderMaterial.new()
	grate.shader = GRATE_SHADER


## Éclairage des alcôves (`arena_fonderie.json > alcoves`, {} si absent : anciennes valeurs).
func _alcoves() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return GameData.get_domain("arena_fonderie").get("alcoves", {}) as Dictionary


## Réglages du relief de la pierre (`arena_fonderie.json > relief > <part>`, {} si absent).
func _relief(part: String) -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return (GameData.get_domain("arena_fonderie").get("relief", {}) as Dictionary).get(part, {})


## Matière scannée CC0 posée en triplanaire monde sur un matériau peint (`arena_fonderie.json > relief > scans > <part>` :
## `dir`, `tile_m`, `mean` = luminance moyenne de la texture, pour garder la teinte d'origine en moyenne ; `neutral` :
## la teinte vient de la texture seule). Sans réglage : rien.
## Exemple : `_scanned(far, "far")` habille le château lointain de vraie pierre.
func _scanned(m: StandardMaterial3D, part: String) -> void:
	var sc: Dictionary = (_relief("scans") as Dictionary).get(part, {})
	var dir := str(sc.get("dir", ""))
	if dir.is_empty() or not ResourceLoader.exists(dir + "albedo.jpg"):
		return
	var mean := maxf(float(sc.get("mean", 0.4)), 0.05)
	m.albedo_texture = load(dir + "albedo.jpg")
	if bool(sc.get("neutral", false)):
		# la texture porte seule sa teinte (rouille brune) : multiplicateur gris de même luminance
		var v := minf(m.albedo_color.get_luminance() / mean, 1.0)
		m.albedo_color = Color(v, v, v)
	else:
		m.albedo_color = Color(minf(m.albedo_color.r / mean, 1.0), minf(m.albedo_color.g / mean, 1.0),
			minf(m.albedo_color.b / mean, 1.0))
	if ResourceLoader.exists(dir + "normal.jpg"):
		m.normal_enabled = true
		m.normal_texture = load(dir + "normal.jpg")
		m.normal_scale = float(sc.get("normal", 1.0))
	if ResourceLoader.exists(dir + "rough.jpg"):
		m.roughness_texture = load(dir + "rough.jpg")
	m.uv1_triplanar = true
	m.uv1_world_triplanar = true
	var k := 1.0 / maxf(float(sc.get("tile_m", 2.0)), 0.1)
	m.uv1_scale = Vector3(k, k, k)
	m.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC


## Rendu « peint » (bible artistique §1) sans dépendre d'un script non-@tool.
func _painted(col: Color, metal: float, rough: float, rim: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = col
	m.metallic = metal
	m.roughness = rough
	m.diffuse_mode = BaseMaterial3D.DIFFUSE_BURLEY
	m.specular_mode = BaseMaterial3D.SPECULAR_SCHLICK_GGX
	if rim > 0.0:
		m.rim_enabled = true
		m.rim = rim
		m.rim_tint = 0.3
	return m


## Repère d'un côté : origine sur la face intérieure du muret, X le long du mur, Z vers l'extérieur.
func _side(side: int) -> void:
	var h := Node3D.new()
	h.name = "Side%d" % side
	_root.add_child(h)
	h.rotation.y = side * PI * 0.5
	h.position = Vector3(0, 0, half).rotated(Vector3.UP, side * PI * 0.5)
	var length := half * 2.0
	var nb := bay_count(half, bays)
	var bay := length / nb
	# muret et garde-corps (la collision est le mur invisible Geometry/Bounds, sur la même ligne) ; coupés devant la
	# porte de forge (le Contremaître en sort, `boss_door`)
	var door_x := NAN
	var door := _door_cfg()
	if not door.is_empty() and int(door.get("side", -1)) == side:
		door_x = -half + bay * (int(door.get("bay", 0)) + 0.5)
	var runs: Array = [Vector2(-half - 1.5, half + 1.5)]
	if not is_nan(door_x):
		var gap := (bay - PIER) * 0.5
		runs = [Vector2(-half - 1.5, door_x - gap), Vector2(door_x + gap, half + 1.5)]
	for r: Vector2 in runs:
		var mid := (r.x + r.y) * 0.5
		_box(h, Vector3(r.y - r.x, 0.55, 0.7), Vector3(mid, 0.275, 0.35), stone)
		_box(h, Vector3(r.y - r.x, 0.08, 0.08), Vector3(mid, 1.2, 0.2), rust)
		_box(h, Vector3(r.y - r.x, 0.06, 0.06), Vector3(mid, 0.85, 0.2), rust)
	var posts := int(length / 1.6)
	for i in posts + 1:
		var px := -half + i * (length / posts)
		if not is_nan(door_x) and absf(px - door_x) < (bay - PIER) * 0.5:
			continue
		_box(h, Vector3(0.08, 0.7, 0.08), Vector3(px, 0.9, 0.2), rust)
	# piliers, travées
	_cur_side = side
	for i in nb + 1:
		_pier(h, -half + i * bay, i, side)
	for i in nb:
		_bay(h, -half + bay * (i + 0.5), bay, (i + side * 2) % 3, i)
	# bandeau haut, créneaux, fond des alcôves, sol des alcôves
	var band_y0 := SPRING + _arch_height(bay - PIER)
	_box(h, Vector3(length + 4.0, WALL_TOP - band_y0, PIER_DEPTH), Vector3(0, (WALL_TOP + band_y0) * 0.5, PIER_Z), stone)
	_box(h, Vector3(length + 4.0, 0.35, PIER_DEPTH + 0.4), Vector3(0, WALL_TOP - 0.2, PIER_Z - 0.1), stone)
	var merlons := int(length / 3.2)
	for i in merlons + 1:
		var mx := -half + i * (length / merlons)
		_box(h, Vector3(1.4, 1.0, PIER_DEPTH), Vector3(mx, WALL_TOP + 0.5, PIER_Z), stone)
		# chaperon : pierre de couronnement débordante (2026-12-18, « forme des décors » : le merlon n'est plus un cube)
		_box(h, Vector3(1.62, 0.16, PIER_DEPTH + 0.22), Vector3(mx, WALL_TOP + 1.08, PIER_Z), stone)
	_wall_details(h, length, band_y0)
	_wall_rubble(h, length, side)
	_box(h, Vector3(length + 4.0, WALL_TOP, 0.6), Vector3(0, WALL_TOP * 0.5, ALCOVE), stone_dark)
	# voûte des alcôves : intérieur à l'ombre, comme sur le moodboard
	var roof_d := ALCOVE - (PIER_Z + PIER_DEPTH * 0.5)
	_box(h, Vector3(length + 4.0, 0.6, roof_d), Vector3(0, WALL_TOP - 0.3, ALCOVE - roof_d * 0.5), stone_dark)
	# joues aux deux bouts des alcôves : sans elles, le ciel passait par la fente d'angle (barre claire verticale au fond
	# des travées d'angle, vue de la caméra de jeu, 2026-12-14)
	for sx: float in [-1.0, 1.0]:
		_box(h, Vector3(0.6, WALL_TOP, roof_d + 0.6), Vector3(sx * (half + 2.0), WALL_TOP * 0.5, ALCOVE - roof_d * 0.5), stone_dark)
	# collecteur de vapeur : gros tuyau à colliers le long du fond des alcôves
	_pipe(h, Vector3(-half - 1.5, 2.8, ALCOVE - 0.7), Vector3(half + 1.5, 2.8, ALCOVE - 0.7), 0.34, rust)
	_pipe(h, Vector3(-half - 1.5, 4.1, ALCOVE - 0.6), Vector3(half + 1.5, 4.1, ALCOVE - 0.6), 0.18, steel)
	# grilles affleurantes devant le muret (une travée sur deux), vapeur qui en sort
	for i in nb:
		if (i + side) % 2 == 0:
			var x := -half + bay * (i + 0.5)
			_floor_grate(h, Vector3(x, 0, -1.4), Vector2(3.2, 1.1))
			if steam:
				_steam(h, Vector3(x + 0.6, 0.05, -1.3), 10, 0.55)


## Modénature du mur côté cour (2026-12-18, retour de Juan David : viser le rendu AAA) : rangée de corbeaux
## (mâchicoulis) sous la corniche et cordon mouluré à la naissance du bandeau ; la façade ne lit plus comme une boîte.
## Pas et tailles : `arena_fonderie.json > wall_details` (absent = valeurs ci-dessous).
func _wall_details(h: Node3D, length: float, band_y0: float) -> void:
	var cfg: Dictionary = _decor_cfg("wall_details")
	var face := PIER_Z - PIER_DEPTH * 0.5
	var step := maxf(float(cfg.get("corbel_step_m", 1.05)), 0.4)
	var n := int((length + 4.0) / step)
	var cy := WALL_TOP - 0.4
	for k in n + 1:
		var x := -half - 2.0 + k * step
		# corbeau à deux ressauts (le haut déborde plus que le bas)
		_box(h, Vector3(0.34, 0.32, 0.36), Vector3(x, cy - 0.16, face - 0.18), stone)
		_box(h, Vector3(0.3, 0.3, 0.2), Vector3(x, cy - 0.47, face - 0.1), stone)
	# cordon mouluré à la naissance du bandeau, et larmier sous la corniche
	_box(h, Vector3(length + 4.0, 0.22, 0.24), Vector3(0, band_y0 + 0.11, face - 0.12), stone)
	_box(h, Vector3(length + 4.0, 0.14, 0.42), Vector3(0, cy + 0.07, face - 0.21), stone)


## Éboulis au pied du muret (2026-12-18, « objets au sol ») : éclats de pierre et blocs tombés serrés contre le muret,
## bas (≤ 0,35 m), sans collision, hors de la piste et des grilles ; graine fixe par côté (rendu reproductible).
## Nombre de tas par côté : `arena_fonderie.json > wall_details > rubble_piles` (0 = aucun).
func _wall_rubble(h: Node3D, length: float, side: int) -> void:
	var piles := int(_decor_cfg("wall_details").get("rubble_piles", 0))
	if piles <= 0:
		return
	# tous les éclats d'un côté dans UN maillage (un seul appel de dessin ; les éclats ne sont pas des primitives,
	# la fusion par matériau de fonderie_terrain.gd ne les regrouperait pas)
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var n := 0
	for p in piles:
		var x := -half + length * (float(p) + lerpf(0.2, 0.8, _h01(side, p, 0))) / float(maxi(piles, 1))
		for k in 3 + int(_h01(side, p, 1) * 4.0):
			n += 1
			var sz := lerpf(0.14, 0.42, _h01(side, n, 2))
			var shard := FxMeshes.rock_shard(sz * lerpf(0.45, 0.8, _h01(side, n, 3)), sz, 5 + int(_h01(side, n, 4) * 3.0), p * 7 + k)
			var rot := Basis.from_euler(Vector3(lerpf(-0.3, 0.3, _h01(side, n, 7)), _h01(side, n, 8) * TAU, lerpf(-0.3, 0.3, _h01(side, n, 9))))
			var pos := Vector3(x + lerpf(-0.9, 0.9, _h01(side, n, 5)), 0.0, -lerpf(0.12, 0.55, _h01(side, n, 6)))
			st.append_from(shard, 0, Transform3D(rot, pos))
	var r := MeshInstance3D.new()
	r.name = "Eboulis"
	r.mesh = st.commit()
	r.material_override = stone
	h.add_child(r)
	for p in piles:
		var x := -half + length * (float(p) + lerpf(0.2, 0.8, _h01(side, p, 0))) / float(maxi(piles, 1))
		if p % 3 == 1:   # un bloc d'appareil tombé, couché de travers
			var b := _box(h, Vector3(0.75, 0.32, 0.4), Vector3(x + lerpf(-0.6, 0.6, _h01(side, p, 10)), 0.16, -0.32), stone)
			b.rotation.y = lerpf(-0.5, 0.5, _h01(side, p, 11))


## Valeur pseudo-aléatoire fixe dans [0, 1[ pour (côté, index, canal) : décor reproductible, sans tirage global.
static func _h01(a: int, b: int, c: int) -> float:
	var v := sin(float(a) * 12.9898 + float(b) * 78.233 + float(c) * 37.719) * 43758.5453
	return v - floorf(v)


## Bloc de réglages `key` de `arena_fonderie.json` ({} si absent).
func _decor_cfg(key: String) -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return GameData.get_domain("arena_fonderie").get(key, {}) as Dictionary


func _pier(h: Node3D, x: float, i: int, side: int) -> void:
	_box(h, Vector3(PIER, WALL_TOP, PIER_DEPTH), Vector3(x, WALL_TOP * 0.5, PIER_Z), stone)
	_box(h, Vector3(PIER + 0.35, 1.0, PIER_DEPTH + 0.3), Vector3(x, 0.5, PIER_Z), stone)        # socle
	_box(h, Vector3(PIER + 0.25, 0.3, PIER_DEPTH + 0.2), Vector3(x, SPRING, PIER_Z), stone)      # imposte
	# renfort d'acier : deux montants + croisillons en X + traverses, boulonnés sur la face
	var z := PIER_Z - PIER_DEPTH * 0.5 - 0.08
	var top := SPRING + 2.4
	for s: float in [-1.0, 1.0]:
		_box(h, Vector3(0.14, top - 1.0, 0.14), Vector3(x + 0.58 * s, 1.0 + (top - 1.0) * 0.5, z), rust)
	var step := 2.0
	var y := 1.2
	while y + step <= top + 0.01:
		_box(h, Vector3(1.3, 0.12, 0.14), Vector3(x, y, z), rust)
		var a := _box(h, Vector3(0.09, step * 1.18, 0.09), Vector3(x, y + step * 0.5, z - 0.02), rust)
		a.rotation.z = 0.52
		var b := _box(h, Vector3(0.09, step * 1.18, 0.09), Vector3(x, y + step * 0.5, z - 0.02), rust)
		b.rotation.z = -0.52
		y += step
	_box(h, Vector3(1.3, 0.12, 0.14), Vector3(x, y, z), rust)
	# un pilier sur trois : descente de tuyau qui plonge dans le sol au pied du muret
	if (i + side) % 3 == 1:
		var px := x + 0.95
		_pipe(h, Vector3(px, 0.0, 0.95), Vector3(px, SPRING + 1.5, 0.95), 0.26, rust)
		_pipe(h, Vector3(px, SPRING + 1.5, 0.95), Vector3(px, SPRING + 1.5, ALCOVE - 0.7), 0.26, rust)
	# (néons verticaux des piliers retirés le 2026-12-14 : vus de la caméra de jeu, ils faisaient des barres pâles en
	# bord d'écran ; DA § 6, plus de tubes « façon atelier » ; seules les lampes sous les arcs restent)


## Travée : ogive + tympan + contenu de l'alcôve + néon suspendu.
func _bay(h: Node3D, x: float, bay: float, kind: int, i: int) -> void:
	var span := bay - PIER
	var arch := MeshInstance3D.new()
	arch.mesh = _ogive_mesh(span, 0.6, PIER_DEPTH, true)
	arch.material_override = stone
	h.add_child(arch)
	arch.position = Vector3(x, SPRING, PIER_Z - PIER_DEPTH * 0.5)
	# lampe suspendue sous l'arc + sa lumière (sans ombre), couleurs : `alcoves > neon_color, light_color`
	var ny := SPRING + 0.4
	_neon_tube(h, Vector3(x - 0.9, ny, PIER_Z + 0.6), Vector3(x + 0.9, ny, PIER_Z + 0.6), true)
	for s: float in [-1.0, 1.0]:
		_box(h, Vector3(0.02, SPRING + span * 0.45 - ny, 0.02), Vector3(x + s * 0.8, (ny + SPRING + span * 0.45) * 0.5, PIER_Z + 0.6), steel)
	var alc := _alcoves()
	var l := OmniLight3D.new()
	l.light_color = Color(str(alc.get("light_color", "#DBEDFF")))
	l.light_energy = float(alc.get("light_energy", 1.3))
	l.omni_range = float(alc.get("light_range", 8.5))
	l.omni_attenuation = float(alc.get("light_attenuation", 1.4))
	l.light_specular = float(alc.get("light_specular", 0.5))
	l.light_volumetric_fog_energy = float(alc.get("light_fog_energy", 1.0))
	h.add_child(l)
	# Profondeur (m depuis la face du muret) : au fond, la lumière dessine la machine et le mur au lieu de la seule arcade
	l.position = Vector3(x, ny - float(alc.get("light_drop", 0.4)), float(alc.get("light_z", PIER_Z + 1.2)))
	var door := _door_cfg()
	if not door.is_empty() and int(door.get("side", -1)) == _cur_side and int(door.get("bay", -1)) == i:
		# derrière la porte, la lumière froide de l'alcôve blanchissait la brèche : lueur de forge à la place
		l.name = "PorteAlcove"
		l.light_color = Color(str(door.get("light_color", "#FF6A1A")))
		l.light_energy = float(door.get("light_energy", 0.6))
		# Porte de forge dans l'arcade (alcôve vide derrière : le Contremaître s'y tient avant d'enfoncer la porte)
		if not Engine.is_editor_hint():
			ForgeDoor.place(h, Transform3D(Basis(Vector3.UP, PI), Vector3(x, 0.0, float(door.get("z", PIER_Z + 0.2)))), {},
					float(door.get("vault_m", 4.0)))
		return
	var furnace := _forge_cfg().get("furnace", {}) as Dictionary
	if not furnace.is_empty() and int(furnace.get("side", -1)) == _cur_side and int(furnace.get("bay", -1)) == i:
		_furnace(h, x, furnace)
		return
	match kind:
		0:
			_press(h, Vector3(x, 0, ALCOVE - 2.3), i)
		1:
			_tank(h, Vector3(x - 1.3, 0, ALCOVE - 1.7))
			_tank(h, Vector3(x + 1.5, 0, ALCOVE - 1.9), 0.7)
		2:
			# réserve de caisses d'acier cerclées (refonte 2026-12-10 : remplace l'armoire-pavé) + coudes de tuyaux
			var store := Node3D.new()
			h.add_child(store)
			store.position = Vector3(x, 0, ALCOVE - 1.5)
			FonderieIslands._crates(store, Vector3(3.0, 1.5, 2.2), {"metal": _plate_mat(), "rust": rust})
			_pipe(h, Vector3(x - 0.8, 1.1, ALCOVE - 1.2), Vector3(x - 0.8, 2.8, ALCOVE - 1.2), 0.2, rust)
			_pipe(h, Vector3(x + 0.8, 1.1, ALCOVE - 1.2), Vector3(x + 0.8, 4.1, ALCOVE - 1.2), 0.14, steel)
	if steam:
		_steam(h, Vector3(x + 1.6 * (1 if i % 2 == 0 else -1), 0.3, ALCOVE - 2.0), 14, 0.8)


## Presse hydraulique d'alcôve (refonte 2026-12-10 : colonnes tournées au lieu de pavés) : massif de pierre à corniche,
## table d'acier, deux colonnes rondes à bagues et chapiteaux, sommier à goussets boulonnés, vérin tourné à brides,
## coulisseau, flexibles. Hauteurs comme avant (sommier à 6,6 m).
func _press(h: Node3D, p: Vector3, i: int) -> void:
	# modèle Blender détaillé s'il existe (tools/blender/fonderie/build_props.py > presse), sinon la version ci-dessous
	var at := Node3D.new()
	h.add_child(at)
	at.position = p
	if FonderieIslands.place_module(at, "presse", FonderieIslands.MODULE_NOMINAL["presse"],
			{"rust": rust, "steel": steel, "stone": stone, "metal": _plate_mat()}):
		return
	at.queue_free()
	_box(h, Vector3(3.8, 1.0, 2.6), p + Vector3(0, 0.5, 0), stone)                         # massif
	_box(h, Vector3(4.0, 0.14, 2.8), p + Vector3(0, 0.93, 0), stone)                       # corniche
	_box(h, Vector3(3.2, 0.25, 2.2), p + Vector3(0, 1.12, 0), steel)                       # table
	var col := FonderieIslands.lathe([Vector2(0.0, 0.0), Vector2(0.42, 0.0), Vector2(0.42, 0.16), Vector2(0.3, 0.24),
		Vector2(0.26, 0.3), Vector2(0.26, 5.0), Vector2(0.34, 5.1), Vector2(0.38, 5.3), Vector2(0.0, 5.3)], 12)
	var collar := FonderieIslands.lathe([Vector2(0.26, 0.0), Vector2(0.33, 0.03), Vector2(0.33, 0.15), Vector2(0.26, 0.18)], 12)
	for s: float in [-1.0, 1.0]:
		var c := MeshInstance3D.new()
		c.mesh = col
		c.material_override = steel
		h.add_child(c)
		c.position = p + Vector3(1.45 * s, 1.25, 0)
		for y: float in [2.0, 3.6, 5.2]:                                                    # bagues
			var r := MeshInstance3D.new()
			r.mesh = collar
			r.material_override = rust
			h.add_child(r)
			r.position = p + Vector3(1.45 * s, y, 0)
	_box(h, Vector3(3.8, 0.9, 1.0), p + Vector3(0, 6.6, 0), rust)                           # sommier
	_box(h, Vector3(4.0, 0.12, 1.2), p + Vector3(0, 7.11, 0), steel)
	for s: float in [-1.0, 1.0]:                                                            # goussets et boulons
		var g := _box(h, Vector3(0.9, 0.7, 0.08), p + Vector3(1.1 * s, 6.0, -0.46), rust)
		g.rotation.z = 0.6 * s
		for k in 3:
			_box(h, Vector3(0.1, 0.1, 0.08), p + Vector3(s * (0.6 + 0.5 * k), 6.85, -0.53), steel)
	var ram_y := 3.0 + 0.35 * float(i % 3)
	_box(h, Vector3(2.4, 0.55, 1.4), p + Vector3(0, ram_y, 0), rust)                         # coulisseau
	_box(h, Vector3(2.6, 0.1, 1.5), p + Vector3(0, ram_y - 0.3, 0), steel)
	# vérin tourné : chemise à brides, tige polie qui descend au coulisseau
	var jack := MeshInstance3D.new()
	var tall := 6.15 - ram_y
	jack.mesh = FonderieIslands.lathe([Vector2(0.0, 0.0), Vector2(0.18, 0.0), Vector2(0.18, tall * 0.45),
		Vector2(0.42, tall * 0.45), Vector2(0.42, tall * 0.5), Vector2(0.36, tall * 0.52), Vector2(0.36, tall * 0.94),
		Vector2(0.46, tall * 0.94), Vector2(0.46, tall), Vector2(0.0, tall)], 14)
	jack.material_override = steel
	h.add_child(jack)
	jack.position = p + Vector3(0, ram_y + 0.27, 0)
	_pipe(h, p + Vector3(1.9, 6.4, 0.3), p + Vector3(1.9, 6.4, 1.6), 0.15, rust)
	_pipe(h, p + Vector3(0.45, ram_y + tall * 0.75, 0.0), p + Vector3(1.1, ram_y + tall * 0.75, 0.9), 0.06, rust)


func _tank(h: Node3D, p: Vector3, s := 1.0) -> void:
	var t := MeshInstance3D.new()
	var cm := CapsuleMesh.new()
	cm.radius = 0.9 * s
	cm.height = 3.8 * s
	t.mesh = cm
	t.material_override = steel
	h.add_child(t)
	t.position = p + Vector3(0, 1.9 * s + 0.2, 0)
	for y: float in [1.0, 2.0, 3.0]:
		var ring := MeshInstance3D.new()
		var tm := TorusMesh.new()
		tm.inner_radius = 0.88 * s
		tm.outer_radius = 0.99 * s
		ring.mesh = tm
		ring.material_override = rust
		h.add_child(ring)
		ring.position = p + Vector3(0, y * s + 0.2, 0)
	_box(h, Vector3(2.0 * s, 0.25, 2.0 * s), p + Vector3(0, 0.12, 0), stone)
	_pipe(h, p + Vector3(0, 3.6 * s, 0), p + Vector3(0, 3.6 * s, 1.0), 0.14, rust)


## Tour d'angle : massif de pierre, gros tuyau vertical et coude, néon.
func _corner(c: Vector3) -> void:
	var p := Vector3(c.x * (half + 2.6), 0, c.z * (half + 2.6))
	_box(_root, Vector3(4.2, WALL_TOP + 3.5, 4.2), p + Vector3(0, (WALL_TOP + 3.5) * 0.5, 0), stone)
	_box(_root, Vector3(4.8, 0.6, 4.8), p + Vector3(0, WALL_TOP + 3.8, 0), stone)
	for k in 4:
		var a := k * PI * 0.5
		_box(_root, Vector3(1.0, 1.0, 1.0), p + Vector3(cos(a) * 1.9, WALL_TOP + 4.6, sin(a) * 1.9), stone)
	var inward := Vector3(-c.x, 0, -c.z).normalized()
	var base := p + inward * 2.9
	_pipe(_root, base, base + Vector3(0, 9.5, 0), 0.45, rust)
	_pipe(_root, base + Vector3(0, 9.5, 0), base + Vector3(0, 9.5, 0) - inward * 2.2, 0.45, rust)


## Silhouettes de château dans la brume, au-delà des murs.
func _castle() -> void:
	# Rendu AAA du 2026-12-07 : les blocs nus deviennent des donjons crénelés, tourelles d'angle à flèche, meurtrières et
	# courtines crénelées (moodboard : silhouette gothique découpée dans la brume). Tout est fusionné en deux maillages
	# (pierre lointaine, ouvertures sombres) : deux appels de dessin pour tout le château, ombres coupées (trop loin).
	var spots := [Vector3(-24, 0, -64), Vector3(-6, 0, -72), Vector3(16, 0, -66), Vector3(38, 0, -60),
		Vector3(-62, 0, -26), Vector3(64, 0, 12), Vector3(-62, 0, 32), Vector3(12, 0, 68)]
	# places pensées pour la cour de 48 m : écartées avec la cour (Débordement à 80 m, 2026-12-18 : à l'échelle d'origine
	# la courtine montait juste derrière le mur du fond, cachait les créneaux et brouillait la ligne de ciel)
	var spread := maxf(half / 24.0, 1.0)
	for k in spots.size():
		spots[k] = (spots[k] as Vector3) * spread
	var body := SurfaceTool.new()
	body.begin(Mesh.PRIMITIVE_TRIANGLES)
	var holes := SurfaceTool.new()
	holes.begin(Mesh.PRIMITIVE_TRIANGLES)
	var windows := SurfaceTool.new()
	windows.begin(Mesh.PRIMITIVE_TRIANGLES)
	var ccfg := _decor_cfg("castle")
	var lit_every := int(ccfg.get("lit_every", 0))
	var i := 0
	for s: Vector3 in spots:
		var ht := 22.0 + float((i * 37) % 17)
		# repère du donjon : -Z vers le centre de la cour (la face vue depuis l'arène)
		var t := Transform3D(Basis.looking_at(Vector3(-s.x, 0.0, -s.z).normalized()), s)
		_castle_box(body, t, Vector3(9, ht, 9), Vector3(0, ht * 0.5, 0))
		_castle_merlons(body, t, Vector2(9.6, 9.6), ht, 1.4)
		# tourelle d'angle (côté cour) et sa flèche
		var tw := Vector3(3.9, 0, -3.9) if i % 2 == 0 else Vector3(-3.9, 0, -3.9)
		var th := ht + 6.0 + float(i % 3) * 2.0
		_castle_box(body, t, Vector3(3.2, th, 3.2), tw + Vector3(0, th * 0.5, 0))
		_castle_cone(body, t, tw + Vector3(0, th, 0), 2.1, 8.0 + float(i % 2) * 3.0)
		# beffroi et sa flèche (silhouette d'origine)
		_castle_box(body, t, Vector3(4, 10, 4), Vector3(2.5, ht + 5.0, 1.0))
		_castle_merlons(body, t, Vector2(4.4, 4.4), ht + 10.0, 0.9, Vector3(2.5, 0, 1.0))
		_castle_cone(body, t, Vector3(2.5, ht + 10.0, 1.0), 2.4, 7.0)
		# meurtrières en ogive simplifiée sur la face vue ; quelques-unes éclairées de l'intérieur (lueur chaude ténue :
		# le château est habité, l'échelle se lit dans la brume ; `castle > lit_every`)
		for k in 3:
			for r in 2:
				var lit := lit_every > 0 and (i * 6 + k * 2 + r) % lit_every == 0
				_castle_box(windows if lit else holes, t, Vector3(0.7, 2.6, 0.3), Vector3(-2.4 + k * 2.4, ht * (0.45 + r * 0.28), -4.55))
		# talus au pied, cordons, contreforts d'angle et mâchicoulis : le donjon n'est plus une boîte
		_castle_box(body, t, Vector3(10.6, 3.2, 10.6), Vector3(0, 1.6, 0))
		for f: float in [0.36, 0.7]:
			_castle_box(body, t, Vector3(9.5, 0.45, 9.5), Vector3(0, ht * f, 0))
		for sx: float in [-1.0, 1.0]:
			_castle_box(body, t, Vector3(1.3, ht * 0.62, 1.6), Vector3(sx * 4.2, ht * 0.31, -4.9))
			_castle_box(body, t, Vector3(1.0, 2.2, 1.0), Vector3(sx * 4.2, ht * 0.62 + 1.1, -4.75))
		for k in 8:
			_castle_box(body, t, Vector3(0.5, 0.9, 0.7), Vector3(-3.95 + k * 1.13, ht - 0.45, -4.75))
		_castle_box(body, t, Vector3(9.9, 0.5, 9.9), Vector3(0, ht - 0.05, 0))
		# courtine crénelée vers le donjon voisin
		_castle_box(body, t, Vector3(26, 14, 3), Vector3(13, 7, 4))
		_castle_merlons(body, t, Vector2(26, 3.2), 14.0, 1.2, Vector3(13, 0, 4), true)
		i += 1
	var lit_mat := _castle_window_mat(ccfg)
	for st: SurfaceTool in [body, holes, windows]:
		if st == windows and lit_every <= 0:
			continue
		st.generate_normals()
		var mi := MeshInstance3D.new()
		mi.mesh = st.commit()
		if mi.mesh == null or mi.mesh.get_surface_count() == 0:
			continue
		mi.name = "ChateauFenetres" if st == windows else ("Chateau" if st == body else "ChateauOuvertures")
		mi.material_override = far if st == body else (lit_mat if st == windows else _castle_hole_mat())
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		_root.add_child(mi)


## Boîte du château (`size` centrée en `pos`, repère local `t`) ajoutée au maillage fusionné.
func _castle_box(st: SurfaceTool, t: Transform3D, size: Vector3, pos: Vector3) -> void:
	var b := BoxMesh.new()
	b.size = size
	st.append_from(b, 0, t * Transform3D(Basis.IDENTITY, pos))


## Flèche conique à 8 pans, base en `pos`.
func _castle_cone(st: SurfaceTool, t: Transform3D, pos: Vector3, radius: float, height: float) -> void:
	var c := CylinderMesh.new()
	c.top_radius = 0.0
	c.bottom_radius = radius
	c.height = height
	c.radial_segments = 8
	c.rings = 1
	st.append_from(c, 0, t * Transform3D(Basis.IDENTITY, pos + Vector3(0, height * 0.5, 0)))


## Créneaux sur le pourtour d'un rectangle `size` (x, z) au sommet `top` ; `front_only` : une seule rangée (courtine).
func _castle_merlons(st: SurfaceTool, t: Transform3D, size: Vector2, top: float, m: float, at := Vector3.ZERO,
		front_only := false) -> void:
	# Créneaux posés DANS le pourtour, sur un parapet en encorbellement : vus de loin, ils débordaient des angles et se
	# lisaient en cubes flottants (juge extérieur du 2026-12-18)
	var lip := m * 0.3
	var slab := m * 0.5
	var depth := size.y if not front_only else m
	_castle_box(st, t, Vector3(size.x + lip * 2.0, slab, depth + lip * 2.0),
		at + Vector3(0, top + slab * 0.5, -size.y * 0.5 + depth * 0.5 if front_only else 0.0))
	var base := top + slab
	var hx := size.x * 0.5 + lip - m * 0.5
	var hz := size.y * 0.5 + lip - m * 0.5
	var nx := maxi(int(size.x / (m * 2.0)), 2)
	var nz := maxi(int(size.y / (m * 2.0)), 2)
	for k in nx + 1:
		var x := -hx + k * hx * 2.0 / nx
		_castle_box(st, t, Vector3(m, m, m), at + Vector3(x, base + m * 0.5, -hz))
		if not front_only:
			_castle_box(st, t, Vector3(m, m, m), at + Vector3(x, base + m * 0.5, hz))
	if front_only:
		return
	for k in range(1, nz):
		var z := -hz + k * hz * 2.0 / nz
		for sx: float in [-1.0, 1.0]:
			_castle_box(st, t, Vector3(m, m, m), at + Vector3(hx * sx, base + m * 0.5, z))


## Fenêtres éclairées du château (`arena_fonderie.json > castle` : `window_color`, `window_energy`) : lueur cuivre
## ambrée ténue (DA § 6, lampes de la Fonderie #E8A25A), sous le seuil du bloom pour rester une lueur lointaine.
func _castle_window_mat(cfg: Dictionary) -> StandardMaterial3D:
	var m := _painted(Color(0.03, 0.025, 0.02), 0.0, 1.0, 0.0)
	m.emission_enabled = true
	m.emission = Color(str(cfg.get("window_color", "#E8A25A")))
	m.emission_energy_multiplier = float(cfg.get("window_energy", 0.8))
	return m


## Ouvertures du château : plus sombres que la pierre lointaine, sans lumière (la brume les adoucit).
func _castle_hole_mat() -> StandardMaterial3D:
	return _painted(Color(0.035, 0.04, 0.05), 0.0, 1.0, 0.0)


## Socles : pierre « peinte », 8 équerres rouillées, marche basse (visuelle, 18 cm).
func _dress_plinths() -> void:
	for np in plinths:
		var body := get_node_or_null(np) as Node3D
		if body == null:
			continue
		var mi := body.get_node_or_null("Mesh") as MeshInstance3D
		if mi == null or not (mi.mesh is CylinderMesh):
			continue
		if not Engine.is_editor_hint():
			mi.material_override = stone   # pas dans l'éditeur : ne pas modifier la scène enregistrée
		var cm := mi.mesh as CylinderMesh
		var holder := Node3D.new()
		_root.add_child(holder)
		holder.global_transform = mi.global_transform
		for k in 8:
			var a := TAU * (k + 0.5) / 8.0
			var b := _box(holder, Vector3(0.6, cm.height + 0.08, 0.2), Vector3(sin(a), 0.0, cos(a)) * (cm.bottom_radius * 0.93), rust)
			b.rotation.y = a
		var step := MeshInstance3D.new()
		var sm := CylinderMesh.new()
		sm.top_radius = cm.bottom_radius + 0.3
		sm.bottom_radius = cm.bottom_radius + 0.36
		sm.height = 0.18
		sm.radial_segments = 8
		step.mesh = sm
		step.material_override = stone
		holder.add_child(step)
		step.position.y = -cm.height * 0.5 + 0.09
		# dessus (refonte 2026-12-10) : plaque d'acier PBR octogonale en retrait, bordée d'une cornière ; ceinture d'acier
		# rivetée à mi-hauteur du flanc (le socle ne lit plus comme un cylindre nu)
		var r_top := cm.top_radius
		var top := MeshInstance3D.new()
		top.mesh = FonderieIslands.lathe([Vector2(0.0, 0.0), Vector2(r_top - 0.42, 0.0), Vector2(r_top - 0.36, 0.035),
			Vector2(r_top - 0.3, 0.035)], 8)
		top.material_override = _plate_mat()
		holder.add_child(top)
		top.position.y = cm.height * 0.5 + 0.002
		var band := MeshInstance3D.new()
		var rb := cm.bottom_radius + 0.03
		band.mesh = FonderieIslands.lathe([Vector2(rb, 0.0), Vector2(rb + 0.02, 0.02), Vector2(rb + 0.02, 0.16),
			Vector2(rb, 0.18)], 8)
		band.material_override = steel
		holder.add_child(band)
		band.position.y = -0.12
		for k in 16:
			var a := TAU * (k + 0.5) / 16.0
			var rivet := _box(holder, Vector3(0.06, 0.06, 0.04), Vector3(sin(a), 0.0, cos(a)) * (rb + 0.03) + Vector3(0, -0.03, 0), rust)
			rivet.rotation.y = a


## Tôle d'acier PBR du dessus des socles (même matière CC0 que les îlots, `arena_fonderie.json > islands`).
func _plate_mat() -> StandardMaterial3D:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return FonderieIslands._metal(GameData.get_domain("arena_fonderie").get("islands", {}) as Dictionary)


# --- Feux de forge et haut-fourneau (audit AAA 2026-12-09, constat 6 : éclairage plat) ------------------------
# Clé chaude et rasante : feux de forge posés en BORD de piste, derrière le muret (hors collision, hors aire de jeu),
# qui posent des flaques de lumière orangée sur les bords et les arcades ; le centre reste sombre et mat pour les
# télégraphes (art bible § 0 et § 6). Point focal : la gueule du haut-fourneau dans une alcôve nord, face à la caméra de
# départ, avec sa coulée. Énergie, couleur et portée des lumières : `arena_fonderie.json > lighting_peint > brazier_*`
# et `focal_*` (posées par arena_look.gd > _set_braziers) ; formes et couleurs des braises : `arena_fonderie.json > forges`.

## Réglages des feux de forge (`arena_fonderie.json > forges`, {} si absent : aucun feu).
## Porte de forge de l'arène (`arena_fonderie.json > boss_door` : côté, travée, profondeur) ; {} = pas de porte.
func _door_cfg() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return GameData.get_domain("arena_fonderie").get("boss_door", {}) as Dictionary


func _forge_cfg() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return GameData.get_domain("arena_fonderie").get("forges", {}) as Dictionary


## Feux de forge : pour chaque côté, un foyer au milieu des travées listées en `forges.x` (m le long du mur), à
## `forges.z` m derrière la face intérieure du muret.
func _forges() -> void:
	var cfg := _forge_cfg()
	if cfg.is_empty():
		return
	_forges_root = Node3D.new()
	_forges_root.name = "Forges"
	add_child(_forges_root)
	for side in 4:
		var h := Node3D.new()
		h.name = "ForgesCote%d" % side
		_forges_root.add_child(h)
		h.rotation.y = side * PI * 0.5
		h.position = Vector3(0, 0, half).rotated(Vector3.UP, side * PI * 0.5)
		for x: Variant in cfg.get("x", []):
			_forge(h, Vector3(float(x), 0.0, float(cfg.get("z", 1.4))), cfg)
	set_process(not Engine.is_editor_hint() and not _forge_lights.is_empty())


## Un foyer (refonte du décor, 2026-12-10 : les « boules de lumière » deviennent un vrai brasero) : socle de pierre à
## corniche, vasque de fonte tournée (pied, fût, collerette, lèvre évasée, 6 nervures), lit de braises en éclats
## incandescents, trois langues de flamme EN VOLUME (`fx_fire_volume.gdshader`, comme le feu de Sévère) et des
## étincelles qui montent ; lumière « Brasero<n> ». Formes : `arena_fonderie.json > forges` (flame_*, sparks).
func _forge(h: Node3D, foot: Vector3, cfg: Dictionary) -> void:
	var base_h := float(cfg.get("base_height", 0.9))
	_box(h, Vector3(1.3, base_h, 1.1), foot + Vector3(0, base_h * 0.5, 0), stone)
	_box(h, Vector3(1.5, 0.14, 1.3), foot + Vector3(0, base_h - 0.07, 0), stone)     # corniche
	_box(h, Vector3(1.5, 0.2, 1.3), foot + Vector3(0, 0.1, 0), stone)                # plinthe
	var bowl := MeshInstance3D.new()
	bowl.mesh = brazier_mesh()
	bowl.material_override = steel
	h.add_child(bowl)
	bowl.position = foot + Vector3(0, base_h, 0)
	for k in 6:   # nervures de fonte le long de la paroi du bol (penchées comme elle, ≈ 52° de la verticale)
		var a := TAU * k / 6.0
		var rib := _box(h, Vector3(0.06, 0.5, 0.09), foot + Vector3(cos(a) * 0.55, base_h + 0.52, sin(a) * 0.55), rust)
		rib.basis = Basis(Vector3.UP, -a) * Basis(Vector3.BACK, -0.9)
	# lit de braises : éclats incandescents tassés dans la vasque (pas un disque plat)
	var ember_mat := _fire_mat(Color(str(cfg.get("ember_color", "#FF6A1F"))), float(cfg.get("ember_energy", 3.0)))
	for k in 7:
		var a := TAU * (k + 0.3) / 7.0
		var lump := MeshInstance3D.new()
		lump.mesh = FxMeshes.rock_shard(0.22, 0.13, 5, k)
		lump.material_override = ember_mat
		lump.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		h.add_child(lump)
		var r := 0.12 + 0.2 * float(k % 3) / 2.0
		lump.position = foot + Vector3(cos(a) * r, base_h + 0.62, sin(a) * r)
		lump.basis = Basis(Vector3.UP, a * 1.7) * Basis(Vector3.RIGHT, 1.2 + 0.3 * sin(k * 2.0))
	var pivot := Node3D.new()
	h.add_child(pivot)
	pivot.position = foot + Vector3(0, base_h + 0.66, 0)
	var flame_h := float(cfg.get("flame_height", 1.5))
	var n_tongues := int(cfg.get("flame_tongues", 3))
	for k in n_tongues:
		var t := MeshInstance3D.new()
		var main := k == 0
		var hgt := flame_h * (1.0 if main else 0.62 + 0.12 * k)
		t.mesh = FxMeshes.flame_tongue(hgt, (0.34 if main else 0.22), 0.25 + 0.1 * k, 0.0 if main else 0.18 * (1.0 if k % 2 == 0 else -1.0))
		t.material_override = _flame_mat(cfg, float(k) * 1.7 + foot.x * 0.13)
		t.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		pivot.add_child(t)
		var a := TAU * k / maxf(n_tongues, 1) + 0.6
		t.position = Vector3.ZERO if main else Vector3(cos(a) * 0.2, 0.0, sin(a) * 0.2)
		t.rotation.y = a
	if steam:   # étincelles (présentation ; coupées avec la vapeur sur machine modeste et pour les captures fixes)
		pivot.add_child(_sparks(cfg))
	_forge_flames.append(pivot)
	var l := OmniLight3D.new()
	l.name = "Brasero%d" % (_forge_lights.size() + 1)
	l.light_color = Color(str(cfg.get("ember_color", "#FF6A1F")))
	l.light_energy = 3.0
	l.omni_range = 10.0
	l.omni_attenuation = float(cfg.get("light_attenuation", 0.9))
	l.shadow_enabled = false
	l.light_specular = float(cfg.get("light_specular", 0.2))
	l.set_meta(&"base_energy", l.light_energy)
	h.add_child(l)
	# un peu en avant du foyer, côté cour : la flaque de lumière tombe sur le bord de la piste et sur l'arcade
	l.position = foot + Vector3(0, float(cfg.get("light_height", 2.2)), -float(cfg.get("light_forward", 0.6)))
	_forge_lights.append(l)


## Haut-fourneau (point focal) : massif de pierre dans l'alcôve, gueule incandescente, hotte de rouille, coulée qui
## descend vers le muret ; lumière « LueurFocale » (couleur, énergie, portée : `lighting_peint > focal_*`).
func _furnace(h: Node3D, x: float, f: Dictionary) -> void:
	var w := float(f.get("width", 4.6))
	var tall := float(f.get("height", 5.4))
	var z := ALCOVE - 1.7
	# Refonte 2026-12-10 (fini le pavé de pierre) : cuve octogonale de pierre qui s'effile, cerclée de trois frettes
	# d'acier, posée sur un soubassement à corniche ; gueule encadrée d'un linteau et de jambages de fonte ; cheminée
	# tronconique de tôle rivetée jusqu'au bandeau ; hauteur et largeur : `forges.furnace`.
	var rb := w * 0.5
	_box(h, Vector3(w + 0.4, 0.6, 3.0), Vector3(x, 0.3, z), stone)
	_box(h, Vector3(w + 0.6, 0.14, 3.2), Vector3(x, 0.67, z), stone)
	var body := MeshInstance3D.new()
	body.mesh = FonderieIslands.lathe([Vector2(0.0, 0.0), Vector2(rb, 0.0), Vector2(rb * 0.96, tall * 0.55),
		Vector2(rb * 0.8, tall - 0.74), Vector2(rb * 0.86, tall - 0.74), Vector2(rb * 0.86, tall - 0.5),
		Vector2(rb * 0.5, tall - 0.5), Vector2(0.0, tall - 0.5)], 8)
	body.material_override = stone
	h.add_child(body)
	body.position = Vector3(x, 0.74, z)
	body.rotation.y = PI / 8.0   # un pan (pas une arête) face à la cour
	for t: float in [0.18, 0.5, 0.8]:
		var y := (tall - 0.74) * t
		var r := lerpf(rb, rb * 0.8, t) + 0.02
		var hoop := MeshInstance3D.new()
		hoop.mesh = FonderieIslands.lathe([Vector2(r, 0.0), Vector2(r + 0.06, 0.04), Vector2(r + 0.06, 0.22), Vector2(r, 0.26)], 8)
		hoop.material_override = steel
		h.add_child(hoop)
		hoop.position = Vector3(x, 0.74 + y, z)
		hoop.rotation.y = PI / 8.0
	var stack := MeshInstance3D.new()
	var stack_h := WALL_TOP - tall - 0.3
	stack.mesh = FonderieIslands.lathe([Vector2(rb * 0.55, 0.0), Vector2(rb * 0.34, stack_h * 0.3), Vector2(rb * 0.3, stack_h),
		Vector2(rb * 0.36, stack_h), Vector2(rb * 0.36, stack_h + 0.25), Vector2(rb * 0.3, stack_h + 0.25)], 10)
	stack.material_override = rust
	h.add_child(stack)
	stack.position = Vector3(x, tall + 0.24, z)
	# encadrement de la gueule : linteau et jambages de fonte, boulons
	var mh := float(f.get("mouth_height", 1.8))
	var front := z - rb * cos(PI / 8.0)
	_box(h, Vector3(w * 0.62, 0.3, 0.3), Vector3(x, 0.4 + mh + 0.15, front - 0.05), steel)
	for sgn: float in [-1.0, 1.0]:
		_box(h, Vector3(0.24, mh + 0.3, 0.3), Vector3(x + sgn * w * 0.28, 0.4 + mh * 0.5, front - 0.05), steel)
		for k in 3:
			_box(h, Vector3(0.08, 0.08, 0.06), Vector3(x + sgn * w * 0.28, 0.7 + k * mh * 0.35, front - 0.22), rust)
	var mouth_col := Color(str(f.get("mouth_color", "#FF7A2A")))
	# gueule en métal en fusion animé (fonderie_molten.gdshader, 2026-12-14) : plus un aplat émissif
	# hors de « Generated » : la fusion par matériau ramènerait les sommets dans le repère du lot et le shader, qui
	# lit les coordonnées locales de la boîte, perdrait la gueule (même repère que le côté `h`)
	var molten := Node3D.new()
	molten.name = "MetalEnFusion"
	add_child(molten)
	molten.transform = h.transform
	_molten_root = molten
	var mouth_size := Vector3(w * 0.5, mh, 0.1)
	var mouth := _box(molten, mouth_size, Vector3(x, 0.4 + mh * 0.5, front - 0.02),
		_molten_mat(f, 0, mouth_size, float(f.get("mouth_energy", 5.0))))
	mouth.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	# coulée de métal en fusion : rigole émissive de la gueule jusqu'au pied du muret (derrière lui : hors du jeu)
	var run_from := front - 0.07
	var run_to := float(f.get("run_to", 0.9))
	var run_size := Vector3(float(f.get("run_width", 0.45)), 0.03, run_from - run_to)
	var run := _box(molten, run_size, Vector3(x, 0.02, (run_from + run_to) * 0.5),
		_molten_mat(f, 1, run_size, float(f.get("run_energy", 3.0))))
	run.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_box(h, Vector3(float(f.get("run_width", 0.45)) + 0.3, 0.06, run_from - run_to), Vector3(x, 0.0, (run_from + run_to) * 0.5), steel)
	var l := OmniLight3D.new()
	l.name = "LueurFocale"
	l.light_color = mouth_col
	l.light_energy = 6.0
	l.omni_range = 16.0
	l.omni_attenuation = float(f.get("light_attenuation", 0.8))
	l.shadow_enabled = false
	l.light_specular = 0.2
	h.add_child(l)
	l.position = Vector3(x, float(f.get("light_height", 2.4)), float(f.get("light_z", 1.6)))
	# la lueur respire avec le four (même battement lent que le shader, `furnace.breathe`)
	_focal_light = l
	_focal_breathe = float(f.get("breathe", 0.18))
	set_process(true)


## Matériau de métal en fusion (`fonderie_molten.gdshader`) : `kind` 0 = gueule, 1 = coulée ; couleurs et animation :
## `forges.furnace > molten_*`, `breathe`, `crust`.
## Exemple : `_molten_mat(furnace, 0, Vector3(2.3, 1.8, 0.1), 5.0)` pour la gueule.
func _molten_mat(f: Dictionary, kind: int, box_size: Vector3, energy: float) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = MOLTEN_SHADER
	m.set_shader_parameter("noise_tex", FIRE_NOISE)
	m.set_shader_parameter("mode", kind)
	m.set_shader_parameter("size", box_size)
	m.set_shader_parameter("energy", energy)
	m.set_shader_parameter("deep_color", Color(str(f.get("molten_deep", "#3A1405"))))
	m.set_shader_parameter("body_color", Color(str(f.get("mouth_color", "#FF7A2A"))))
	m.set_shader_parameter("core_color", Color(str(f.get("molten_core", "#FFE39E"))))
	m.set_shader_parameter("scroll", float(f.get("molten_scroll", 0.35)) * (1.0 if kind == 0 else 0.6))
	m.set_shader_parameter("breathe", float(f.get("breathe", 0.18)))
	m.set_shader_parameter("crust", float(f.get("crust", 0.55)))
	return m


func _fire_mat(color: Color, energy: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = Color.BLACK
	m.emission_enabled = true
	m.emission = color
	m.emission_energy_multiplier = energy
	return m


## Feu en volume d'un brasero (`fx_fire_volume.gdshader`, flamme entretenue) : rampe orange de feu (code couleur du
## jeu : orange = feu), énergie `forges.flame_energy`.
func _flame_mat(cfg: Dictionary, seed: float) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = FIRE_SHADER
	m.set_shader_parameter("noise_tex", FIRE_NOISE)
	var cols: Array = cfg.get("flame_colors", ["#FF9A3C", "#FFD08A"])
	m.set_shader_parameter("deep_color", Color(str(cfg.get("flame_deep", "#7A1E06"))))
	m.set_shader_parameter("body_color", Color(str(cols[0])))
	m.set_shader_parameter("core_color", Color(str(cols[cols.size() - 1])))
	var e := float(cfg.get("flame_energy", 4.0)) * 0.45
	m.set_shader_parameter("energy", e)
	m.set_shader_parameter("core_energy", e * 2.0)
	m.set_shader_parameter("persistent", 1.0)
	m.set_shader_parameter("scroll", float(cfg.get("flame_scroll", 1.1)))
	m.set_shader_parameter("seed", seed)
	return m


## Étincelles d'un brasero : petites braises additives qui montent en tournoyant et s'éteignent (`forges.sparks`).
func _sparks(cfg: Dictionary) -> CPUParticles3D:
	var ps := CPUParticles3D.new()
	ps.amount = int(cfg.get("sparks", 14))
	ps.lifetime = 1.6
	ps.preprocess = 1.6
	ps.direction = Vector3.UP
	ps.spread = 18.0
	ps.initial_velocity_min = 1.2
	ps.initial_velocity_max = 2.4
	ps.gravity = Vector3(0, 0.6, 0)
	ps.damping_min = 0.4
	ps.damping_max = 0.9
	ps.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	ps.emission_sphere_radius = 0.3
	ps.scale_amount_min = 0.5
	ps.scale_amount_max = 1.0
	var grad := Gradient.new()
	grad.set_color(0, Color(1.0, 0.85, 0.5, 1.0))
	grad.set_color(1, Color(1.0, 0.35, 0.05, 0.0))
	ps.color_ramp = grad
	var q := QuadMesh.new()
	q.size = Vector2(0.05, 0.05)
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	m.vertex_color_use_as_albedo = true
	m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	m.albedo_texture = FLARE_TEX
	m.albedo_color = Color(2.5, 2.0, 1.6)
	q.material = m
	ps.mesh = q
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return ps


## Vasque de brasero tournée (profil de révolution, 16 pans, normales lisses), pied à y = 0 : pied large, fût, collerette,
## bol, lèvre évasée et ourlée. Rayon de lèvre ≈ 0,66 m, hauteur ≈ 0,72 m. Construite une fois.
static var _brazier_mesh: ArrayMesh


static func brazier_mesh() -> ArrayMesh:
	if _brazier_mesh != null:
		return _brazier_mesh
	# profil (rayon, hauteur) du pied vers la lèvre, puis l'intérieur du bol
	var prof := [Vector2(0.0, 0.0), Vector2(0.44, 0.0), Vector2(0.44, 0.05), Vector2(0.36, 0.09), Vector2(0.16, 0.14),
		Vector2(0.13, 0.26), Vector2(0.2, 0.3), Vector2(0.2, 0.34), Vector2(0.3, 0.37), Vector2(0.48, 0.48),
		Vector2(0.6, 0.62), Vector2(0.7, 0.68), Vector2(0.71, 0.72), Vector2(0.64, 0.72), Vector2(0.56, 0.66),
		Vector2(0.4, 0.58), Vector2(0.0, 0.55)]
	_brazier_mesh = FonderieIslands.lathe(prof, 16)
	return _brazier_mesh


func _process(delta: float) -> void:
	_time += delta
	for i in _forge_flames.size():
		var k := ArenaCour.brazier_flicker(_time, i)
		_forge_flames[i].scale = Vector3(1.0 + (k - 1.0) * 0.5, k, 1.0 + (k - 1.0) * 0.5)
		var l := _forge_lights[i]
		l.light_energy = float(l.get_meta(&"base_energy", 3.0)) * (1.0 + (k - 1.0) * 0.6)
	# énergie de base posée par arena_look.gd > _set_braziers (méta base_energy) ; sans elle, on ne touche à rien
	if is_instance_valid(_focal_light) and _focal_light.has_meta(&"base_energy"):
		var b := 1.0 + _focal_breathe * (sin(_time * 1.3) * 0.6 + sin(_time * 3.1) * 0.4)
		_focal_light.light_energy = float(_focal_light.get_meta(&"base_energy")) * b


# --- primitives ---------------------------------------------------------------

func _box(parent: Node3D, size: Vector3, pos: Vector3, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var b := BoxMesh.new()
	b.size = size
	mi.mesh = b
	mi.material_override = mat
	parent.add_child(mi)
	mi.position = pos
	return mi


func _floor_grate(parent: Node3D, pos: Vector3, size: Vector2) -> void:
	var mi := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = size
	mi.mesh = pm
	mi.material_override = grate
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mi)
	mi.position = pos + Vector3(0, 0.004, 0)   # 4 mm : affleurant, sans scintillement


## Néon en vrai luminaire (fil « graphismes », 2026-12-14 ; avant : barre carrée émissive, « primitive ») : tube de
## verre rond, culots d'acier aux deux bouts, et pour un néon horizontal un réflecteur d'acier au-dessus. Rayon du tube
## et des culots : `arena_fonderie.json > alcoves > neon_radius`.
## Exemple : `_neon_tube(h, Vector3(-0.9, 4.4, 2.0), Vector3(0.9, 4.4, 2.0), true)`.
func _neon_tube(parent: Node3D, a: Vector3, b: Vector3, reflector: bool) -> void:
	var r := float(_alcoves().get("neon_radius", 0.035))
	var d := (b - a).normalized()
	var basis := Basis(Quaternion(Vector3.UP, d)) if absf(d.dot(Vector3.UP)) < 0.999 else Basis.IDENTITY
	var tube := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = r
	cm.bottom_radius = r
	cm.height = a.distance_to(b)
	cm.radial_segments = 10
	cm.rings = 1
	tube.mesh = cm
	tube.material_override = neon
	tube.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(tube)
	tube.position = (a + b) * 0.5
	tube.basis = basis
	for e: Vector3 in [a, b]:
		var cap := MeshInstance3D.new()
		var cc := CylinderMesh.new()
		cc.top_radius = r * 1.7
		cc.bottom_radius = r * 1.7
		cc.height = 0.12
		cc.radial_segments = 10
		cap.mesh = cc
		cap.material_override = steel
		parent.add_child(cap)
		cap.position = e
		cap.basis = basis
	if reflector:
		_box(parent, Vector3(a.distance_to(b) + 0.16, 0.03, r * 6.0), (a + b) * 0.5 + Vector3(0, r * 2.2, 0), steel)


func _pipe(parent: Node3D, a: Vector3, b: Vector3, r: float, mat: Material) -> void:
	var mi := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = r
	cm.bottom_radius = r
	cm.height = a.distance_to(b)
	cm.radial_segments = 12
	mi.mesh = cm
	mi.material_override = mat
	parent.add_child(mi)
	mi.position = (a + b) * 0.5
	var d := (b - a).normalized()
	if absf(d.dot(Vector3.UP)) < 0.999:
		mi.basis = Basis(Quaternion(Vector3.UP, d))
	var n := int(a.distance_to(b) / 2.5)
	for k in n + 1:
		var ring := MeshInstance3D.new()
		var cyl := CylinderMesh.new()
		cyl.top_radius = r * 1.2
		cyl.bottom_radius = r * 1.2
		cyl.height = 0.14
		ring.mesh = cyl
		ring.material_override = steel
		parent.add_child(ring)
		ring.position = a.lerp(b, float(k) / maxf(n, 1))
		ring.basis = mi.basis


## Vapeur des grilles et des machines (rendu AAA du 2026-12-06, écart 2) : des volutes douces qui gonflent et tournent
## en montant, au lieu des boules rondes et nettes d'avant (texture radiale linéaire, et le panneau toujours face caméra
## ignorait la courbe de taille des particules : chaque bouffée gardait la même petite taille). Texture de nuage partagée
## (`_steam_material`), panneaux de particules qui suivent taille et rotation, fondu doux au contact du décor.
func _steam(parent: Node3D, p: Vector3, amount: int, size: float) -> void:
	var ps := CPUParticles3D.new()
	ps.amount = amount
	ps.lifetime = 4.2
	ps.preprocess = 4.2
	ps.direction = Vector3(0, 1, 0)
	ps.spread = 14.0
	ps.initial_velocity_min = 0.6
	ps.initial_velocity_max = 1.1
	ps.gravity = Vector3(0, 0.22, 0)
	ps.damping_min = 0.05
	ps.damping_max = 0.12
	ps.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	ps.emission_box_extents = Vector3(0.6, 0.05, 0.3)
	ps.angle_min = 0.0
	ps.angle_max = 360.0
	ps.angular_velocity_min = -14.0
	ps.angular_velocity_max = 14.0
	ps.scale_amount_min = 0.7
	ps.scale_amount_max = 1.3
	var curve := Curve.new()
	curve.add_point(Vector2(0, 0.35))
	curve.add_point(Vector2(0.5, 1.9))
	curve.add_point(Vector2(1, 3.4))
	ps.scale_amount_curve = curve
	var grad := Gradient.new()
	grad.set_color(0, Color(0.8, 0.82, 0.85, 0.0))
	grad.add_point(0.18, Color(0.8, 0.82, 0.85, 0.22))
	grad.add_point(0.55, Color(0.72, 0.74, 0.77, 0.12))
	grad.set_color(grad.get_point_count() - 1, Color(0.66, 0.68, 0.7, 0.0))
	ps.color_ramp = grad
	var q := QuadMesh.new()
	q.size = Vector2(2.2, 2.2) * size / 0.8
	q.material = _steam_material()
	ps.mesh = q
	parent.add_child(ps)
	ps.position = p


static var _steam_mat: StandardMaterial3D


## Matériau partagé de la vapeur : nuage de bruit fractal fondu sur un disque (pas de bord net), panneau de particules
## (taille et rotation des particules respectées), fondu de proximité avec le sol et les murs. Créé une fois.
static func _steam_material() -> StandardMaterial3D:
	if _steam_mat != null:
		return _steam_mat
	var m := StandardMaterial3D.new()
	# éclairée (2026-12-18) : sans éclairage, la vapeur restait gris clair dans le noir (« coton » vu de la caméra) ;
	# éclairée, elle prend l'ambre des braseros et s'éteint dans l'ombre, comme une vraie vapeur
	m.shading_mode = BaseMaterial3D.SHADING_MODE_PER_PIXEL
	m.roughness = 1.0
	m.specular_mode = BaseMaterial3D.SPECULAR_DISABLED
	m.disable_receive_shadows = true
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.vertex_color_use_as_albedo = true
	m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	m.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	m.proximity_fade_enabled = true
	m.proximity_fade_distance = 0.8
	m.albedo_texture = ImageTexture.create_from_image(steam_wisp_image(96))
	_steam_mat = m
	return m


## Image d'une volute de vapeur (`res` px de côté) : bruit fractal (FastNoiseLite, graine fixe : même image à chaque
## partie) multiplié par un disque au bord très progressif. Blanc ; l'opacité porte la forme. Pure, testable.
static func steam_wisp_image(res: int) -> Image:
	var noise := FastNoiseLite.new()
	noise.seed = 7
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.fractal_type = FastNoiseLite.FRACTAL_FBM
	noise.fractal_octaves = 4
	noise.frequency = 2.4 / float(res)
	var img := Image.create(res, res, false, Image.FORMAT_RGBA8)
	var c := (res - 1) * 0.5
	for y in res:
		for x in res:
			var d := Vector2(x - c, y - c).length() / c
			var disc := 1.0 - smoothstep(0.15, 1.0, d)
			var n := clampf(noise.get_noise_2d(x, y) * 0.5 + 0.5, 0.0, 1.0)
			var a := clampf(pow(disc, 1.5) * (0.35 + 0.65 * smoothstep(0.2, 0.8, n)), 0.0, 1.0)
			img.set_pixel(x, y, Color(1, 1, 1, a))
	return img


## Travées par côté pour une cour de demi-côté `half` : au moins `wanted`, et assez pour que la clé des ogives reste
## sous le bandeau (≥ 1 m sous le haut du mur). Cour de 80 m (2026-12-18) : à 6 travées de 13 m, les ogives montaient
## à 15 m, au-dessus du mur de 12,5 m (triangles et bandeau retourné sur la ligne de ciel). Pure, testable.
static func bay_count(half_m: float, wanted: int) -> int:
	var max_span := (WALL_TOP - 1.0 - SPRING) / sqrt(0.85 * 0.85 - 0.35 * 0.35)
	return maxi(wanted, ceili(half_m * 2.0 / (max_span + PIER)))


## Hauteur sous clé d'une ogive de portée `span` (arcs de rayon 0,85 × portée).
func _arch_height(span: float) -> float:
	var r := span * 0.85
	var w := span * 0.5
	return sqrt(r * r - (r - w) * (r - w))


## Ogive : anneau en arc brisé (deux arcs de cercle) extrudé en profondeur. Centré en X, base à y = 0.
## `spandrels` : remplit les écoinçons entre l'arc et les piliers jusqu'à la clé (faces avant et arrière).
func _ogive_mesh(span: float, band: float, depth: float, spandrels := false) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	st.set_smooth_group(-1)   # normales plates (faces à arêtes vives)
	var w := span * 0.5
	var r := span * 0.85
	var seg := 12
	var outer: Array = []
	var inner: Array = []
	for side: float in [-1.0, 1.0]:
		var cx := -side * (r - w)
		var top_ang := acos((r - w) / r)
		var pts_o: Array = []
		var pts_i: Array = []
		for k in seg + 1:
			var ang := lerpf(0.0, top_ang, float(k) / seg)
			pts_o.append(Vector2(cx + side * r * cos(ang), r * sin(ang)))
			pts_i.append(Vector2(cx + side * (r - band) * cos(ang), (r - band) * sin(ang)))
		if side > 0:
			pts_o.reverse()
			pts_i.reverse()
		outer.append_array(pts_o)
		inner.append_array(pts_i)
	for k in outer.size() - 1:
		var o0: Vector2 = outer[k]
		var o1: Vector2 = outer[k + 1]
		var i0: Vector2 = inner[k]
		var i1: Vector2 = inner[k + 1]
		for z in [0.0, depth]:
			_quad(st, Vector3(o0.x, o0.y, z), Vector3(o1.x, o1.y, z), Vector3(i1.x, i1.y, z), Vector3(i0.x, i0.y, z))
		_quad(st, Vector3(i0.x, i0.y, 0), Vector3(i1.x, i1.y, 0), Vector3(i1.x, i1.y, depth), Vector3(i0.x, i0.y, depth))
		_quad(st, Vector3(o0.x, o0.y, 0), Vector3(o0.x, o0.y, depth), Vector3(o1.x, o1.y, depth), Vector3(o1.x, o1.y, 0))
	if spandrels:
		for k in outer.size() - 1:
			var o0: Vector2 = outer[k]
			var o1: Vector2 = outer[k + 1]
			var ex := w if o0.x + o1.x > 0.0 else -w
			var a := Vector2(ex, o0.y)
			var b := Vector2(ex, o1.y)
			for z in [0.0, depth]:
				_quad(st, Vector3(o0.x, o0.y, z), Vector3(a.x, a.y, z), Vector3(b.x, b.y, z), Vector3(o1.x, o1.y, z))
	st.generate_normals()
	return st.commit()


func _quad(st: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, d: Vector3) -> void:
	for v in [a, b, c, a, c, d]:
		st.add_vertex(v)
