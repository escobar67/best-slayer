extends Node3D
## Stèle de réanimation (GDD Multijoueur PVE M3, M5, L5 ; plan multijoueur E04b) : marque posée au sol par
## MatchServer à l'endroit où un héros est tombé en coop. Présentation seulement : la règle (rayon, durée, pause sous
## les coups) vit dans `revive_rules.gd` et l'état dans MatchServer, qui appelle `set_progress` à chaque tick.
##
## Lecture depuis la caméra de jeu : une dalle verticale à la couleur du joueur (L5, hors couleurs réservées), un
## anneau au sol qui montre le rayon où se tenir, un disque qui se remplit du centre vers l'anneau pendant la
## réanimation, et un mince faisceau vertical pour la retrouver dans la mêlée. Le sauveteur n'a rien à presser :
## il reste dans le cercle (M3).
##
## Exemple (MatchServer._spawn_marker) :
##   var m := ReviveMarker.new(); m.setup(Color("#ff8ad8"), 2.5); arena.add_child(m); m.global_position = pos

## Taille de la dalle (m) : largeur, hauteur, épaisseur. Présentation, pas d'équilibrage.
const SLAB_SIZE := Vector3(0.55, 1.15, 0.18)
## Épaisseur de l'anneau du rayon (m).
const RING_WIDTH := 0.1
## Hauteur du faisceau de repérage (m) et son opacité.
const BEAM_HEIGHT := 4.0
const BEAM_ALPHA := 0.22
## Opacité du disque de progression : sans sauveteur, puis avec un sauveteur dans le cercle.
const FILL_ALPHA_IDLE := 0.18
const FILL_ALPHA_ACTIVE := 0.42

var color := Color.WHITE
var radius := 2.5
## Part remplie (0 à 1), dernière valeur reçue du serveur.
var progress := 0.0

var _fill: MeshInstance3D
var _fill_mat: StandardMaterial3D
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
	# Anneau du rayon, posé au sol
	var ring := MeshInstance3D.new()
	var torus := TorusMesh.new()
	torus.inner_radius = radius - RING_WIDTH
	torus.outer_radius = radius
	torus.rings = 48
	torus.ring_segments = 4
	ring.mesh = torus
	ring.material_override = _material(color, 0.75, true)
	ring.scale = Vector3(1.0, 0.15, 1.0)
	ring.position = Vector3(0.0, 0.04, 0.0)
	ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(ring)
	# Disque de progression : rayon = radius × progression
	_fill = MeshInstance3D.new()
	var disc := CylinderMesh.new()
	disc.top_radius = radius - RING_WIDTH
	disc.bottom_radius = radius - RING_WIDTH
	disc.height = 0.02
	disc.radial_segments = 48
	_fill.mesh = disc
	_fill_mat = _material(color, FILL_ALPHA_IDLE, true)
	_fill.material_override = _fill_mat
	_fill.position = Vector3(0.0, 0.03, 0.0)
	_fill.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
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
	_fill_mat.albedo_color.a = FILL_ALPHA_ACTIVE if active else FILL_ALPHA_IDLE


func _process(delta: float) -> void:
	# Pulsation lente de la dalle (85 à 100 % de sa couleur) : visible sans clignoter, présentation locale seulement
	_time += delta
	if _slab_mat != null:
		var k := 0.85 + 0.15 * (0.5 + 0.5 * sin(_time * 3.0))
		_slab_mat.albedo_color = Color(color.r * k, color.g * k, color.b * k, 1.0)
