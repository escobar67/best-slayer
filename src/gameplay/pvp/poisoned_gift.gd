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

const IRON := Color(0.11, 0.105, 0.1)
const BONE := Color(0.78, 0.74, 0.66)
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


## Fer noirci piqué de rouille (bruit de cellules sur une rampe fer → rouille), lu en triplanaire sur la caisse.
func _rust_texture() -> NoiseTexture2D:
	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_SIMPLEX_SMOOTH
	noise.frequency = 0.04
	noise.fractal_octaves = 4
	var ramp := Gradient.new()
	ramp.set_color(0, IRON)
	ramp.set_color(1, Color(0.36, 0.17, 0.08))
	ramp.add_point(0.55, Color(0.17, 0.15, 0.14))
	var tex := NoiseTexture2D.new()
	tex.width = 128
	tex.height = 128
	tex.seamless = true
	tex.noise = noise
	tex.color_ramp = ramp
	return tex


func _build() -> void:
	_body = Node3D.new()
	add_child(_body)
	var iron := _mat(Color.WHITE, 0.75, 0.5)
	iron.albedo_texture = _rust_texture()
	iron.uv1_triplanar = true
	iron.uv1_scale = Vector3(1.6, 1.6, 1.6)
	# ruban : tissu teint, la couleur se lit par l'albédo ; une lueur douce seulement (à la 1re capture il saturait en
	# aplat rose)
	var band := _mat(ribbon.darkened(0.25), 0.0, 0.75, 0.12)
	var bone := _mat(BONE, 0.0, 0.75)
	var hole := _mat(Color(0.02, 0.015, 0.015), 0.0, 1.0)
	# Caisse de fer noirci, rivets aux angles
	_box(Vector3(0.9, 0.5, 0.65), Vector3(0.0, 0.25, 0.0), iron)
	_box(Vector3(0.96, 0.12, 0.71), Vector3(0.0, 0.56, 0.0), iron)   # couvercle
	for x: float in [-0.44, 0.44]:
		for z: float in [-0.31, 0.31]:
			_sphere(0.035, Vector3(x, 0.5, z), _mat(Color(0.3, 0.28, 0.26), 0.9, 0.35))
	# Ruban en croix à la couleur de l'envoyeur, avec un nœud sur le côté
	_box(Vector3(0.14, 0.64, 0.67), Vector3(0.0, 0.31, 0.0), band)
	_box(Vector3(0.92, 0.64, 0.14), Vector3(0.0, 0.31, 0.0), band)
	for side: float in [-1.0, 1.0]:
		var loop := _box(Vector3(0.22, 0.05, 0.12), Vector3(0.12 * side, 0.64, 0.24), band)
		loop.rotation_degrees = Vector3(0.0, 25.0 * side, 30.0 * side)
	# Crâne d'os sur le couvercle (lu de la caméra de jeu, en plongée)
	_sphere(0.15, Vector3(0.0, 0.7, -0.08), bone, Vector3(1.0, 0.85, 1.05))
	_box(Vector3(0.16, 0.07, 0.1), Vector3(0.0, 0.64, 0.05), bone)   # mâchoire
	for x: float in [-0.055, 0.055]:
		_sphere(0.04, Vector3(x, 0.74, 0.04), hole)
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
