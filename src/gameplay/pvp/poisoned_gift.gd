extends Area3D
## Cadeau empoisonné du Débordement (GDD multijoueur-pvp.md D5) : coffre posé par l'équipe qui l'envoie dans la moitié
## adverse. Un héros de l'équipe visée l'ouvre au contact (or ou Pétards : décision du directeur, `open_gift`). Ignoré
## `gift.fuse_s` secondes, il explose (`DebordementDirector._update_gifts`).
## Lisibilité (GDD) : toujours reconnaissable, jamais déguisé en vrai coffre ni en gemme. Caisse de fer noirci (pas de
## bois ni d'or), cerclée d'un ruban à la couleur de l'équipe qui l'envoie, crâne d'os sur le couvercle, mèche qui
## brûle et raccourcit (orange = feu et explosions), lueur de braise qui bat de plus en plus vite.
##
##   var g := PoisonedGift.new(); g.director = d; g.target_team = "bleu"; g.ribbon = Color("#E8A25A"); arena.add_child(g)

## Directeur du mode (seul à décider de l'ouverture et de l'explosion).
var director: Node
## Équipe visée (seule à pouvoir l'ouvrir) et équipe qui l'envoie.
var target_team := ""
var sender_team := ""
## Couleur du ruban : couleur relative de l'équipe qui envoie, vue du joueur de ce poste.
var ribbon := Color("#E8A25A")
## Part de la mèche restante (1 → 0), posée par le directeur chaque image.
var fuse_ratio := 1.0
var opened := false

const PvpFurniture := preload("res://src/levels/pvp/pvp_furniture.gd")
const GameData := preload("res://src/core/game_data.gd")
## Os patiné (multiplié par le grain `_bone_texture`) : jamais un blanc pur.
const BONE := Color(0.62, 0.57, 0.48)
const EMBER := Color(1.0, 0.5, 0.12)

var _body: Node3D
var _fuse: MeshInstance3D
var _spark: OmniLight3D
var _spark_mesh: MeshInstance3D
var _t := 0.0


func _ready() -> void:
	add_to_group("pvp_gift")
	collision_layer = 0
	collision_mask = 2   # le héros
	monitoring = true
	var shape := CollisionShape3D.new()
	var s := CylinderShape3D.new()
	s.radius = 1.2
	s.height = 2.4
	shape.shape = s
	shape.position.y = 1.0
	add_child(shape)
	_build()
	body_entered.connect(_on_body)


## Rayon de contact (m) : celui des réglages (`gift.open_radius`).
func set_open_radius(r: float) -> void:
	for c in get_children():
		if c is CollisionShape3D and (c as CollisionShape3D).shape is CylinderShape3D:
			((c as CollisionShape3D).shape as CylinderShape3D).radius = r


func _on_body(body: Node3D) -> void:
	if director != null and not opened and body.is_in_group("player"):
		director.call("open_gift", self, body)


func _process(delta: float) -> void:
	_t += delta
	if _fuse != null:
		var len := 0.05 + 0.3 * clampf(fuse_ratio, 0.0, 1.0)
		_fuse.scale = Vector3(1.0, len / 0.35, 1.0)
		_fuse.position.y = 0.62 + len * 0.5
		_spark_mesh.position.y = 0.62 + len
		_spark.position.y = 0.66 + len
	# Lueur de braise qui bat plus vite quand la mèche raccourcit
	var rate := lerpf(2.0, 11.0, 1.0 - clampf(fuse_ratio, 0.0, 1.0))
	var pulse := 0.5 + 0.5 * sin(_t * rate * TAU * 0.5)
	if _spark != null:
		_spark.light_energy = 0.6 + 1.4 * pulse
		_spark_mesh.scale = Vector3.ONE * (0.8 + 0.5 * pulse)
	if _body != null:
		_body.position.y = 0.05 + 0.03 * sin(_t * 2.2)


func _mat(color: Color, metal: float, rough: float, emit := 0.0) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.metallic = metal
	m.roughness = rough
	if emit > 0.0:
		m.emission_enabled = true
		m.emission = color
		m.emission_energy_multiplier = emit
	return m


func _box(size: Vector3, pos: Vector3, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var b := BoxMesh.new()
	b.size = size
	mi.mesh = b
	mi.position = pos
	mi.material_override = mat
	_body.add_child(mi)
	return mi


func _sphere(r: float, pos: Vector3, mat: Material, squash := Vector3.ONE) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var sm := SphereMesh.new()
	sm.radius = r
	sm.height = r * 2.0
	sm.radial_segments = 16
	sm.rings = 8
	mi.mesh = sm
	mi.position = pos
	mi.scale = squash
	mi.material_override = mat
	_body.add_child(mi)
	return mi


func _build() -> void:
	_body = Node3D.new()
	_body.name = "Coffre"
	add_child(_body)
	# Fer du mobilier de l'arène (textures CC0 désaturées, `arena_debordement.json > layout > materials`) : la caisse
	# est de la même fonte que les herses, jamais un cube noir sans matière (juge visuel 2026-12-16)
	var mats: Dictionary = {}
	var look: Dictionary = {}
	if GameData.get_state() != GameData.State.NOT_LOADED:
		mats = (GameData.get_domain("arena_debordement").get("layout", {}) as Dictionary).get("materials", {})
		look = ((GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {}).get("gift", {}) as Dictionary).get("look", {})
	_body.scale = Vector3.ONE * float(look.get("scale", 1.3))
	var iron := PvpFurniture.material("fer", mats)
	iron.set_shader_parameter("uv_scale", 2.4)
	var cap := PvpFurniture.material("plaque", mats)
	cap.set_shader_parameter("uv_scale", 2.0)
	# ruban : tissu teint, la couleur se lit par l'albédo ; une lueur douce seulement (à la 1re capture il saturait en
	# aplat rose)
	var band := _mat(ribbon.darkened(0.25), 0.0, 0.75, 0.12)
	# Caisse de fer noirci, couvercle de tôle, cornières et rivets aux angles
	_box(Vector3(0.9, 0.5, 0.65), Vector3(0.0, 0.25, 0.0), iron)
	_box(Vector3(0.96, 0.12, 0.71), Vector3(0.0, 0.56, 0.0), cap)   # couvercle
	for x: float in [-0.44, 0.44]:
		for z: float in [-0.31, 0.31]:
			_box(Vector3(0.07, 0.52, 0.07), Vector3(x, 0.26, z), cap)   # cornière
			_sphere(0.035, Vector3(x, 0.5, z), _mat(Color(0.3, 0.28, 0.26), 0.9, 0.35))
	# Ruban en croix à la couleur de l'envoyeur, avec un nœud sur le côté
	_box(Vector3(0.14, 0.64, 0.67), Vector3(0.0, 0.31, 0.0), band)
	_box(Vector3(0.92, 0.64, 0.14), Vector3(0.0, 0.31, 0.0), band)
	for side: float in [-1.0, 1.0]:
		var loop := _box(Vector3(0.22, 0.05, 0.12), Vector3(0.12 * side, 0.64, 0.24), band)
		loop.rotation_degrees = Vector3(0.0, 25.0 * side, 30.0 * side)
	_skull(Vector3(0.0, 0.62, -0.06))
	# Mèche et braise
	_fuse = _box(Vector3(0.03, 0.35, 0.03), Vector3(0.28, 0.8, -0.18), _mat(Color(0.2, 0.17, 0.13), 0.0, 0.9))
	_fuse.position.x = 0.28
	_spark_mesh = _sphere(0.06, Vector3(0.28, 0.97, -0.18), _mat(EMBER, 0.0, 0.4, 4.0))
	_spark = OmniLight3D.new()
	_spark.light_color = EMBER
	_spark.omni_range = 2.4
	_spark.light_energy = 1.0
	_spark.position = Vector3(0.28, 1.0, -0.18)
	_spark.shadow_enabled = false
	_body.add_child(_spark)
	# Fuseau de lumière froide au ruban : on le repère de loin sans tache au sol
	var tag := OmniLight3D.new()
	tag.light_color = ribbon
	tag.omni_range = 3.0
	tag.light_energy = 0.8
	tag.position = Vector3(0.0, 1.4, 0.0)
	_body.add_child(tag)


## Crâne d'os posé sur le couvercle, face vers +Z, la base en `at` : boîte crânienne, arcades, pommettes, orbites
## creuses, cavité nasale, maxillaire, dents et mandibule (plus une sphère lisse : juge visuel 2026-12-16). Os patiné,
## jamais blanc (`BONE`, grain de bruit).
func _skull(at: Vector3) -> Node3D:
	var skull := Node3D.new()
	skull.name = "Crane"
	skull.position = at
	skull.rotation_degrees = Vector3(-12.0, 0.0, 0.0)   # relevé vers la caméra de jeu, en plongée
	_body.add_child(skull)
	var bone := _mat(BONE, 0.0, 0.82)
	bone.albedo_texture = _bone_texture()
	bone.uv1_triplanar = true
	bone.uv1_scale = Vector3(4.0, 4.0, 4.0)
	var dark := _mat(Color(0.03, 0.025, 0.02), 0.0, 1.0)
	var parts: Array[MeshInstance3D] = []
	parts.append(_sphere(0.15, Vector3(0.0, 0.2, -0.03), bone, Vector3(0.92, 0.88, 1.08)))   # boîte crânienne
	parts.append(_box(Vector3(0.24, 0.045, 0.06), Vector3(0.0, 0.17, 0.1), bone))   # arcades
	for x: float in [-0.085, 0.085]:
		parts.append(_sphere(0.045, Vector3(x, 0.1, 0.085), bone, Vector3(1.0, 0.8, 0.9)))   # pommette
		parts.append(_sphere(0.042, Vector3(x * 0.62, 0.125, 0.122), dark, Vector3(1.0, 1.15, 0.6)))   # orbite
	var nose := MeshInstance3D.new()
	var nm := CylinderMesh.new()
	nm.top_radius = 0.022
	nm.bottom_radius = 0.0
	nm.height = 0.05
	nm.radial_segments = 3
	nose.mesh = nm
	nose.material_override = dark
	nose.position = Vector3(0.0, 0.075, 0.135)
	parts.append(nose)
	parts.append(_box(Vector3(0.13, 0.05, 0.07), Vector3(0.0, 0.035, 0.1), bone))   # maxillaire
	for i in 5:
		parts.append(_box(Vector3(0.018, 0.026, 0.012), Vector3(-0.044 + 0.022 * float(i), 0.006, 0.135), bone))   # dents
	parts.append(_box(Vector3(0.12, 0.03, 0.08), Vector3(0.0, -0.03, 0.085), bone))   # mandibule
	for p in parts:
		if p.get_parent() != null:
			p.get_parent().remove_child(p)
		skull.add_child(p)
	return skull


## Os patiné : bruit doux de l'os au brun de la crasse (jamais blanc).
func _bone_texture() -> NoiseTexture2D:
	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.08
	noise.fractal_octaves = 3
	var ramp := Gradient.new()
	ramp.set_color(0, Color(0.42, 0.37, 0.3))
	ramp.set_color(1, Color(1.0, 1.0, 1.0))
	var tex := NoiseTexture2D.new()
	tex.width = 64
	tex.height = 64
	tex.seamless = true
	tex.noise = noise
	tex.color_ramp = ramp
	return tex
