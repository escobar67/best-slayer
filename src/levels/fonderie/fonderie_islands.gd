extends RefCounted
## Îlots de props à mi-distance de « La Fonderie » (audit AAA 2026-12-09, constat 6 : « arènes vides », tout le décor
## relégué au-delà de 20 m). Trois ou quatre îlots BAS (≤ 1 m : ils ne bloquent ni la caméra ni la lecture des
## télégraphes) posés entre 5 et 15 m du centre : lingots empilés, creuset froid renversé, poutrelles tombées, caisses
## d'acier rivetées. Chaque îlot a une collision (boîte de son emprise, couche 1 : les ennemis le longent par
## `enemy_base.gd > _skirt_obstacles`, les points d'apparition le voient par `wave_manager.gd > _spawn_floor_free`),
## des débris plats sans collision autour et une tache de suie au sol (Decal). Le centre reste dégagé, sombre et mat.
## Matières : celles du décor (rouille brune, acier, pierre) et la texture PBR CC0 `metal_plaques_rouille`.
## Données : `arena_fonderie.json > islands` (positions, tailles, rotations, teinte, débris, suie).
## Le Radôme s'en sert aussi (`arena_radome.json > islands`, `radome_terrain.gd`), avec deux formes de plus : fûts
## (« futs ») et parabole tombée (« parabole ») ; ses matières sont celles du Radôme (béton, acier rouillé).
##
## Exemple : `FonderieIslands.islands_from(GameData.get_domain("arena_fonderie"))[0]["kind"]` → "lingots".

## Éclats bosselés (scorie, débris, coulée figée)
const FxMeshes := preload("res://src/vfx/aaa/fx_meshes.gd")
const METAL_DIR := "res://assets/textures/pbr/metal_plaques_rouille/"
## Groupe des corps d'îlots (tests, outils)
const GROUP := &"fonderie_island"
## Îlots où l'on marche sur du métal (bruit de pas, métadonnée `surface` du corps) ; les autres sonnent la pierre.
const METAL_KINDS := ["lingots", "creuset", "poutrelles", "futs", "parabole"]


## Îlots lus dans `data.islands.items` (logique pure). Une entrée sans `pos` ou sans `size` est ignorée.
## Chaque îlot : { "kind": String, "pos": Vector2 (x, z en m), "rot": float (rad), "size": Vector3 (m) }.
static func islands_from(data: Dictionary) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	var cfg: Dictionary = data.get("islands", {})
	for it: Variant in cfg.get("items", []):
		if not (it is Dictionary) or not (it as Dictionary).has("pos") or not (it as Dictionary).has("size"):
			continue
		var p: Array = it["pos"]
		var s: Array = it["size"]
		out.append({"kind": str(it.get("kind", "caisses")), "pos": Vector2(float(p[0]), float(p[1])),
			"rot": deg_to_rad(float(it.get("rot_deg", 0.0))), "size": Vector3(float(s[0]), float(s[1]), float(s[2]))})
	return out


## Distance minimale (m) entre l'emprise de l'îlot `isl` et le point `p` du sol (0 si le point est dedans). Pure.
## Exemple : îlot 2 × 1 × 2 en (10, 0), point (0, 0) → 9,0.
static func footprint_distance(isl: Dictionary, p: Vector2) -> float:
	var local := (p - (isl["pos"] as Vector2)).rotated(float(isl["rot"]))
	var half := Vector2((isl["size"] as Vector3).x, (isl["size"] as Vector3).z) * 0.5
	var d := Vector2(maxf(absf(local.x) - half.x, 0.0), maxf(absf(local.y) - half.y, 0.0))
	return d.length()


## Construit les îlots sous `parent` : un StaticBody3D « Ilot<i> » par îlot (groupe `GROUP`). `mats` : matériaux du
## décor (« rust », « steel », « stone ») ; `cfg` : `arena_fonderie.json > islands`. Renvoie les corps créés.
static func build(parent: Node3D, islands: Array[Dictionary], mats: Dictionary, cfg: Dictionary) -> Array[StaticBody3D]:
	var out: Array[StaticBody3D] = []
	var metal := _metal(cfg)
	var m := mats.duplicate()
	m["metal"] = metal
	if not m.has("slag"):
		m["slag"] = _slag()
	var soot := _soot_texture()
	for i in islands.size():
		var isl := islands[i]
		var size: Vector3 = isl["size"]
		var body := StaticBody3D.new()
		body.name = "Ilot%d" % i
		body.add_to_group(GROUP)
		if str(isl["kind"]) in METAL_KINDS:
			body.set_meta(&"surface", "metal")
		parent.add_child(body)
		body.position = Vector3((isl["pos"] as Vector2).x, 0.0, (isl["pos"] as Vector2).y)
		body.rotation.y = float(isl["rot"])
		var shape := CollisionShape3D.new()
		shape.name = "Shape"
		var box := BoxShape3D.new()
		box.size = size
		shape.shape = box
		shape.position.y = size.y * 0.5
		body.add_child(shape)
		var vis := Node3D.new()
		vis.name = "Props"
		body.add_child(vis)
		# modèle Blender détaillé (tools/blender/fonderie/build_props.py), sinon forme procédurale
		if not place_module(vis, str(isl["kind"]), size, m):
			_procedural(vis, str(isl["kind"]), size, m)
		_debris(body, size, i, int(cfg.get("debris", 6)), m)
		_soot(body, size, cfg, soot)
		out.append(body)
	return out


## Repli procédural d'un îlot (forme sans modèle, ou modèle absent).
static func _procedural(vis: Node3D, kind: String, size: Vector3, m: Dictionary) -> void:
	match kind:
		"lingots":
			_ingots(vis, size, m)
		"creuset":
			_crucible(vis, size, m)
		"poutrelles":
			_beams(vis, size, m)
		"futs":
			_drums(vis, size, m)
		"parabole":
			_dish(vis, size, m)
		_:
			_crates(vis, size, m)


## Modèles Blender détaillés (2026-12-10, choix de Juan David) : un GLB par forme, un maillage par matériau nommé
## « <forme>_<matériau> » ; le jeu pose ses matières (`MODULE_MATS` → clés de `mats`) et étire le modèle de sa taille
## nominale (`MODULE_NOMINAL`, m : x, hauteur, z) à la taille de l'îlot. Les formes sans modèle restent procédurales.
const MODULE_DIR := "res://assets/models/environment/fonderie/"
const MODULE_NOMINAL := {"lingots": Vector3(3.0, 0.8, 2.0), "creuset": Vector3(2.6, 0.9, 2.2),
	"poutrelles": Vector3(4.0, 0.5, 1.6), "caisses": Vector3(2.4, 1.0, 2.4), "presse": Vector3(3.8, 7.2, 2.6)}
const MODULE_MATS := {"metal": "metal", "rouille": "rust", "acier": "steel", "pierre": "stone", "scorie": "slag"}
static var _module_cache := {}


## Maillages d'un module (nom du nœud → { mesh, xf }), mis en cache ; {} si le GLB manque.
static func module_meshes(kind: String) -> Dictionary:
	if _module_cache.has(kind):
		return _module_cache[kind]
	var out := {}
	var path := MODULE_DIR + "env_fonderie_%s.glb" % kind
	if ResourceLoader.exists(path):
		var inst := (load(path) as PackedScene).instantiate()
		for mi: MeshInstance3D in inst.find_children("*", "MeshInstance3D", true, false):
			out[str(mi.name)] = {"mesh": mi.mesh, "xf": mi.transform}
		inst.free()
	_module_cache[kind] = out
	return out


## Pose le module `kind` sous `parent`, étiré à `size` ; faux s'il n'existe pas. `mats` : rust, steel, stone, metal,
## slag (repli : stone). Exemple : `place_module(vis, "lingots", Vector3(3, 0.8, 2), mats)`.
static func place_module(parent: Node3D, kind: String, size: Vector3, mats: Dictionary) -> bool:
	if not MODULE_NOMINAL.has(kind):
		return false
	var meshes := module_meshes(kind)
	if meshes.is_empty():
		return false
	var holder := Node3D.new()
	holder.name = "Modele"
	holder.scale = size / (MODULE_NOMINAL[kind] as Vector3)
	parent.add_child(holder)
	for key: String in meshes:
		var mi := MeshInstance3D.new()
		mi.name = key
		mi.mesh = meshes[key]["mesh"]
		mi.transform = meshes[key]["xf"]
		var mat_key: String = MODULE_MATS.get(key.trim_prefix(kind + "_"), "stone")
		mi.material_override = mats.get(mat_key, mats.get("stone"))
		holder.add_child(mi)
	return true


## Plaques de métal rouillé PBR (CC0) en projection triplanaire, teinte grise désaturée (`islands.metal_tint`) : la
## rouille reste brune, jamais rouge (le rouge est réservé au corps à corps).
static func _metal(cfg: Dictionary) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(str(cfg.get("metal_tint", "#8E9096")))
	mat.uv1_triplanar = true
	mat.uv1_scale = Vector3.ONE * float(cfg.get("metal_uv_scale", 0.5))
	if ResourceLoader.exists(METAL_DIR + "albedo.jpg"):
		mat.albedo_texture = load(METAL_DIR + "albedo.jpg")
		mat.normal_enabled = true
		mat.normal_texture = load(METAL_DIR + "normal.jpg")
		mat.roughness_texture = load(METAL_DIR + "rough.jpg")
		mat.metallic_texture = load(METAL_DIR + "metal.jpg")
	mat.roughness = 1.0
	mat.metallic = float(cfg.get("metal_metallic", 0.5))
	return mat


## Scorie et coulée figée : noir de fonte mat, à peine bleuté (désaturé, bible § 6).
static func _slag() -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.07, 0.07, 0.08)
	mat.roughness = 0.85
	mat.metallic = 0.1
	return mat


## Pile de lingots sur une palette d'acier : trois rangs croisés de vrais lingots (tronc de pyramide à flancs de
## dépouille, arêtes chanfreinées), légèrement décalés et tournés à la main (refonte du décor, 2026-12-10 : fini les
## pavés). Un seul maillage pour toute la pile.
static func _ingots(v: Node3D, s: Vector3, m: Dictionary) -> void:
	var pallet := _box(v, Vector3(s.x, 0.12, s.z), Vector3(0, 0.06, 0), m["steel"])
	pallet.name = "Palette"
	for e: float in [-0.42, 0.0, 0.42]:   # semelles de la palette
		_box(v, Vector3(s.x * 0.96, 0.05, 0.14), Vector3(0, 0.145, e * s.z), m["rust"])
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var rows := 3
	var h := (s.y - 0.17) / rows
	for r in rows:
		var along_x := r % 2 == 0
		var n := 4 if along_x else 3
		var span := (s.z if along_x else s.x) * (1.0 - 0.12 * r)
		var length := (s.x if along_x else s.z) * (0.9 - 0.1 * r)
		for k in n:
			var t := (float(k) + 0.5) / n - 0.5
			var w := span / n * 0.86
			var jitter := 0.04 * sin(k * 2.3 + r * 1.1)
			var xf := Transform3D(Basis(Vector3.UP, (0.0 if along_x else PI * 0.5) + jitter),
				Vector3(0 if along_x else t * span, 0.17 + h * r, t * span if along_x else 0))
			ingot_into(st, xf, length, w, h * 0.96)
	st.generate_normals()
	var mi := MeshInstance3D.new()
	mi.name = "Lingots"
	mi.mesh = st.commit()
	mi.material_override = m["metal"]
	v.add_child(mi)


## Un lingot (tronc de pyramide chanfreiné, base sur y = 0 du repère `xf`) ajouté à `st` : longueur `l` le long de X,
## largeur `w`, hauteur `h` ; dessus réduit (dépouille de moule) et arêtes du dessus cassées (chanfrein).
static func ingot_into(st: SurfaceTool, xf: Transform3D, l: float, w: float, h: float) -> void:
	var c := minf(h, w) * 0.18
	var lb := l * 0.5
	var wb := w * 0.5
	var lt := l * 0.5 * 0.86
	var wt := w * 0.5 * 0.72
	# trois couronnes : base, épaule (sous le chanfrein), dessus
	var rings := [[lb, wb, 0.0], [lt + c * 0.4, wt + c * 0.6, h - c], [lt, wt, h]]
	var pts: Array = []
	for r: Array in rings:
		pts.append([Vector3(-r[0], r[2], -r[1]), Vector3(r[0], r[2], -r[1]), Vector3(r[0], r[2], r[1]), Vector3(-r[0], r[2], r[1])])
	for i in 2:
		for k in 4:
			var a: Vector3 = pts[i][k]
			var b: Vector3 = pts[i][(k + 1) % 4]
			var cc: Vector3 = pts[i + 1][(k + 1) % 4]
			var d: Vector3 = pts[i + 1][k]
			_tri(st, xf, a, d, cc)
			_tri(st, xf, a, cc, b)
	var top: Array = pts[2]
	_tri(st, xf, top[0], top[3], top[2])
	_tri(st, xf, top[0], top[2], top[1])


static func _tri(st: SurfaceTool, xf: Transform3D, a: Vector3, b: Vector3, c: Vector3) -> void:
	st.set_smooth_group(-1)
	for p: Vector3 in [a, b, c]:
		st.set_uv(Vector2(p.x + p.y, p.z + p.y))
		st.add_vertex(xf * p)


## Creuset froid renversé (refonte 2026-12-10) : cuve de fonte tournée à paroi épaisse, lèvre ourlée et bec verseur,
## cerclée de deux frettes, tourillons de levage ; la coulée figée qui s'en échappe est une scorie bosselée en éclats
## (pas un disque) ; anse de levage tordue posée à côté.
static func _crucible(v: Node3D, s: Vector3, m: Dictionary) -> void:
	var r := s.y * 0.5
	var ln := s.x * 0.62
	var prof := [Vector2(0.0, 0.0), Vector2(r * 0.78, 0.0), Vector2(r * 0.86, ln * 0.08), Vector2(r * 0.96, ln * 0.55),
		Vector2(r, ln * 0.92), Vector2(r * 1.08, ln * 0.96), Vector2(r * 1.08, ln), Vector2(r * 0.86, ln),
		Vector2(r * 0.8, ln * 0.9), Vector2(r * 0.7, ln * 0.2), Vector2(0.0, ln * 0.16)]
	var pot := MeshInstance3D.new()
	pot.name = "Creuset"
	pot.mesh = lathe(prof, 18)
	pot.material_override = m["metal"]
	v.add_child(pot)
	# couché sur le flanc, ouverture vers +X (vers la coulée)
	pot.basis = Basis(Vector3.BACK, -PI * 0.5)
	pot.position = Vector3(-s.x * 0.42, r, -s.z * 0.12)
	for k in 2:   # frettes
		var ring := MeshInstance3D.new()
		ring.mesh = lathe([Vector2(r * 1.0, 0.0), Vector2(r * 1.07, 0.02), Vector2(r * 1.07, 0.12), Vector2(r * 1.0, 0.14)], 18)
		ring.material_override = m["rust"]
		pot.add_child(ring)
		ring.position = Vector3(0, ln * (0.3 + 0.35 * k), 0)
	for side: float in [-1.0, 1.0]:   # tourillons
		var pin := MeshInstance3D.new()
		var cm := CylinderMesh.new()
		cm.top_radius = 0.09
		cm.bottom_radius = 0.11
		cm.height = 0.22
		cm.radial_segments = 10
		pin.mesh = cm
		pin.material_override = m["steel"]
		pot.add_child(pin)
		pin.position = Vector3(0, ln * 0.5, side * (r + 0.1))
		pin.rotation.x = PI * 0.5
	# bec verseur sur la lèvre, côté sol
	var spout := _box(pot, Vector3(0.22, 0.12, 0.3), Vector3(-r * 1.02, ln * 0.99, 0), m["metal"])
	spout.rotation.z = 0.35
	# coulée figée : éclats de scorie aplatis, en éventail depuis la lèvre
	for k in 6:
		var lump := MeshInstance3D.new()
		lump.mesh = FxMeshes.rock_shard(0.5, 0.32 + 0.06 * (k % 3), 6, k + 11)
		lump.material_override = m["stone"]
		v.add_child(lump)
		var t := float(k) / 5.0
		lump.position = Vector3(-s.x * 0.42 + ln + 0.1 + t * s.x * 0.28, 0.0, -s.z * 0.12 + sin(k * 1.9) * s.z * 0.18 * t)
		lump.scale = Vector3(1.4 - t * 0.5, 0.22 - t * 0.08, 1.1 - t * 0.4)
		lump.rotation.y = k * 1.3
	# anse de levage tordue posée au sol
	var bail := _box(v, Vector3(s.x * 0.5, 0.07, 0.07), Vector3(-s.x * 0.2, 0.04, s.z * 0.38), m["rust"])
	bail.rotation.y = 0.25
	var hook := _box(v, Vector3(0.07, 0.07, 0.5), Vector3(-s.x * 0.44, 0.04, s.z * 0.26), m["rust"])
	hook.rotation.y = 0.25


## Deux poutrelles en I tombées l'une sur l'autre (refonte 2026-12-10 : vraies proportions — âme haute, semelles
## étroites —, plaques d'about boulonnées, raidisseurs) : la première à plat, la seconde appuyée en travers dessus.
static func _beams(v: Node3D, s: Vector3, m: Dictionary) -> void:
	var hb := minf(s.y * 0.62, 0.36)          # hauteur d'une poutrelle
	var fw := minf(s.z * 0.2, 0.24)          # largeur des semelles
	var specs := [[s.x * 0.95, Vector3(0, 0, s.z * 0.18), 0.0, 0.0], [s.x * 0.85, Vector3(s.x * 0.05, 0.02, -s.z * 0.18), 0.32, 0.0]]
	for k in specs.size():
		var sp: Array = specs[k]
		var ln: float = sp[0]
		var beam := Node3D.new()
		beam.name = "Poutrelle%d" % k
		v.add_child(beam)
		beam.position = sp[1]
		beam.rotation.y = float(sp[2])
		var st := SurfaceTool.new()
		st.begin(Mesh.PRIMITIVE_TRIANGLES)
		var tf := 0.035
		_box_into(st, Vector3(ln, tf, fw), Vector3(0, tf * 0.5, 0))
		_box_into(st, Vector3(ln, tf, fw), Vector3(0, hb - tf * 0.5, 0))
		_box_into(st, Vector3(ln, hb - tf * 2.0, 0.026), Vector3(0, hb * 0.5, 0))
		var n_st := int(ln / 1.1)
		for j in n_st:   # raidisseurs soudés dans les creux de l'âme
			var x := -ln * 0.5 + ln * (j + 0.5) / n_st
			_box_into(st, Vector3(0.02, hb - tf * 2.0, fw * 0.9), Vector3(x, hb * 0.5, 0))
		st.generate_normals()
		var mi := MeshInstance3D.new()
		mi.mesh = st.commit()
		mi.material_override = m["metal"]
		beam.add_child(mi)
		for e: float in [-0.5, 0.5]:   # plaques d'about et têtes de boulons
			_box(beam, Vector3(0.03, hb + 0.04, fw + 0.06), Vector3(e * ln, hb * 0.5, 0), m["rust"])
			for b in 4:
				_box(beam, Vector3(0.05, 0.045, 0.045), Vector3(e * (ln + 0.05), hb * (0.25 + 0.5 * (b / 2)), fw * (b % 2 - 0.5) * 0.6), m["steel"])
	# la seconde poutrelle repose en travers sur la première : on la relève et l'incline
	var top := v.get_node("Poutrelle1") as Node3D
	top.position.y = hb * 0.55
	top.rotate_object_local(Vector3.BACK, 0.06)


## Caisses d'acier de deux hauteurs (refonte 2026-12-10) : panneau en retrait, cadre de cornières sur les 12 arêtes,
## croix de renfort sur les faces, rivets ; chaque caisse = deux maillages (tôle, cornières).
static func _crates(v: Node3D, s: Vector3, m: Dictionary) -> void:
	var a := Vector3(s.x * 0.55, s.y, s.z * 0.55)
	var b := Vector3(s.x * 0.4, s.y * 0.6, s.z * 0.42)
	var c := Vector3(s.x * 0.38, s.y * 0.45, s.z * 0.4)
	var spots := [[a, Vector3(-s.x * 0.2, 0, -s.z * 0.2), 0.05], [b, Vector3(s.x * 0.28, 0, -s.z * 0.22), -0.12],
		[c, Vector3(s.x * 0.18, 0, s.z * 0.28), 0.2]]
	for sp: Array in spots:
		var size: Vector3 = sp[0]
		var holder := Node3D.new()
		holder.name = "Caisse"
		v.add_child(holder)
		holder.position = sp[1]
		holder.rotation.y = float(sp[2])
		var panel := SurfaceTool.new()
		panel.begin(Mesh.PRIMITIVE_TRIANGLES)
		_box_into(panel, size - Vector3(0.06, 0.04, 0.06), Vector3(0, size.y * 0.5, 0))
		panel.generate_normals()
		var pm := MeshInstance3D.new()
		pm.mesh = panel.commit()
		pm.material_override = m["metal"]
		holder.add_child(pm)
		var frame := SurfaceTool.new()
		frame.begin(Mesh.PRIMITIVE_TRIANGLES)
		var t := 0.07
		var hx := size.x * 0.5 - t * 0.5
		var hz := size.z * 0.5 - t * 0.5
		for e: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
			_box_into(frame, Vector3(t, size.y, t), Vector3(e.x * hx, size.y * 0.5, e.y * hz))
		for y: float in [t * 0.5, size.y - t * 0.5]:
			for z: float in [-hz, hz]:
				_box_into(frame, Vector3(size.x, t, t), Vector3(0, y, z))
			for x: float in [-hx, hx]:
				_box_into(frame, Vector3(t, t, size.z), Vector3(x, y, 0))
		# croix de renfort sur les deux grandes faces (plats d'acier en diagonale)
		var diag := Vector2(size.x - t * 2.0, size.y - t * 2.0)
		var ang := atan2(diag.y, diag.x)
		for z: float in [-size.z * 0.5 - 0.005, size.z * 0.5 + 0.005]:
			for sgn: float in [-1.0, 1.0]:
				var xf := Transform3D(Basis(Vector3.BACK, ang * sgn), Vector3(0, size.y * 0.5, z))
				_box_into(frame, Vector3(diag.length(), 0.06, 0.02), Vector3.ZERO, xf)
		frame.generate_normals()
		var fm := MeshInstance3D.new()
		fm.mesh = frame.commit()
		fm.material_override = m["rust"]
		holder.add_child(fm)


## Débris autour de l'îlot (refonte 2026-12-10 : les plaques plates rectangulaires lisaient comme des cubes posés) :
## éclats de scorie et de fonte aplatis, bosselés, et quelques boulons ; ≤ 8 cm, sans collision, déterministes.
static func _debris(body: Node3D, s: Vector3, index: int, count: int, m: Dictionary) -> void:
	for k in count:
		var a := TAU * (float(k) + 0.37 * index) / maxf(count, 1) + 0.6 * sin(k * 2.1 + index)
		var r := 0.5 * Vector2(s.x, s.z).length() + 0.3 + 0.7 * absf(sin(k * 1.7 + index * 3.1))
		var mi := MeshInstance3D.new()
		if k % 3 == 2:
			var bolt := CylinderMesh.new()
			bolt.top_radius = 0.035
			bolt.bottom_radius = 0.045
			bolt.height = 0.14
			bolt.radial_segments = 6
			mi.mesh = bolt
			mi.material_override = m["steel"]
			mi.rotation = Vector3(PI * 0.5, a, 0.0)
			mi.position = Vector3(cos(a) * r, 0.04, sin(a) * r)
		else:
			mi.mesh = FxMeshes.rock_shard(0.3, 0.16 + 0.06 * absf(sin(k * 3.3)), 5 + k % 2, index * 10 + k)
			mi.material_override = m["stone"] if k % 2 == 0 else m["rust"]
			mi.scale = Vector3(1.0, 0.22, 0.8)
			mi.rotation.y = a * 1.3
			mi.position = Vector3(cos(a) * r, 0.0, sin(a) * r)
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		body.add_child(mi)


## Boîte `size` centrée en `pos` (repère `xf`) ajoutée à un maillage fusionné.
static func _box_into(st: SurfaceTool, size: Vector3, pos: Vector3, xf := Transform3D.IDENTITY) -> void:
	var b := BoxMesh.new()
	b.size = size
	st.append_from(b, 0, xf * Transform3D(Basis.IDENTITY, pos))


## Maillage de révolution autour de Y d'un profil (rayon, hauteur), `sides` pans, normales lisses.
## Exemple : `lathe([Vector2(0, 0), Vector2(1, 0), Vector2(1, 1)], 12)` → godet ouvert de rayon 1 m.
static func lathe(prof: Array, sides: int) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in prof.size() - 1:
		var a: Vector2 = prof[i]
		var b: Vector2 = prof[i + 1]
		for k in sides:
			var t0 := TAU * k / sides
			var t1 := TAU * (k + 1) / sides
			var p00 := Vector3(cos(t0) * a.x, a.y, sin(t0) * a.x)
			var p01 := Vector3(cos(t1) * a.x, a.y, sin(t1) * a.x)
			var p10 := Vector3(cos(t0) * b.x, b.y, sin(t0) * b.x)
			var p11 := Vector3(cos(t1) * b.x, b.y, sin(t1) * b.x)
			for p: Vector3 in [p00, p10, p11, p00, p11, p01]:
				st.set_uv(Vector2(float(k) / sides * 4.0, p.y))
				st.add_vertex(p)
	st.generate_normals()
	return st.commit()


## Fûts debout serrés sur une palette, un couché devant (Radôme).
static func _drums(v: Node3D, s: Vector3, m: Dictionary) -> void:
	_box(v, Vector3(s.x, 0.12, s.z * 0.7), Vector3(0, 0.06, -s.z * 0.15), m["steel"])
	var r := minf(s.x / 6.0, s.z / 4.0)
	for k in 5:
		var cm := CylinderMesh.new()
		cm.top_radius = r
		cm.bottom_radius = r
		cm.height = s.y - 0.12
		cm.radial_segments = 12
		var mi := MeshInstance3D.new()
		mi.mesh = cm
		mi.material_override = m["metal"]
		v.add_child(mi)
		mi.position = Vector3((float(k % 3) - 1.0) * r * 2.1 + (r if k >= 3 else 0.0), 0.12 + cm.height * 0.5,
			-s.z * 0.15 + (r * 1.05 if k >= 3 else -r * 1.05))
	var lying := CylinderMesh.new()
	lying.top_radius = r
	lying.bottom_radius = r
	lying.height = s.y - 0.1
	lying.radial_segments = 12
	var li := MeshInstance3D.new()
	li.mesh = lying
	li.material_override = m["rust"]
	v.add_child(li)
	li.position = Vector3(-s.x * 0.15, r, s.z * 0.5 - r)
	li.rotation.z = PI * 0.5


## Parabole tombée de son mât : coupe peu profonde couchée sur le flanc, cornet et bras, socle de béton (Radôme).
static func _dish(v: Node3D, s: Vector3, m: Dictionary) -> void:
	var dish := SphereMesh.new()
	dish.radius = s.x * 0.5
	dish.height = s.y * 1.6   # demi-sphère : hauteur visible 0,8 × la hauteur de l'îlot
	dish.is_hemisphere = true
	dish.radial_segments = 20
	dish.rings = 6
	var di := MeshInstance3D.new()
	di.mesh = dish
	di.material_override = m["metal"]
	v.add_child(di)
	di.scale = Vector3(1.0, 1.0, s.z / s.x)
	di.position = Vector3(0, 0.02, 0)
	di.rotation.x = PI * 0.08
	_box(v, Vector3(0.12, s.y * 0.8, 0.12), Vector3(s.x * 0.05, s.y * 0.4, 0), m["rust"])
	_box(v, Vector3(s.x * 0.5, 0.1, 0.1), Vector3(s.x * 0.2, s.y * 0.7, 0), m["rust"])
	_box(v, Vector3(s.x * 0.3, s.y * 0.5, s.z * 0.35), Vector3(-s.x * 0.3, s.y * 0.25, -s.z * 0.25), m["stone"])


## Tache de suie sous l'îlot (Decal, texture radiale partagée), couleur et opacité `islands.soot_color / soot_alpha`.
static func _soot(body: Node3D, s: Vector3, cfg: Dictionary, tex: Texture2D) -> void:
	var d := Decal.new()
	d.name = "Suie"
	var margin := float(cfg.get("soot_margin", 1.6))
	d.size = Vector3(s.x + margin * 2.0, 1.0, s.z + margin * 2.0)
	d.texture_albedo = tex
	d.modulate = Color(str(cfg.get("soot_color", "#000000")), float(cfg.get("soot_alpha", 0.55)))
	d.albedo_mix = 1.0
	d.upper_fade = 0.2
	d.lower_fade = 0.2
	d.cull_mask = 1
	body.add_child(d)
	d.position.y = 0.0


static var _soot_tex: GradientTexture2D


static func _soot_texture() -> GradientTexture2D:
	if _soot_tex != null:
		return _soot_tex
	var g := Gradient.new()
	g.offsets = PackedFloat32Array([0.0, 0.55, 1.0])
	g.colors = PackedColorArray([Color(1, 1, 1, 1), Color(1, 1, 1, 0.55), Color(1, 1, 1, 0)])
	_soot_tex = GradientTexture2D.new()
	_soot_tex.gradient = g
	_soot_tex.fill = GradientTexture2D.FILL_RADIAL
	_soot_tex.fill_from = Vector2(0.5, 0.5)
	_soot_tex.fill_to = Vector2(1.0, 0.5)
	_soot_tex.width = 128
	_soot_tex.height = 128
	return _soot_tex


static func _box(parent: Node3D, size: Vector3, pos: Vector3, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var b := BoxMesh.new()
	b.size = size
	mi.mesh = b
	mi.material_override = mat
	parent.add_child(mi)
	mi.position = pos
	return mi
