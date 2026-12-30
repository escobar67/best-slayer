extends Node3D
## Terrain de la carte « La Fonderie » en vraie partie (2026-12-03, bible d'art § La Fonderie, moodboard
## `moodboard/arene-industrielle.png`) : cour carrée de dalles sombres et mates, muret de collision, deux socles bas,
## et l'habillage de la scène de test (remparts gothiques, machines, château au loin : `fonderie_decor.gd`, sans
## collision). Données : `assets/data/arena_fonderie.json`.
##
## Dans la scène de partie (`fonderie_arena.tscn`, héritée de `arena.tscn`), ce nœud remplace le relief de la Cour : il
## masque le sol et les murs hérités (leurs collisions restent derrière le muret de la Fonderie, à 30 m ; une cour plus
## grande, comme celle du Débordement, les désactive).
##
## Exemple : `FonderieTerrain.plinths_from(GameData.get_domain("arena_fonderie"))[0]["pos"]` → Vector2(-9, 2).

const GameData := preload("res://src/core/game_data.gd")
const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")
const FLOOR_SHADER := preload("res://assets/shaders/fonderie_floor.gdshader")
const StoneRelief := preload("res://src/levels/arena/stone_relief.gd")
const PbrFloor := preload("res://src/levels/arena/pbr_floor.gd")
const FonderieIslands := preload("res://src/levels/fonderie/fonderie_islands.gd")
const FloorInlay := preload("res://src/levels/arena/floor_inlay.gd")

## Face intérieure des murs de collision de l'arène héritée (`arena.tscn` : WallN/S/E/W à 30,5 m, 1 m d'épaisseur).
const INHERITED_WALL_FACE := 30.0

## Demi-côté de la cour jouable (face intérieure du muret), en m.
var half := 24.0
## Socles construits : { "pos": Vector2, "radius": float, "height": float }.
var plinths: Array[Dictionary] = []
## Habillage en périphérie (présentation seule).
var decor: Node3D
## Îlots de props à mi-distance (audit AAA 2026-12-09, constat 6), avec collision : `arena_fonderie.json > islands`.
var islands: Array[StaticBody3D] = []
## Domaine de données qui remplace la forme de la cour (`half`, `wall`, `plinths`, `islands.items`) ; le rendu (sol,
## relief, alcôves) reste celui de La Fonderie. Ex. « arena_debordement » : la cour agrandie du PvP. Vide = La Fonderie.
@export var overlay_domain := ""

var _floor_cfg: Dictionary = {}


func _ready() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var data: Dictionary = overlaid(GameData.get_domain("arena_fonderie"),
		GameData.get_domain(overlay_domain) if overlay_domain != "" else {})
	half = float(data.get("half", 24.0))
	_floor_cfg = data.get("floor", {})
	plinths = plinths_from(data)
	_hide_inherited_bounds()
	var geo := Node3D.new()
	geo.name = "Geometry"
	add_child(geo)
	_build_floor(geo)
	_build_walls(geo, data.get("wall", {}))
	var paths: Array[NodePath] = []
	for i in plinths.size():
		paths.append(_build_plinth(geo, plinths[i], i).get_path())
	decor = FonderieDecor.new()
	decor.name = "Decor"
	decor.set("steam", bool(data.get("steam", true)))
	decor.set("half", half)
	decor.set("plinths", paths)
	add_child(decor)
	var generated := decor.get_node_or_null("Generated") as Node3D
	if generated != null:
		# un groupe par côté (chaque côté reste coupé hors du champ de la caméra), puis le reste (angles, château)
		for side: Node in generated.get_children():
			if side is Node3D and not (side is MeshInstance3D):
				merge_by_material(side)
		merge_by_material(generated, false)
	# Îlots à mi-distance (constat 6) : matières du décor, collision dans Geometry (couche 1, comme les socles)
	var isl_root := Node3D.new()
	isl_root.name = "Islands"
	geo.add_child(isl_root)
	var mats := {"rust": decor.get("rust"), "steel": decor.get("steel"), "stone": decor.get("stone")}
	islands = FonderieIslands.build(isl_root, FonderieIslands.islands_from(data), mats, data.get("islands", {}))
	for body in islands:
		merge_by_material(body.get_node("Props") as Node3D)
		merge_by_material(body, false)


## Données de La Fonderie avec la forme d'une autre cour par-dessus (logique pure, copie) : `half`, `wall`, `plinths` et
## les clés de `overlay.islands` (dont `items`) remplacent celles de `base` ; le reste (matières, réglages des îlots) est gardé.
static func overlaid(base: Dictionary, overlay: Dictionary) -> Dictionary:
	if overlay.is_empty():
		return base
	var out := base.duplicate(true)
	for k: String in ["half", "wall", "plinths"]:
		if overlay.has(k):
			out[k] = overlay[k]
	# îlots : chaque clé donnée (items, metal_tint…) remplace celle de La Fonderie, les autres réglages sont gardés
	if overlay.get("islands") is Dictionary:
		var isl: Dictionary = (out.get("islands", {}) as Dictionary).duplicate(true)
		isl.merge(overlay["islands"] as Dictionary, true)
		out["islands"] = isl
	# Sol : les clés données remplacent celles de La Fonderie (cour plus grande : centre mat plus large, eau repoussée)
	if overlay.get("floor") is Dictionary:
		var fl: Dictionary = (out.get("floor", {}) as Dictionary).duplicate(true)
		fl.merge(overlay["floor"] as Dictionary, true)
		out["floor"] = fl
	return out


## Socles lus dans les données (logique pure). Une entrée sans `pos` est ignorée.
static func plinths_from(data: Dictionary) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for p: Variant in data.get("plinths", []):
		if not (p is Dictionary) or not (p as Dictionary).has("pos"):
			continue
		var pos: Array = p["pos"]
		out.append({"pos": Vector2(float(pos[0]), float(pos[1])), "radius": float(p.get("radius", 2.6)),
			"height": float(p.get("height", 0.6))})
	return out


## Scène de partie : le sol et les murs de la Cour (`arena.tscn`) ne se voient plus.
func _hide_inherited_bounds() -> void:
	var root := get_parent()
	if root == null:
		return
	for n: String in ["Floor/Mesh", "WallN/Mesh", "WallS/Mesh", "WallE/Mesh", "WallW/Mesh"]:
		var mesh := root.get_node_or_null(n) as Node3D
		if mesh != null:
			mesh.visible = false
	# Cour plus grande que l'arène héritée (Débordement : 80 m) : ses murs de collision couperaient la cour en deux
	# lignes invisibles ; le muret construit ici (`_build_walls`) les remplace.
	if half >= INHERITED_WALL_FACE - 1.0:
		for n: String in ["WallN/Shape", "WallS/Shape", "WallE/Shape", "WallW/Shape"]:
			var shape := root.get_node_or_null(n) as CollisionShape3D
			if shape != null:
				shape.disabled = true


## Dalle visible de la cour et des alcôves (la collision du sol est celle de l'arène héritée, 60 × 60 m ; la dalle de
## collision posée ici la prolonge sous les alcôves du décor). Réglages du sol repris de la scène de test.
func _build_floor(geo: Node3D) -> void:
	var body := StaticBody3D.new()
	body.name = "Floor"
	body.add_to_group(FloorInlay.GROUP)   # plaques de métal du sol : bruit de pas du héros
	body.set_meta(FloorInlay.META, _floor_cfg)
	geo.add_child(body)
	body.position = Vector3(0, -0.5, 0)
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(half * 2.0 + 16.0, 1.0, half * 2.0 + 16.0)
	shape.shape = box
	body.add_child(shape)
	var mi := MeshInstance3D.new()
	mi.name = "Mesh"
	var bm := BoxMesh.new()
	bm.size = box.size
	mi.mesh = bm
	var mat := ShaderMaterial.new()
	mat.shader = FLOOR_SHADER
	mat.set_shader_parameter("stone_a", Color(0.13, 0.14, 0.16))
	mat.set_shader_parameter("stone_b", Color(0.165, 0.175, 0.195))
	mat.set_shader_parameter("grout", Color(0.08, 0.085, 0.095))
	mat.set_shader_parameter("grate", Color(0.14, 0.14, 0.15))
	mat.set_shader_parameter("tile_size", 2.0)
	mat.set_shader_parameter("moss", Color(0.1, 0.11, 0.1))
	mat.set_shader_parameter("grate_chance", 0.07)
	mat.set_shader_parameter("grate_clear_half", half - 9.0)
	mat.set_shader_parameter("edge_half", half + 1.0)
	mat.set_shader_parameter("edge_width", 7.0)
	mat.set_shader_parameter("edge_dark", 0.72)
	# Relief des dalles (rendu AAA du 2026-12-06) : arêtes biseautées et usées, grain, taches
	var relief: Dictionary = GameData.get_domain("arena_fonderie").get("relief", {})
	StoneRelief.apply(mat, relief.get("floor", {}))
	# Sol PBR (rendu AAA, 2026-12-07) : vraies textures CC0 à la place des aplats ci-dessus (`arena_fonderie.json > floor`)
	var pbr := PbrFloor.make(_floor_cfg, half)
	mi.material_override = pbr if pbr != null else mat
	body.add_child(mi)


## Muret de collision (invisible : les remparts du décor le montrent), face intérieure à `half`.
func _build_walls(geo: Node3D, wall: Dictionary) -> void:
	var h := float(wall.get("height", 6.0))
	var t := float(wall.get("thickness", 1.0))
	var bounds := Node3D.new()
	bounds.name = "Bounds"
	geo.add_child(bounds)
	for side in 4:
		var body := StaticBody3D.new()
		body.name = "Wall%d" % side
		body.add_to_group("fonderie_wall")
		bounds.add_child(body)
		var along_x := side % 2 == 0
		var sgn := -1.0 if side < 2 else 1.0
		var off := half + t * 0.5
		body.position = Vector3(0, h * 0.5, sgn * off) if along_x else Vector3(sgn * off, h * 0.5, 0)
		var shape := CollisionShape3D.new()
		var box := BoxShape3D.new()
		var length := half * 2.0 + t * 2.0
		box.size = Vector3(length, h, t) if along_x else Vector3(t, h, length)
		shape.shape = box
		body.add_child(shape)


## Socle octogonal (collision + maillage ; `fonderie_decor.gd` l'habille de pierre peinte et d'équerres rouillées).
func _build_plinth(geo: Node3D, p: Dictionary, i: int) -> StaticBody3D:
	var r := float(p["radius"])
	var h := float(p["height"])
	var pos: Vector2 = p["pos"]
	var body := StaticBody3D.new()
	body.name = "Plinth%d" % i
	body.add_to_group("fonderie_plinth")
	geo.add_child(body)
	body.position = Vector3(pos.x, h * 0.5, pos.y)
	var shape := CollisionShape3D.new()
	var cyl := CylinderShape3D.new()
	cyl.height = h
	cyl.radius = r
	shape.shape = cyl
	body.add_child(shape)
	var mi := MeshInstance3D.new()
	mi.name = "Mesh"
	var cm := CylinderMesh.new()
	cm.top_radius = r
	cm.bottom_radius = r + 0.1
	cm.height = h
	cm.radial_segments = 8
	mi.mesh = cm
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.21, 0.22, 0.24)
	mat.roughness = 0.95
	mi.material_override = mat
	body.add_child(mi)
	return body


## Budget de performance (ADR-0012, 2 000 appels de dessin) : le décor de la scène de test est fait de centaines de
## petites boîtes (une par pierre, montant ou tuyau). En partie, elles sont fusionnées en un maillage par matériau et
## par réglage d'ombre (même rendu, bien moins d'appels de dessin). Les particules (vapeur) et les lumières restent.
## `recursive` faux : seulement les maillages enfants directs de `root`. Renvoie le nombre de maillages fusionnés.
static func merge_by_material(root: Node3D, recursive := true) -> int:
	var groups := {}   # clé -> { "mat": Material, "shadow": int, "items": [[Mesh, Transform3D]] }
	var to_free: Array[Node] = []
	var inv := root.global_transform.affine_inverse()
	for n: Node in root.find_children("*", "MeshInstance3D", recursive, false):
		var mi := n as MeshInstance3D
		# seulement les primitives (boîtes, cylindres, tores) : les ogives faites à la main ont un autre format de
		# sommets et disparaissaient une fois fusionnées avec elles (capture du 2026-12-03)
		if not (mi.mesh is PrimitiveMesh) or mi.mesh.get_surface_count() != 1:
			continue
		# pièces animées ou texturées par UV (fond de la porte de forge) : jamais fusionnées
		if mi.has_meta(&"no_merge"):
			continue
		var mat: Material = mi.material_override if mi.material_override != null else mi.mesh.surface_get_material(0)
		if mat == null:
			continue
		var key := "%d:%d" % [mat.get_instance_id(), int(mi.cast_shadow)]
		if not groups.has(key):
			groups[key] = {"mat": mat, "shadow": int(mi.cast_shadow), "items": []}
		(groups[key]["items"] as Array).append([mi.mesh, inv * mi.global_transform])
		to_free.append(mi)
	var merged := 0
	for key: String in groups:
		var g: Dictionary = groups[key]
		var st := SurfaceTool.new()
		st.begin(Mesh.PRIMITIVE_TRIANGLES)
		for item: Array in g["items"]:
			st.append_from(item[0], 0, item[1])
			merged += 1
		var out := MeshInstance3D.new()
		out.name = "Merged"
		out.add_to_group("fonderie_merged")
		out.mesh = st.commit()
		out.material_override = g["mat"]
		out.cast_shadow = g["shadow"]
		root.add_child(out)
	for mi: Node in to_free:
		# un maillage fusionné peut porter des enfants (vapeur, lumière) : on les garde à leur place
		for c: Node in mi.get_children():
			var c3 := c as Node3D
			var t := c3.global_transform if c3 != null else Transform3D()
			mi.remove_child(c)
			root.add_child(c)
			if c3 != null:
				c3.global_transform = t
		mi.get_parent().remove_child(mi)
		mi.free()
	return merged
