extends Node3D
## Stèle de réanimation (GDD Multijoueur PVE M3, M5, L5 ; plan multijoueur E04b) : marque posée au sol par
## MatchServer à l'endroit où un héros est tombé en coop. Présentation seulement : la règle (rayon, durée, pause sous
## les coups) vit dans `revive_rules.gd` et l'état dans MatchServer, qui appelle `set_progress` à chaque tick.
##
## Lecture depuis la caméra de jeu : une dalle verticale à la couleur du joueur (L5, hors couleurs réservées), une
## lueur douce au sol qui montre la zone où se tenir, une lueur plus vive qui grandit du centre pendant la
## réanimation (plus d'anneau ni de disque plat depuis le 2026-12-10), et un mince faisceau vertical pour la retrouver dans la mêlée. Le sauveteur n'a rien à presser :
## il reste dans le cercle (M3).
##
## Exemple (MatchServer._spawn_marker) :
##   var m := ReviveMarker.new(); m.setup(Color("#ff8ad8"), 2.5); arena.add_child(m); m.global_position = pos

## Taille de la dalle (m) : largeur, hauteur, épaisseur. Présentation, pas d'équilibrage.
const SLAB_SIZE := Vector3(0.55, 1.15, 0.18)
## Hauteur du faisceau de repérage (m) et son opacité.
const BEAM_HEIGHT := 4.0
const BEAM_ALPHA := 0.22
## Intensité de la lueur de progression : sans sauveteur, puis avec un sauveteur dans la zone.
const FILL_ENERGY_IDLE := 1.0
const FILL_ENERGY_ACTIVE := 2.2
const LIGHT_POOL_SHADER := preload("res://assets/shaders/fx_light_pool.gdshader")

var color := Color.WHITE
var radius := 2.5
## Part remplie (0 à 1), dernière valeur reçue du serveur.
var progress := 0.0

var _fill: MeshInstance3D
var _fill_mat: ShaderMaterial
var _slab_mat: StandardMaterial3D
var _time := 0.0


## Couleur du joueur et rayon de réanimation (m). À appeler avant l'ajout à l'arbre.
func setup(p_color: Color, p_radius: float) -> void:
	color = p_color
	radius = maxf(p_radius, 0.5)


func _ready() -> void:
	add_to_group("revive_marker")
	_build()
	set_progress(0.0, false)


func _build() -> void:
	# Dalle : non éclairée (couleur pleine, sans émission qui la blanchirait), ressort sur le sol sombre et mat
	var slab := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = SLAB_SIZE
	slab.mesh = box
	_slab_mat = _material(color, 1.0, false)
	slab.material_override = _slab_mat
	slab.position = Vector3(0.0, SLAB_SIZE.y * 0.5, 0.0)
	slab.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(slab)
	# Plus d'anneau ni de disque plat (2026-12-10, Juan David : aucun cercle au sol) : une lueur douce à la couleur du
	# joueur couvre la zone où se tenir, et une lueur plus vive grandit du centre avec la réanimation
	add_child(_pool(radius, 0.6, 0.55))
	_fill = _pool(radius, FILL_ENERGY_IDLE, 1.0)
	_fill_mat = _fill.material_override as ShaderMaterial
	add_child(_fill)
	# Faisceau de repérage
	var beam := MeshInstance3D.new()
	var tube := CylinderMesh.new()
	tube.top_radius = 0.06
	tube.bottom_radius = 0.12
	tube.height = BEAM_HEIGHT
	tube.radial_segments = 8
	beam.mesh = tube
	beam.material_override = _material(color, BEAM_ALPHA, true)
	beam.position = Vector3(0.0, BEAM_HEIGHT * 0.5, 0.0)
	beam.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(beam)


## Flaque de lumière au sol (fx_light_pool) de rayon `r`, sans bord.
func _pool(r: float, energy: float, alpha: float) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var quad := QuadMesh.new()
	quad.orientation = PlaneMesh.FACE_Y
	quad.size = Vector2.ONE * r * 2.2
	mi.mesh = quad
	var mat := ShaderMaterial.new()
	mat.shader = LIGHT_POOL_SHADER
	mat.set_shader_parameter("color", Color(color.r, color.g, color.b, alpha))
	mat.set_shader_parameter("energy", energy)
	mi.material_override = mat
	mi.position = Vector3(0.0, 0.03, 0.0)
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	return mi


static func _material(c: Color, alpha: float, transparent: bool) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = Color(c.r, c.g, c.b, alpha)
	if transparent:
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		mat.no_depth_test = false
	return mat


## Progression reçue du serveur (0 à 1) ; `active` vrai si un sauveteur est dans le cercle.
func set_progress(ratio: float, active: bool) -> void:
	progress = clampf(ratio, 0.0, 1.0)
	if _fill == null:
		return
	var s := maxf(progress, 0.001)
	_fill.scale = Vector3(s, 1.0, s)
	_fill_mat.set_shader_parameter("energy", FILL_ENERGY_ACTIVE if active else FILL_ENERGY_IDLE)


func _process(delta: float) -> void:
	# Pulsation lente de la dalle (85 à 100 % de sa couleur) : visible sans clignoter, présentation locale seulement
	_time += delta
	if _slab_mat != null:
		var k := 0.85 + 0.15 * (0.5 + 0.5 * sin(_time * 3.0))
		_slab_mat.albedo_color = Color(color.r * k, color.g * k, color.b * k, 1.0)
