extends Node3D
## Décor 3D du salon du Débordement (« Veillée d'armes », `design/ux/salon-pvp.md`, choix de Juan David du 2026-12-18) :
## la vraie cour du Débordement de nuit (sol, remparts, machines, fosse, Fanaux de `debordement_layout.gd`, habillage de
## La Fonderie), vue au pied de mon Fanal, en contre-plongée, vers le Fanal adverse au loin, derrière la herse de la
## fosse. Mes deux héros posent au premier plan, détourés par la lueur cuivre d'en face ; les deux adversaires attendent,
## petits, devant leur Fanal. Un bot « aléatoire » est une silhouette sombre jusqu'au lancement.
## Au lancement (`ignite`), les herses s'enfoncent, les Fanaux s'embrasent et la caméra fonce vers le Fanal adverse.
##
## Présentation seulement : aucune règle, aucun joueur, aucun monstre (pas de MatchServer ni de WaveManager).
## Réglages : `hud.json > pvp_menus > lobby > stage`. Montré par `pvp_lobby_screen.gd` dans un SubViewport.
##
## Exemple :
##   var stage := PvpLobbyStage.new(); viewport.add_child(stage)
##   stage.show_slot(1, "severe", false); stage.focus_slot(1); stage.ignite()

const GameData := preload("res://src/core/game_data.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const LobbyModel := preload("res://src/ui/pvp_lobby_model.gd")
const DebordementLayout := preload("res://src/levels/pvp/debordement_layout.gd")
const HeroStage := preload("res://src/ui/hero_stage.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const TerrainScript := preload("res://src/levels/fonderie/fonderie_terrain.gd")
const LookScript := preload("res://src/levels/fonderie/fonderie_look.gd")

## Équipe du joueur local dans la scène (emplacements 1 et 3, `pvp_lobby_model.gd`).
const MY_TEAM := "rouge"

## Réglages `stage` (lus une fois).
var cfg: Dictionary = {}
## Caméra du salon.
var camera: Camera3D
## Couche de mise en page (Brèches, Fanaux).
var layout_node: Node3D
## Modèle posé par emplacement.
var models := {}
## Héros montré par emplacement (id, silhouette ou non).
var shown := {}

var _ally := Color8(188, 208, 230)
var _enemy := Color("#E8A25A")
var _spots := {}
var _focus_lights := {}
var _fanal_lights := {}
var _silhouettes := {}
var _cam_home: Transform3D
var _cam_fov := 34.0
var _focused := 0
var _t := 0.0
var _charge := 0.0
var _swap := {}


func _ready() -> void:
	name = "Arena"
	set_meta("map_id", "debordement")
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	cfg = ((GameData.get_domain("hud").get("pvp_menus", {}) as Dictionary).get("lobby", {}) as Dictionary).get("stage", {})
	var deb: Dictionary = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {})
	var colors: Dictionary = deb.get("colors", {})
	_ally = Color(str(colors.get("ally", _ally.to_html(false))))
	_enemy = Color(str(colors.get("enemy", "#E8A25A")))
	_build_world()
	var data: Dictionary = GameData.get_domain("arena_debordement")
	var terrain := get_node("Terrain")
	var decor: Node = terrain.get("decor")
	var mats := {}
	if decor != null:
		mats = {"steel": decor.get("steel"), "rust": decor.get("rust"), "decor": decor}
	var layout := DebordementLayout.new()
	add_child(layout)
	layout.build(data.get("layout", {}), deb, float(data.get("half", 40.0)), mats)
	layout.call("set_team_view", MY_TEAM, _ally, _enemy)
	layout_node = layout
	for team: String in Rules.TEAMS:
		var f: Node = layout.fanaux.get(team)
		if f != null:
			f.call("set_ring_color", _ally if team == MY_TEAM else _enemy)
			f.set_process(false)
			var glow := OmniLight3D.new()
			glow.name = "Lueur_" + team
			glow.light_color = _ally if team == MY_TEAM else _enemy
			glow.light_energy = float(cfg.get("fanal_light", 6.0))
			glow.omni_range = float(cfg.get("fanal_range", 26.0))
			glow.shadow_enabled = true
			add_child(glow)
			glow.global_position = (f as Node3D).global_position + Vector3(0, float(cfg.get("fanal_light_h", 8.0)), 0)
			_fanal_lights[team] = glow
			if team != MY_TEAM:
				_add_halo(f as Node3D)
	for team: String in Rules.TEAMS:
		_silhouettes[team] = _silhouette_material(Color(str(cfg.get("silhouette", "#0b0c10"))),
			_ally if team == MY_TEAM else _enemy, float(cfg.get("silhouette_rim", 0.55)))
	_place_camera()
	_place_spots()


## Montre le héros `id` à l'emplacement `slot`. `silhouette` vrai : bot « aléatoire » (le héros qui sera tiré, en ombre
## sans détail). Sans effet si rien ne change.
func show_slot(slot: int, id: String, silhouette: bool) -> void:
	var key := "%s|%s" % [id, silhouette]
	if str(shown.get(slot, "")) == key:
		return
	var first := not shown.has(slot)
	shown[slot] = key
	if models.has(slot) and is_instance_valid(models[slot]):
		(models[slot] as Node3D).queue_free()
	var model := HeroStage.make_model(id)
	add_child(model)
	var spot: Transform3D = _spots[slot]
	model.global_transform = spot
	if id == "fantassin":   # le Fantassin regarde vers +Z local (`hero_stage.gd`)
		model.rotate_y(PI)
	models[slot] = model
	if silhouette:
		_shade(model, _silhouettes[LobbyModel.team(slot)])
	if not first:
		_swap[slot] = 1.0
		model.scale = Vector3.ONE * 0.9 * Roster.model_scale(id)


## Le héros de `slot` passe en avant (sa lumière d'appoint s'allume, les autres baissent) ; 0 = aucun.
func focus_slot(slot: int) -> void:
	_focused = slot


## Avancée du maintien de « Lancer », 0..1 : les Fanaux s'embrasent, la caméra avance un peu.
func set_charge(k: float) -> void:
	_charge = clampf(k, 0.0, 1.0)


## Lancement : silhouettes révélées, herse de la Brèche qui s'enfonce, Fanaux au plus fort, caméra qui s'engouffre.
## Renvoie la durée (s) du plan ; `motion` faux (cinématiques coupées dans les options) : rien ne bouge, 0,25 s.
func ignite(motion := true) -> float:
	for slot: int in models:
		if is_instance_valid(models[slot]):
			_shade(models[slot], null)
	if layout_node != null:
		layout_node.call("set_breaches", true)
	_charge = 1.0
	var d := float(cfg.get("ignite_s", 0.9)) if motion else 0.25
	if motion and camera != null:
		var dive: Array = cfg.get("dive", [0.0, -0.6, -7.0])
		var to := _cam_home.translated_local(Vector3(float(dive[0]), float(dive[1]), float(dive[2])))
		var tw := create_tween().set_parallel(true).set_trans(Tween.TRANS_QUART).set_ease(Tween.EASE_IN)
		tw.tween_property(camera, "global_transform", to, d)
		tw.tween_property(camera, "fov", _cam_fov + float(cfg.get("dive_fov", 14.0)), d)
	return d


## Remet la scène au repos (salon rouvert après un lancement annulé ou un retour de partie).
func reset() -> void:
	_charge = 0.0
	if layout_node != null:
		layout_node.call("set_breaches", false)
	if camera != null:
		camera.global_transform = _cam_home
		camera.fov = _cam_fov


func _process(delta: float) -> void:
	_t += delta
	for team: String in _fanal_lights:
		var l: OmniLight3D = _fanal_lights[team]
		var base := float(cfg.get("fanal_light", 6.0))
		var flicker := 1.0 + 0.06 * sin(_t * 7.3 + (1.7 if team == MY_TEAM else 0.0)) + 0.04 * sin(_t * 13.1)
		l.light_energy = base * flicker * (1.0 + _charge * float(cfg.get("charge_boost", 1.6)))
	for slot: int in _focus_lights:
		var fl: SpotLight3D = _focus_lights[slot]
		var want := float(cfg.get("focus_light", 5.0)) * (1.0 if slot == _focused else float(cfg.get("unfocus_k", 0.35)))
		# Changement de héros : petit rehaut borné (`swap_flash`, énergie ajoutée au plus), qui retombe avec le fondu ;
		# l'ancien ajout à chaque image s'accumulait (×8 environ, héros « super lumineux » plusieurs secondes)
		want += float(_swap.get(slot, 0.0)) * float(cfg.get("swap_flash", 1.5))
		fl.light_energy = move_toward(fl.light_energy, want, delta * 14.0)
	for slot: int in _swap.keys():
		var k: float = maxf(0.0, float(_swap[slot]) - delta / float(cfg.get("swap_s", 0.45)))
		_swap[slot] = k
		if models.has(slot) and is_instance_valid(models[slot]):
			var e := 1.0 - k
			var base := Roster.model_scale(str(shown.get(slot, "")).get_slice("|", 0))
			(models[slot] as Node3D).scale = Vector3.ONE * base * (0.9 + 0.1 * (1.0 - pow(1.0 - e, 3.0)))
		if k <= 0.0:
			_swap.erase(slot)
	if camera != null and _charge < 1.0:
		var creep := float(cfg.get("charge_creep_m", 0.8)) * _charge
		var breathe := 0.04 * sin(_t * 0.6)
		camera.global_transform = _cam_home.translated_local(Vector3(breathe, 0.0, -creep))


## Monde de la cour : environnement, soleil (la lune), terrain et habillage de La Fonderie agrandis au Débordement.
func _build_world() -> void:
	var we := WorldEnvironment.new()
	we.name = "WorldEnvironment"
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	var sky := Sky.new()
	sky.sky_material = ProceduralSkyMaterial.new()
	env.sky = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	env.ssao_enabled = true
	env.glow_enabled = true
	we.environment = env
	add_child(we)
	var sun := DirectionalLight3D.new()
	sun.name = "Sun"
	sun.shadow_enabled = true
	sun.transform = Transform3D(Basis(Vector3(0.8192, 0.0, -0.5736), Vector3(-0.4394, 0.6428, -0.6275),
		Vector3(0.3687, 0.7660, 0.5265)), Vector3(0, 10, 0))
	add_child(sun)
	var terrain := Node3D.new()
	terrain.name = "Terrain"
	terrain.set_script(TerrainScript)
	terrain.set("overlay_domain", "arena_debordement")
	add_child(terrain)
	var look := Node.new()
	look.name = "ArenaLook"
	look.set_script(LookScript)
	add_child(look)


## Places des quatre héros (`stage.mine`, `stage.theirs` : x, z au sol de la cour), tournés vers le centre puis d'une
## part `turn_mine` / `turn_theirs` vers la caméra. Chaque héros a sa lumière d'appoint ; les miens, en plus, un liseré
## de la couleur adverse venu de derrière (`rim_light`).
func _place_spots() -> void:
	var mine: Array = cfg.get("mine", [[-23.9, 0.05], [-23.6, -0.9]])
	var theirs: Array = cfg.get("theirs", [[21.5, -1.6], [22.5, 2.2]])
	var mine_slots: Array = LobbyModel.team_slots(MY_TEAM)
	var their_slots: Array = LobbyModel.team_slots(Rules.other(MY_TEAM))
	var eye := camera.global_position
	for i in 2:
		var a: Array = mine[i]
		var b: Array = theirs[i]
		_spots[mine_slots[i]] = _facing(Vector3(float(a[0]), 0.0, float(a[1])), Vector3.ZERO, eye,
			float(cfg.get("turn_mine", 0.8)))
		_spots[their_slots[i]] = _facing(Vector3(float(b[0]), 0.0, float(b[1])), Vector3.ZERO, eye,
			float(cfg.get("turn_theirs", 0.0)))
	for slot: int in _spots:
		var t: Transform3D = _spots[slot]
		var mine_side := LobbyModel.team(slot) == MY_TEAM
		var spot := SpotLight3D.new()
		spot.name = "Appui%d" % slot
		spot.light_color = (_ally if mine_side else _enemy).lerp(Color.WHITE, 0.45)
		spot.spot_range = 9.0 if mine_side else 14.0
		spot.spot_angle = 26.0
		spot.light_energy = 0.0
		spot.shadow_enabled = true
		add_child(spot)
		var at := t.origin + Vector3(0, 1.1, 0)
		var to_cam := (eye - at) * Vector3(1, 0, 1)
		spot.global_position = at + to_cam.normalized() * 2.6 + Vector3(0, 3.0, 0) + to_cam.normalized().cross(Vector3.UP) * 1.2
		spot.look_at(at)
		_focus_lights[slot] = spot
		if mine_side:
			var rim := SpotLight3D.new()
			rim.name = "Rim%d" % slot
			rim.light_color = _enemy
			rim.light_energy = float(cfg.get("rim_light", 7.0))
			rim.spot_range = 8.0
			rim.spot_angle = 30.0
			add_child(rim)
			rim.global_position = at - to_cam.normalized() * 2.4 + Vector3(0, 2.6, 0)
			rim.look_at(at)


## Transformée posée en `pos`, face (−Z) tournée vers `target`, puis d'une part `turn` (0..1) vers la caméra `eye`.
static func _facing(pos: Vector3, target: Vector3, eye: Vector3, turn: float) -> Transform3D:
	var a := (target - pos) * Vector3(1, 0, 1)
	var b := (eye - pos) * Vector3(1, 0, 1)
	var dir := a.normalized().slerp(b.normalized(), clampf(turn, 0.0, 1.0))
	return Transform3D(Basis(), pos).looking_at(pos + dir, Vector3.UP)


## Caméra au pied de mon Fanal (`stage.camera`), visée `stage.aim` (le Fanal adverse), focale `stage.fov`.
func _place_camera() -> void:
	camera = Camera3D.new()
	camera.name = "LobbyCamera"
	add_child(camera)
	var c: Array = cfg.get("camera", [-27.0, 1.35, 0.8])
	var aim: Array = cfg.get("aim", [32.0, 3.4, 0.3])
	_cam_fov = float(cfg.get("fov", 36.0))
	camera.global_position = Vector3(float(c[0]), float(c[1]), float(c[2]))
	camera.look_at(Vector3(float(aim[0]), float(aim[1]), float(aim[2])))
	camera.fov = _cam_fov
	camera.current = true
	_cam_home = camera.global_transform


## Halo cuivre suspendu autour de la lanterne du Fanal adverse (billboard additif, jamais à plat au sol) : de si loin,
## sa flamme pâle seule ne se lisait pas (`fanal_halo_m`, `fanal_halo_h`, `fanal_halo_alpha`).
func _add_halo(fanal: Node3D) -> void:
	var grad := Gradient.new()
	grad.set_color(0, Color(1, 1, 1, 1))
	grad.set_color(1, Color(1, 1, 1, 0))
	grad.add_point(0.35, Color(1, 1, 1, 0.35))
	var tex := GradientTexture2D.new()
	tex.gradient = grad
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.5)
	tex.fill_to = Vector2(0.5, 0.0)
	tex.width = 128
	tex.height = 128
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	mat.albedo_texture = tex
	mat.albedo_color = Color(_enemy, float(cfg.get("fanal_halo_alpha", 0.55)))
	var quad := QuadMesh.new()
	var m := float(cfg.get("fanal_halo_m", 8.0))
	quad.size = Vector2(m, m)
	var halo := MeshInstance3D.new()
	halo.name = "HaloFanal"
	halo.mesh = quad
	halo.material_override = mat
	halo.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(halo)
	halo.global_position = fanal.global_position + Vector3(0, float(cfg.get("fanal_halo_h", 7.5)), 0)


## Ombre d'un bot « aléatoire » : aplat sombre sans lumière, bord éclairé de la couleur de son équipe (`rim`, 0..1).
static func _silhouette_material(body: Color, edge: Color, rim: float) -> ShaderMaterial:
	var shader := Shader.new()
	shader.code = """shader_type spatial;
render_mode unshaded, cull_back;
uniform vec3 body : source_color;
uniform vec3 edge : source_color;
uniform float rim = 0.55;
void fragment() {
	float f = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 3.0);
	ALBEDO = mix(body, edge, f * rim);
}"""
	var mat := ShaderMaterial.new()
	mat.shader = shader
	mat.set_shader_parameter("body", body)
	mat.set_shader_parameter("edge", edge)
	mat.set_shader_parameter("rim", rim)
	return mat


## Matière posée sur tout le modèle (`null` : rendre ses matières).
static func _shade(model: Node, mat: Material) -> void:
	for mi: Node in model.find_children("*", "GeometryInstance3D", true, false):
		(mi as GeometryInstance3D).material_override = mat
