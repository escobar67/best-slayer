extends RefCounted
## Épave du Convoi Écrasé (GDD Événements aléatoires, R2) : chariot de ravitaillement renversé sur le flanc d'une roue
## cassée, caisses éparpillées, bâche déchirée, coffret ouvert qui luit d'or (or = récompense, art bible). Grandes
## surfaces désaturées (bois sombre, fer, toile ocre éteinte). Visuel seulement, sans collision : le convoi se déplace
## pendant l'escorte et ne doit pas bloquer le héros. Base de travail en primitives, à remplacer par un vrai modèle.
##
##   poi.add_child(ConvoyWreck.build())

const WOOD := Color(0.24, 0.18, 0.13)
const WOOD_DARK := Color(0.15, 0.11, 0.08)
const IRON := Color(0.2, 0.2, 0.22)
const CANVAS := Color(0.42, 0.37, 0.28)
const GOLD := Color("#ffc93c")


## Construit l'épave (racine au sol, axe long sur X, environ 3 m × 1,6 m).
static func build() -> Node3D:
	var root := Node3D.new()
	root.name = "ConvoyWreck"
	var cart := Node3D.new()
	cart.name = "Cart"
	# Penché sur la roue avant gauche cassée
	cart.rotation_degrees = Vector3(-9.0, 0.0, 6.0)
	cart.position.y = 0.55
	root.add_child(cart)
	_box(cart, Vector3(2.8, 0.18, 1.4), Vector3.ZERO, WOOD)                    # plateau
	_box(cart, Vector3(2.8, 0.45, 0.08), Vector3(0.0, 0.3, 0.66), WOOD_DARK)  # ridelles
	_box(cart, Vector3(2.8, 0.45, 0.08), Vector3(0.0, 0.3, -0.66), WOOD_DARK)
	_box(cart, Vector3(0.08, 0.45, 1.4), Vector3(1.36, 0.3, 0.0), WOOD_DARK)
	_box(cart, Vector3(1.6, 0.08, 0.08), Vector3(-2.1, -0.15, 0.0), WOOD_DARK) # timon
	for x: float in [-0.9, 0.9]:
		_box(cart, Vector3(0.08, 0.08, 1.7), Vector3(x, -0.25, 0.0), IRON)    # essieux
	# Trois roues en place, la quatrième au sol
	_wheel(cart, Vector3(0.9, -0.25, 0.86), 0.0)
	_wheel(cart, Vector3(0.9, -0.25, -0.86), 0.0)
	_wheel(cart, Vector3(-0.9, -0.25, -0.86), 0.0)
	_wheel(root, Vector3(-1.5, 0.06, 1.35), 90.0)
	# Bâche déchirée, à moitié tombée
	var tarp := _box(cart, Vector3(1.7, 0.04, 1.5), Vector3(0.35, 0.72, 0.0), CANVAS)
	tarp.rotation_degrees = Vector3(14.0, 0.0, -8.0)
	# Cargaison : caisses restées à bord et caisses tombées
	_box(cart, Vector3(0.55, 0.5, 0.55), Vector3(0.7, 0.35, 0.25), WOOD)
	_box(cart, Vector3(0.45, 0.4, 0.45), Vector3(-0.2, 0.3, -0.3), WOOD)
	var fallen := _box(root, Vector3(0.55, 0.5, 0.55), Vector3(-0.6, 0.25, 1.45), WOOD)
	fallen.rotation_degrees.y = 27.0
	var tipped := _box(root, Vector3(0.45, 0.4, 0.45), Vector3(1.7, 0.2, -1.2), WOOD)
	tipped.rotation_degrees = Vector3(0.0, -18.0, 90.0)
	# Coffret ouvert : seule touche chaude, il appelle au pillage
	var chest := _box(root, Vector3(0.6, 0.32, 0.4), Vector3(0.4, 0.16, 1.35), WOOD_DARK)
	chest.rotation_degrees.y = -12.0
	var glow := _box(chest, Vector3(0.52, 0.06, 0.32), Vector3(0.0, 0.15, 0.0), GOLD)
	var mat := glow.material_override as StandardMaterial3D
	mat.emission_enabled = true
	mat.emission = GOLD
	mat.emission_energy_multiplier = 1.6
	mat.metallic = 0.8
	mat.roughness = 0.35
	return root


static func _box(parent: Node3D, size: Vector3, pos: Vector3, color: Color) -> MeshInstance3D:
	var mesh := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	mesh.mesh = box
	mesh.position = pos
	var mat := StandardMaterial3D.new()
	mat.albedo_color = color
	mat.roughness = 0.85 if color != IRON else 0.55
	mat.metallic = 0.6 if color == IRON else 0.0
	mesh.material_override = mat
	parent.add_child(mesh)
	return mesh


## Roue à rayons simplifiée : jante (tore) + moyeu. `lying` = 90 pour une roue couchée au sol.
static func _wheel(parent: Node3D, pos: Vector3, lying: float) -> void:
	var wheel := Node3D.new()
	wheel.position = pos
	wheel.rotation_degrees = Vector3(90.0 - lying, 0.0, 0.0)
	parent.add_child(wheel)
	var rim := MeshInstance3D.new()
	var torus := TorusMesh.new()
	torus.inner_radius = 0.38
	torus.outer_radius = 0.48
	torus.rings = 24
	torus.ring_segments = 6
	rim.mesh = torus
	var rim_mat := StandardMaterial3D.new()
	rim_mat.albedo_color = IRON
	rim_mat.metallic = 0.6
	rim_mat.roughness = 0.55
	rim.material_override = rim_mat
	wheel.add_child(rim)
	_box(wheel, Vector3(0.84, 0.06, 0.06), Vector3.ZERO, WOOD_DARK)
	_box(wheel, Vector3(0.06, 0.06, 0.84), Vector3.ZERO, WOOD_DARK)
