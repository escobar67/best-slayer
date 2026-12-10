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

const METAL_DIR := "res://assets/textures/pbr/metal_plaques_rouille/"
## Groupe des corps d'îlots (tests, outils)
const GROUP := &"fonderie_island"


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
	var soot := _soot_texture()
	for i in islands.size():
		var isl := islands[i]
		var size: Vector3 = isl["size"]
		var body := StaticBody3D.new()
		body.name = "Ilot%d" % i
		body.add_to_group(GROUP)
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
		match str(isl["kind"]):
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
		_debris(body, size, i, int(cfg.get("debris", 6)), m)
		_soot(body, size, cfg, soot)
		out.append(body)
	return out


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


## Pile de lingots sur une palette d'acier : trois rangs croisés.
static func _ingots(v: Node3D, s: Vector3, m: Dictionary) -> void:
	_box(v, Vector3(s.x, 0.14, s.z), Vector3(0, 0.07, 0), m["steel"])
	var rows := 3
	var h := (s.y - 0.14) / rows
	for r in rows:
		var along_x := r % 2 == 0
		var n := 4 if along_x else 3
		for k in n:
			var t := (float(k) + 0.5) / n - 0.5
			var size := Vector3(s.x * 0.92, h * 0.9, s.z / n * 0.8) if along_x else Vector3(s.x / n * 0.8, h * 0.9, s.z * 0.92)
			var pos := Vector3(0, 0.14 + h * (r + 0.5), t * s.z) if along_x else Vector3(t * s.x, 0.14 + h * (r + 0.5), 0)
			_box(v, size * Vector3(1.0 - 0.1 * r, 1, 1.0 - 0.1 * r), pos, m["metal"])


## Creuset froid renversé sur son flanc, coulée figée qui s'en échappe (scorie sombre, mate).
static func _crucible(v: Node3D, s: Vector3, m: Dictionary) -> void:
	var r := s.y * 0.5
	var cm := CylinderMesh.new()
	cm.top_radius = r
	cm.bottom_radius = r * 0.8
	cm.height = s.x * 0.62
	cm.radial_segments = 14
	var mi := MeshInstance3D.new()
	mi.mesh = cm
	mi.material_override = m["metal"]
	v.add_child(mi)
	mi.position = Vector3(-s.x * 0.15, r, -s.z * 0.12)
	mi.rotation.z = PI * 0.5
	for k in 2:
		var ring := TorusMesh.new()
		ring.inner_radius = r * 0.98
		ring.outer_radius = r * 1.08
		var ri := MeshInstance3D.new()
		ri.mesh = ring
		ri.material_override = m["rust"]
		v.add_child(ri)
		ri.position = mi.position + Vector3(-cm.height * 0.3 + k * cm.height * 0.6, 0, 0)
		ri.rotation.z = PI * 0.5
	var slag := CylinderMesh.new()
	slag.top_radius = s.z * 0.42
	slag.bottom_radius = s.z * 0.48
	slag.height = 0.08
	slag.radial_segments = 10
	var si := MeshInstance3D.new()
	si.mesh = slag
	si.material_override = m["stone"]
	v.add_child(si)
	si.position = Vector3(s.x * 0.28, 0.04, s.z * 0.12)
	si.scale = Vector3(1.0, 1.0, 0.7)
	# bride et anse
	_box(v, Vector3(0.12, s.y * 0.7, 0.12), Vector3(-s.x * 0.45, s.y * 0.35, s.z * 0.3), m["rust"])


## Deux poutrelles en I tombées l'une sur l'autre (semelles + âme), boulons aux extrémités.
static func _beams(v: Node3D, s: Vector3, m: Dictionary) -> void:
	var h := s.y * 0.5
	for k in 2:
		var beam := Node3D.new()
		v.add_child(beam)
		var ln := s.x * (0.95 if k == 0 else 0.8)
		beam.position = Vector3(0, h * k, (k - 0.5) * s.z * 0.35)
		beam.rotation.y = 0.0 if k == 0 else 0.18
		_box(beam, Vector3(ln, 0.06, s.z * 0.32), Vector3(0, 0.03, 0), m["steel"])
		_box(beam, Vector3(ln, h - 0.12, 0.07), Vector3(0, h * 0.5, 0), m["metal"])
		_box(beam, Vector3(ln, 0.06, s.z * 0.32), Vector3(0, h - 0.03, 0), m["steel"])
		for e: float in [-0.45, 0.45]:
			_box(beam, Vector3(0.08, h * 0.8, s.z * 0.34), Vector3(e * ln, h * 0.5, 0), m["rust"])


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


## Caisses d'acier rivetées de deux hauteurs et cornières de renfort.
static func _crates(v: Node3D, s: Vector3, m: Dictionary) -> void:
	var a := Vector3(s.x * 0.55, s.y, s.z * 0.55)
	var b := Vector3(s.x * 0.4, s.y * 0.6, s.z * 0.42)
	var c := Vector3(s.x * 0.38, s.y * 0.45, s.z * 0.4)
	var spots := [[a, Vector3(-s.x * 0.2, 0, -s.z * 0.2)], [b, Vector3(s.x * 0.28, 0, -s.z * 0.22)],
		[c, Vector3(s.x * 0.18, 0, s.z * 0.28)]]
	for sp: Array in spots:
		var size: Vector3 = sp[0]
		var at: Vector3 = sp[1]
		_box(v, size * Vector3(0.96, 1, 0.96), at + Vector3(0, size.y * 0.5, 0), m["metal"])
		for e: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
			_box(v, Vector3(0.08, size.y, 0.08), at + Vector3(e.x * size.x * 0.48, size.y * 0.5, e.y * size.z * 0.48), m["rust"])


## Débris plats autour de l'îlot (plaques, boulons ; ≤ 5 cm, sans collision), placés de façon déterministe.
static func _debris(body: Node3D, s: Vector3, index: int, count: int, m: Dictionary) -> void:
	for k in count:
		var a := TAU * (float(k) + 0.37 * index) / maxf(count, 1) + 0.6 * sin(k * 2.1 + index)
		var r := 0.5 * Vector2(s.x, s.z).length() + 0.4 + 0.9 * absf(sin(k * 1.7 + index * 3.1))
		var plate := k % 3 != 2
		var size := Vector3(0.5 + 0.4 * absf(sin(k * 3.3)), 0.03, 0.3 + 0.3 * absf(cos(k * 2.7))) if plate \
			else Vector3(0.16, 0.05, 0.16)
		var mi := _box(body, size, Vector3(cos(a) * r, size.y * 0.5, sin(a) * r), m["rust"] if plate else m["steel"])
		mi.rotation.y = a * 1.3
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF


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
