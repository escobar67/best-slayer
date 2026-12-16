extends Node3D
## Signe de la malédiction « Chair lourde » (Débordement, GDD multijoueur-pvp.md D5) sur un héros visé : des maillons de
## fer noir lestés pendent à ses chevilles et traînent, et des écailles de rouille tombent lourdement de ses épaules.
## La lueur des maillons prend la couleur de l'équipe qui a lancé le sort. Aucune tache ni cercle au sol (règle du projet).
## Présentation seulement : la règle (saut et dash ×0,8) est posée par `DebordementDirector._set_heavy`.

## Couleur relative de l'équipe qui maudit (posée avant l'ajout à l'arbre).
var tint := Color("#ff6fd8")

var _links: Array[MeshInstance3D] = []
var _t := 0.0


func _ready() -> void:
	var iron := StandardMaterial3D.new()
	iron.albedo_color = Color(0.09, 0.085, 0.08)
	iron.metallic = 0.8
	iron.roughness = 0.45
	iron.albedo_color = Color(0.16, 0.15, 0.14)
	iron.metallic = 0.9
	iron.roughness = 0.32
	iron.rim_enabled = true
	iron.rim = 0.4
	# La couleur de l'équipe qui maudit ne vit que dans une fine rainure qui couve sur chaque boulet (pas sur le fer :
	# un fer lumineux se lisait comme deux boules roses à la 1re capture)
	var groove := StandardMaterial3D.new()
	groove.albedo_color = Color(0.05, 0.03, 0.04)
	groove.emission_enabled = true
	groove.emission = tint
	groove.emission_energy_multiplier = 1.4
	var link_mesh := CapsuleMesh.new()
	link_mesh.radius = 0.035
	link_mesh.height = 0.2
	link_mesh.radial_segments = 8
	link_mesh.rings = 2
	# Deux chaînes courtes, une par cheville, qui pendent en arrière (maillons dressés, pas à plat)
	for side: float in [-0.16, 0.16]:
		for i in 4:
			var m := MeshInstance3D.new()
			m.mesh = link_mesh
			m.material_override = iron
			m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			m.position = Vector3(side, 0.22 - 0.05 * i, 0.12 + 0.13 * i)
			m.rotation = Vector3(PI * 0.5 - 0.35, 0.0, 0.5 if i % 2 == 0 else -0.5)   # maillons couchés en arrière, alternés
			add_child(m)
			_links.append(m)
		# Boulet lesté au bout
		var ball := MeshInstance3D.new()
		var sm := SphereMesh.new()
		sm.radius = 0.13
		sm.height = 0.26
		ball.mesh = sm
		ball.material_override = iron
		ball.position = Vector3(side, 0.13, 0.66)
		add_child(ball)
		_links.append(ball)
		var band := MeshInstance3D.new()
		var cyl := CylinderMesh.new()
		cyl.top_radius = 0.135
		cyl.bottom_radius = 0.135
		cyl.height = 0.025
		cyl.radial_segments = 20
		band.mesh = cyl
		band.material_override = groove
		band.position = ball.position
		band.rotation = Vector3(0.0, 0.0, PI * 0.5)   # rainure verticale autour du boulet, jamais à plat au sol
		add_child(band)
	var flakes := CPUParticles3D.new()
	flakes.amount = 18
	flakes.lifetime = 0.9
	flakes.position = Vector3(0.0, 1.5, 0.0)
	flakes.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	flakes.emission_sphere_radius = 0.35
	flakes.direction = Vector3.DOWN
	flakes.spread = 12.0
	flakes.initial_velocity_min = 1.0
	flakes.initial_velocity_max = 2.0
	flakes.gravity = Vector3(0.0, -14.0, 0.0)
	flakes.scale_amount_min = 0.5
	flakes.scale_amount_max = 1.0
	var quad := BoxMesh.new()
	quad.size = Vector3(0.05, 0.015, 0.04)
	flakes.mesh = quad
	var fm := StandardMaterial3D.new()
	fm.albedo_color = Color(0.3, 0.16, 0.09)
	fm.metallic = 0.4
	fm.roughness = 0.7
	flakes.material_override = fm
	add_child(flakes)


func _process(delta: float) -> void:
	_t += delta
	# Les chaînes se balancent lourdement (lent, faible amplitude)
	rotation.x = sin(_t * 2.4) * 0.06
