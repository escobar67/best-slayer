extends Node3D
## Présentation de la Braise du centre (mode « Manches de la Faille », GDD multijoueur-pvp.md D7, F-M2) : un brasero de
## fer bas au milieu de la cour (obstacle bas, sans collision : il ne bloque ni les coups ni les héros), une braise qui
## couve tant qu'elle n'est pas allumée, des flammes qui jaillissent quand elle brûle et un faisceau vertical à la
## couleur relative de l'équipe qui la remplit, dont la hauteur suit la capture. Jamais de cercle au sol.
## Lit le directeur (`manches_director.gd > braise`, `round_time`) à chaque image. Présentation seulement.
## Réglages : `pvp.json > modes.manches > braise > look`, matières de `arena_debordement.json > layout > materials`.
##
## Exemple : var b := BraiseCentre.new(); arena.add_child(b); b.setup(director, cfg["braise"])

const GameData := preload("res://src/core/game_data.gd")
const PvpFurniture := preload("res://src/levels/pvp/pvp_furniture.gd")
const Rules := preload("res://src/gameplay/pvp/manches_rules.gd")
const FLAME_SHADER := preload("res://assets/shaders/fx_flame_tongue.gdshader")
const BEAM_SHADER := preload("res://assets/shaders/fx_beacon.gdshader")
## Nombre de langues de flamme croisées dans la vasque.
const FLAMES := 3
## Vitesse de suivi des valeurs affichées (1/s).
const FOLLOW_RATE := 5.0

var director: Node
var cfg: Dictionary = {}
var look: Dictionary = {}
## Allumage affiché (0 : braise qui couve, 1 : flammes hautes).
var shown_lit := 0.0
## Capture affichée (0 à 1).
var shown_value := 0.0

var _flames: Array[ShaderMaterial] = []
var _beam: MeshInstance3D
var _beam_mat: ShaderMaterial
var _light: OmniLight3D
var _ember_mat: StandardMaterial3D
## Couronne de petites flammes debout sur le bord de la zone de prise (revue AAA du 2026-12-21, point 8) : la zone se
## lit depuis la caméra, sans cercle plat au sol (règle sol-sans-cercles). Orange : libre ; couleur de l'équipe qui
## la prend ; clignote quand elle est contestée.
var _crown: Array[ShaderMaterial] = []
var _crown_nodes: Array[MeshInstance3D] = []


## Branche le brasero sur le directeur des manches.
func setup(p_director: Node, p_cfg: Dictionary) -> void:
	director = p_director
	cfg = p_cfg
	look = cfg.get("look", {})
	_build()


func _build() -> void:
	var mats: Dictionary = (GameData.get_domain("arena_debordement").get("layout", {}) as Dictionary).get("materials", {})
	var fer := PvpFurniture.material("fer", mats)
	var h := float(look.get("height_m", 1.1))
	# Pied : tronc de cône de fer, puis vasque évasée (silhouette basse, lisible depuis la caméra de jeu)
	var foot := CylinderMesh.new()
	foot.top_radius = 0.35
	foot.bottom_radius = 0.7
	foot.height = h * 0.6
	_add_mesh("Pied", foot, fer, Vector3(0.0, h * 0.3, 0.0))
	var bowl := CylinderMesh.new()
	bowl.top_radius = 1.05
	bowl.bottom_radius = 0.45
	bowl.height = h * 0.4
	_add_mesh("Vasque", bowl, fer, Vector3(0.0, h * 0.8, 0.0))
	# Lit de braises dans la vasque
	_ember_mat = StandardMaterial3D.new()
	_ember_mat.albedo_color = Color(0.08, 0.05, 0.04)
	_ember_mat.emission_enabled = true
	_ember_mat.emission = Color(str(look.get("color", "#FF8A3A")))
	_ember_mat.emission_energy_multiplier = 0.6
	_ember_mat.roughness = 0.9
	var bed := CylinderMesh.new()
	bed.top_radius = 0.95
	bed.bottom_radius = 0.95
	bed.height = 0.08
	_add_mesh("Braises", bed, _ember_mat, Vector3(0.0, h * 0.98, 0.0))
	for i in FLAMES:
		var q := QuadMesh.new()
		q.size = Vector2(2.0, 2.0)
		var m := ShaderMaterial.new()
		m.shader = FLAME_SHADER
		m.set_shader_parameter("life", 0.35)
		m.set_shader_parameter("seed", float(i) * 3.7)
		m.set_shader_parameter("height", 0.0)
		m.set_shader_parameter("width", 0.6)
		var mi := MeshInstance3D.new()
		mi.name = "Flamme%d" % i
		mi.mesh = q
		mi.material_override = m
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		mi.position = Vector3(cos(TAU * i / FLAMES) * 0.25, h, sin(TAU * i / FLAMES) * 0.25)
		add_child(mi)
		_flames.append(m)
	var beam := CylinderMesh.new()
	beam.top_radius = 0.55
	beam.bottom_radius = 0.75
	beam.height = 1.0
	beam.cap_top = false
	beam.cap_bottom = false
	_beam_mat = ShaderMaterial.new()
	_beam_mat.shader = BEAM_SHADER
	_beam_mat.set_shader_parameter("energy", 1.4)
	_beam = MeshInstance3D.new()
	_beam.name = "Faisceau"
	_beam.mesh = beam
	_beam.material_override = _beam_mat
	_beam.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_beam.visible = false
	add_child(_beam)
	var radius := float(cfg.get("radius_m", 3.5))
	var count := int(look.get("crown_count", 14))
	for i in count:
		var q := QuadMesh.new()
		q.size = Vector2(0.9, 0.9)
		var m := ShaderMaterial.new()
		m.shader = FLAME_SHADER
		m.set_shader_parameter("life", 0.35)
		m.set_shader_parameter("seed", 11.0 + float(i) * 2.3)
		m.set_shader_parameter("height", 0.0)
		m.set_shader_parameter("width", 0.3)
		var mi := MeshInstance3D.new()
		mi.name = "Couronne%d" % i
		mi.mesh = q
		mi.material_override = m
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		mi.position = Vector3(cos(TAU * i / count) * radius, 0.05, sin(TAU * i / count) * radius)
		mi.visible = false
		add_child(mi)
		_crown.append(m)
		_crown_nodes.append(mi)
	_light = OmniLight3D.new()
	_light.name = "Lueur"
	_light.light_color = Color(str(look.get("color", "#FF8A3A")))
	_light.omni_range = float(look.get("light_range_m", 9.0))
	_light.light_energy = 0.4
	_light.shadow_enabled = true
	_light.position = Vector3(0.0, h + 0.9, 0.0)
	add_child(_light)


func _add_mesh(node_name: String, mesh: Mesh, mat: Material, at: Vector3) -> void:
	var mi := MeshInstance3D.new()
	mi.name = node_name
	mi.mesh = mesh
	mi.material_override = mat
	mi.position = at
	add_child(mi)


func _process(delta: float) -> void:
	if not is_instance_valid(director):
		return
	var k := 1.0 - exp(-FOLLOW_RATE * delta)
	var lit := 1.0 if Rules.braise_lit(float(director.get("round_time")), cfg) and bool(director.call("fighting")) else 0.0
	var state: Dictionary = director.get("braise")
	shown_lit = lerpf(shown_lit, lit, k)
	shown_value = lerpf(shown_value, float(state.get("value", 0.0)) * lit, k)
	var flicker := 0.85 + 0.15 * sin(Time.get_ticks_msec() * 0.011) * sin(Time.get_ticks_msec() * 0.0037)
	for m in _flames:
		m.set_shader_parameter("height", lerpf(0.35, 1.9 + shown_value * 1.2, shown_lit))
		m.set_shader_parameter("width", lerpf(0.35, 0.75, shown_lit))
	_ember_mat.emission_energy_multiplier = lerpf(0.6, 3.0, shown_lit) * flicker
	_light.light_energy = lerpf(0.4, float(look.get("light_energy", 3.0)), shown_lit) * flicker
	var team := str(state.get("team", ""))
	var crown_color := Color(str(look.get("color", "#FF8A3A"))) if team == "" else Color(str(director.call("team_color", team)))
	var contested := bool(state.get("contested", false))
	var blink := 0.35 + 0.65 * absf(sin(Time.get_ticks_msec() * 0.001 * PI * 3.0)) if contested else 1.0
	for i in _crown.size():
		_crown_nodes[i].visible = shown_lit > 0.05
		_crown[i].set_shader_parameter("height", lerpf(0.0, float(look.get("crown_height_m", 0.7)), shown_lit) * blink)
		_crown[i].set_shader_parameter("body_color", crown_color)
	_beam.visible = shown_value > 0.02 and team != ""
	if _beam.visible:
		var c := Color(str(director.call("team_color", team)))
		_beam_mat.set_shader_parameter("color", c)
		var top := 1.0 + shown_value * 11.0
		_beam.scale = Vector3(1.0, top, 1.0)
		_beam.position.y = float(look.get("height_m", 1.1)) + top * 0.5
		_beam_mat.set_shader_parameter("energy", 0.8 + 1.4 * shown_value * (0.6 if bool(state.get("contested", false)) else 1.0))
