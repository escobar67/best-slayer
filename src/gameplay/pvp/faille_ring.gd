extends Node3D
## Présentation de la Faille qui se referme (mode « Manches de la Faille », GDD multijoueur-pvp.md D7, F-M1) : un rideau
## de brume violette debout sur le bord du cercle (`fx_faille_curtain.gdshader`, cylindre ouvert, jamais de cercle au
## sol), des déchirures verticales réparties sur le bord (`fx_rift_tear.gdshader`) et quelques lueurs violettes basses.
## Lit le rayon du directeur (`manches_director.gd > rift_radius`) à chaque image et le suit en douceur.
## Présentation seulement : aucun état de partie. Réglages : `pvp.json > modes.manches > rift > look`.
##
## Exemple : var ring := FailleRing.new(); arena.add_child(ring); ring.setup(director, look)

const CURTAIN_SHADER := preload("res://assets/shaders/fx_faille_curtain.gdshader")
const TEAR_SHADER := preload("res://assets/shaders/fx_rift_tear.gdshader")
## Vitesse de suivi du rayon affiché (1/s) : le rideau glisse au lieu de sauter d'un pas de simulation à l'autre.
const FOLLOW_RATE := 6.0

var director: Node
var look: Dictionary = {}
## Rayon affiché (m).
var shown_radius := 22.0

var _curtain: MeshInstance3D
var _mat: ShaderMaterial
var _tears: Array[MeshInstance3D] = []
var _lights: Array[OmniLight3D] = []


## Branche le rideau sur le directeur des manches.
func setup(p_director: Node, p_look: Dictionary) -> void:
	director = p_director
	look = p_look
	if director != null:
		shown_radius = float(director.get("rift_radius"))
	_build()


func _build() -> void:
	var height := float(look.get("height_m", 9.0))
	var mesh := CylinderMesh.new()
	mesh.top_radius = 1.0
	mesh.bottom_radius = 1.0
	mesh.height = height
	mesh.cap_top = false
	mesh.cap_bottom = false
	mesh.radial_segments = int(look.get("segments", 96))
	mesh.rings = 1
	_mat = ShaderMaterial.new()
	_mat.shader = CURTAIN_SHADER
	_mat.set_shader_parameter("color", Color(str(look.get("color", "#8A4DFF"))))
	_mat.set_shader_parameter("core", Color(str(look.get("core", "#D9C2FF"))))
	_mat.set_shader_parameter("energy", float(look.get("energy", 2.2)))
	_curtain = MeshInstance3D.new()
	_curtain.name = "Rideau"
	_curtain.mesh = mesh
	_curtain.material_override = _mat
	_curtain.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_curtain.position.y = height * 0.5 - 0.05
	add_child(_curtain)
	var violet := Color(str(look.get("color", "#8A4DFF")))
	var count := int(look.get("tear_count", 14))
	for i in count:
		var quad := QuadMesh.new()
		quad.size = Vector2(2.0, 2.0)
		var tm := ShaderMaterial.new()
		tm.shader = TEAR_SHADER
		tm.set_shader_parameter("edge_color", violet)
		tm.set_shader_parameter("life", 0.4)   # ouverte et tenue (l'ouverture du shader est complète entre 0,15 et 0,6)
		tm.set_shader_parameter("seed", float(i) * 7.31)
		tm.set_shader_parameter("height", 3.2 + 1.6 * float((i * 5) % 3))
		tm.set_shader_parameter("width", 0.9)
		var tear := MeshInstance3D.new()
		tear.name = "Dechirure%d" % i
		tear.mesh = quad
		tear.material_override = tm
		tear.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(tear)
		_tears.append(tear)
	for i in 6:
		var l := OmniLight3D.new()
		l.light_color = violet
		l.light_energy = float(look.get("light_energy", 1.6))
		l.omni_range = 7.0
		l.shadow_enabled = false
		l.light_specular = 0.2
		add_child(l)
		_lights.append(l)
	_place(shown_radius)


func _process(delta: float) -> void:
	if not is_instance_valid(director):
		return
	var target := float(director.get("rift_radius"))
	shown_radius = lerpf(shown_radius, target, 1.0 - exp(-FOLLOW_RATE * delta))
	var closing := 0.0
	if bool(director.call("fighting")) and absf(shown_radius - target) > 0.01:   # FIGHT et le cercle avance
		closing = 1.0
	elif bool(director.call("fighting")) and shown_radius < float(((director.get("cfg") as Dictionary).get("rift", {}) as Dictionary).get("start_radius_m", 18.0)) - 0.1:
		closing = 0.5
	_mat.set_shader_parameter("closing", closing)
	_place(shown_radius)


func _place(r: float) -> void:
	if _curtain == null:
		return
	_curtain.scale = Vector3(r, 1.0, r)
	_mat.set_shader_parameter("perimeter", TAU * r)
	var n := _tears.size()
	for i in n:
		var a := TAU * (float(i) + 0.37) / float(maxi(n, 1))
		_tears[i].position = Vector3(cos(a) * r, 0.0, sin(a) * r)
	var m := _lights.size()
	for i in m:
		var a := TAU * float(i) / float(maxi(m, 1))
		_lights[i].position = Vector3(cos(a) * (r + 0.5), 1.2, sin(a) * (r + 0.5))
